#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "game_bridge.h"
#include "host_view_log.h"
#include "host_view_opt.h"
#include "session.h"
#include "visual_build.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static CoopSession session;
static wchar_t evidence[MAX_PATH];
static HANDLE worker, stop_event;
static SRWLOCK mailbox_lock = SRWLOCK_INIT;
static struct {uint32_t epoch; int active; float xyz[3], heading;
    uint32_t heading_valid; ULONGLONG published, discontinuity;} latest;
static struct {uint32_t epoch; unsigned char key[32]; ULONGLONG published, revision;} loaded_world;
static CoopRemoteSnapshot remote;
static int visual_mode,joe_observer_configured,joe_view_opt_in;
static struct {uint64_t at;uint32_t load,status;} joe_mailbox;
void CoopNetworkSetJoeObserverConfigured(int enabled) {joe_observer_configured=enabled==1;} /* Before worker startup. */
void CoopNetworkPublishHostJoe(uint64_t at,uint32_t load,uint32_t status) {
    /* Deliberately separate from pose/world/mission mailboxes. Never touches an engine object. */
    if(!worker || !visual_mode || !joe_view_opt_in || session.role!=COOP_HOST || !at)return;
    if(!load || status>COOP_VIEW_FAILED)status=0;
    AcquireSRWLockExclusive(&mailbox_lock);
    if(at>joe_mailbox.at || (at==joe_mailbox.at && !status)) {
        joe_mailbox.at=at;joe_mailbox.load=status ? load : 0;joe_mailbox.status=status;
    }
    ReleaseSRWLockExclusive(&mailbox_lock);
}
static unsigned char visual_key[32];
static void log_event(void *context, const char *event) {
    (void)context;
    FILETIME time;
    ULARGE_INTEGER utc;
    GetSystemTimeAsFileTime(&time);
    utc.LowPart=time.dwLowDateTime; utc.HighPart=time.dwHighDateTime;
    /* Local monotonic time orders events; UTC permits comparison across PCs.
       UTC comparison still requires synchronized system clocks. */
    unsigned long long utc_ms=(utc.QuadPart-116444736000000000ULL)/10000;
    char line[256];
    int size;
    uint64_t now=GetTickCount64();
    const char *role=session.role==COOP_HOST ? "host" : "guest";
    if(!strcmp(event,"host_view_pair")) {
        size=CoopHostViewFormatPair(line,sizeof(line),role,session.session,session.view.nonce,
                                   session.connections,session.config.build,now);
    } else if(!strcmp(event,"host_view_delivery")) {
        size=CoopHostViewFormatDelivery(line,sizeof(line),role,session.view.request,
                                        session.view.delivery_load,session.view.delivery_status,now);
    } else if(!strcmp(event,"host_view_scope")) {
        size=CoopHostViewFormatScope(line,sizeof(line),session.session,session.connections,now);
    } else if(!strcmp(event,"host_view_row")) {
        size=CoopHostViewFormatRow(line,sizeof(line),session.session,session.connections,now,
                                   session.view.deadline,session.view.load_floor,session.view.status);
    } else size = snprintf(line, sizeof(line), "network=%s thread=%lu sent=%lu received=%lu ms=%llu utc_ms=%llu\r\n", event,
        (unsigned long)GetCurrentThreadId(), (unsigned long)session.sent_states, (unsigned long)session.received_states,
        (unsigned long long)GetTickCount64(),utc_ms);
    if (size <= 0 || (size_t)size >= sizeof(line)) return;
    HANDLE file = CreateFileW(evidence, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written;
    WriteFile(file, line, (DWORD)size, &written, NULL); CloseHandle(file);
}
static DWORD WINAPI network_worker(void *context) {
    (void)context;
    uint64_t applied_world_revision = 0;
    log_event(NULL, "worker_started");
    while (WaitForSingleObject(stop_event, 5) == WAIT_TIMEOUT) {
        AcquireSRWLockExclusive(&mailbox_lock);
        uint32_t epoch = latest.epoch;
        uint64_t pose_discontinuity = latest.discontinuity;
        int active = latest.active && GetTickCount64()-latest.published < COOP_STATE_MAX_AGE_MS;
        float xyz[3]; memcpy(xyz, latest.xyz, sizeof(xyz));
        float heading = latest.heading;
        uint32_t heading_valid = latest.heading_valid;
        uint64_t joe_at=joe_mailbox.at;uint32_t joe_load=joe_mailbox.load,joe_status=joe_mailbox.status;
        uint32_t world_epoch = loaded_world.epoch;
        unsigned char world_key[32]; memcpy(world_key, loaded_world.key, 32);
        uint64_t world_observed = loaded_world.published;
        uint64_t world_revision = loaded_world.revision;
        ReleaseSRWLockExclusive(&mailbox_lock);
        uint64_t before = GetTickCount64();
        int world_fresh = before >= world_observed && before - world_observed < COOP_STATE_MAX_AGE_MS;
        if (world_revision != applied_world_revision) {
            /* Do not lose a withdrawal/replacement coalesced between polls. */
            CoopSessionWorld(&session, 0, NULL);
            applied_world_revision = world_revision;
        }
        CoopSessionWorld(&session, world_fresh ? world_epoch : 0, world_fresh ? world_key : NULL);
        CoopSessionPublishPose(&session, epoch, active ? xyz : NULL,
            active && heading_valid ? &heading : NULL);
        if(joe_view_opt_in && session.role==COOP_HOST) CoopSessionHostView(&session,joe_at,joe_load,joe_status);
        CoopSessionTick(&session);
        uint64_t published = GetTickCount64();
        uint32_t age = CoopSessionRemoteAge(&session, enet_time_get());
        AcquireSRWLockExclusive(&mailbox_lock);
        uint32_t have_state=(uint32_t)(session.have_sequence && age<=published);
        uint64_t received_ms=remote.state_received_ms;
        /* Cache the receiver-local observation time of each accepted state.
           Re-subtracting an ENet-clock age from GetTickCount64 on every poll
           changes the SAME packet's timestamp as the clock granularities drift. */
        if(!have_state) received_ms=0;
        else if(!remote.have_state || session.rx_sequence!=remote.received_sequence ||
            session.connections!=remote.connection_generation || session.session!=remote.session_id)
            received_ms=published;
        remote.ready = (uint32_t)session.ready;
        remote.player_id = session.remote.player_id; remote.epoch = session.remote.epoch;
        remote.active = (uint32_t)session.remote_active;
        remote.rtt_ms = session.peer ? session.peer->roundTripTime : 0;
        remote.received_states = session.received_states;
        remote.have_state = have_state;
        remote.received_sequence = session.rx_sequence;
        remote.connection_generation = session.connections;
        remote.session_id = session.session;
        remote.state_received_ms = received_ms;
        remote.mailbox_published_ms = published;
        remote.world_authorized = (uint32_t)(world_revision == loaded_world.revision &&
            pose_discontinuity == latest.discontinuity &&
            active && epoch == world_epoch && world_fresh &&
            CoopWorldAccepts(&session.world, session.remote.world.generation, session.remote.epoch));
        remote.world_generation = session.remote.world.generation;
        remote.world_observed_ms = world_observed;
        remote.visual_only=(uint32_t)visual_mode;
        memcpy(remote.position, session.remote.position, sizeof(remote.position));
        remote.heading = session.remote.heading; remote.heading_valid = session.remote.heading_valid;
        ReleaseSRWLockExclusive(&mailbox_lock);
    }
    CoopSessionStop(&session);
    return 0;
}
int CoopNetworkStart(const wchar_t *log_path) {
    if (!log_path || wcslen(log_path) >= MAX_PATH) return 1;
    joe_view_opt_in=0;
    wcscpy(evidence, log_path);
    wchar_t ini[MAX_PATH]; wcscpy(ini, log_path);
    wchar_t *tail = wcsrchr(ini, L'\\');
    if (!tail) return 1;
    *tail = 0;
    if (wcslen(ini) + wcslen(L"\\coop-session.ini") >= MAX_PATH) return 1;
    wcscat(ini, L"\\coop-session.ini");
    if (GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES) return 0; /* Explicit opt-in. */
    wchar_t role[16], address[64];
    GetPrivateProfileStringW(L"network", L"role", L"", role, 16, ini);
    GetPrivateProfileStringW(L"network", L"address", L"", address, 64, ini);
    UINT port = GetPrivateProfileIntW(L"network", L"port", 0, ini);
    UINT visual = GetPrivateProfileIntW(L"network",L"visual_only",0,ini);
    if(visual>1) return 2;
    visual_mode=visual==1;
    wchar_t opt[8];
    DWORD consent_length=GetPrivateProfileStringW(L"network",L"host_joe_spectator",L"0",opt,8,ini);
    joe_view_opt_in=CoopHostViewConsent(visual_mode,joe_observer_configured,opt,consent_length);
    if(visual_mode) {
        wchar_t key[66];
        GetPrivateProfileStringW(L"network",L"scene_key",L"",key,66,ini);
        if(wcslen(key)!=64) return 2;
        for(unsigned int j=0;j<32;++j) {
            unsigned int value=0;
            for(unsigned int k=0;k<2;++k) {
                wchar_t c=key[j*2+k];
                unsigned int digit=c>=L'0' && c<=L'9' ? (unsigned int)(c-L'0') :
                    c>=L'a' && c<=L'f' ? (unsigned int)(c-L'a'+10) :
                    c>=L'A' && c<=L'F' ? (unsigned int)(c-L'A'+10) : 16;
                if(digit>15) return 2;
                value=value*16+digit;
            }
            visual_key[j]=(unsigned char)value;
        }
        if(!CoopWorldKeyValid(visual_key)) return 2;
    }
    char ascii_address[64];
    unsigned int i = 0;
    for (; address[i] && i < sizeof(ascii_address)-1; ++i) {
        if (address[i] > 127) return 2;
        ascii_address[i] = (char)address[i];
    }
    ascii_address[i] = 0;
    CoopSessionConfig config = {0};
    config.role = !wcscmp(role, L"host") ? COOP_HOST : !wcscmp(role, L"guest") ? COOP_GUEST : 0;
    if (!port || port > 65535) return 2;
    config.address = ascii_address; config.port = (uint16_t)port; config.capabilities = COOP_CAP_TELEMETRY;
    if(visual_mode) config.capabilities|=COOP_CAP_VISUAL_SCENE|COOP_CAP_HOST_VIEW;
    config.share_host_view=joe_view_opt_in && config.role==COOP_HOST;
    config.request_host_view=joe_view_opt_in && config.role==COOP_GUEST;
    config.auto_reconnect=visual_mode && config.role==COOP_GUEST;
    config.module_version=COOP_MODULE_VERSION;
    if(visual_mode) {
        if(!CoopVisualBuildToken(config.build)) {log_event(NULL,"build_unreadable");return 2;}
    } else memcpy(config.build, CoopGameBuild, 32);
    int result = CoopSessionStart(&session, &config, log_event, NULL);
    if (result) {log_event(NULL, "start_failed"); return result;}
    memset(&latest, 0, sizeof(latest)); memset(&remote, 0, sizeof(remote));
    memset(&loaded_world, 0, sizeof(loaded_world));memset(&joe_mailbox,0,sizeof(joe_mailbox));
    stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!stop_event) {CoopSessionStop(&session); return 6;}
    worker = CreateThread(NULL, 0, network_worker, NULL, 0, NULL);
    if (!worker) {CloseHandle(stop_event); stop_event=NULL; CoopSessionStop(&session); return 7;}
    return 0;
}
int CoopNetworkReadRemote(CoopRemoteSnapshot *out) {
    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    if (!worker || !stop_event || WaitForSingleObject(stop_event, 0) != WAIT_TIMEOUT) return 0;
    CoopRemoteSnapshot snapshot;
    AcquireSRWLockShared(&mailbox_lock); snapshot=remote; ReleaseSRWLockShared(&mailbox_lock);
    return CoopRemoteSnapshotAt(&snapshot, GetTickCount64(), out);
}
void CoopNetworkPublish(uint32_t epoch, const float *position) {
    CoopNetworkPublishPose(epoch, position, NULL);
}
void CoopNetworkPublishPose(uint32_t epoch, const float *position, const float *heading) {
    if (!worker) return;
    AcquireSRWLockExclusive(&mailbox_lock);
    /* A pose can disappear and return between worker polls. Invalidate both
       the cached authorization and any worker copy taken before the gap.
       A transient reader failure does not change the loaded checkpoint. */
    if(latest.active && (!position || epoch!=latest.epoch)) {
        ++latest.discontinuity;
        remote.world_authorized=0;
    }
    latest.epoch=epoch; latest.active=position != NULL; latest.published=GetTickCount64();
    if(position) memcpy(latest.xyz,position,sizeof(latest.xyz)); else memset(latest.xyz,0,sizeof(latest.xyz));
    latest.heading_valid = position && heading && CoopHeadingValid(*heading, 1);
    latest.heading = latest.heading_valid ? *heading : 0;
    ReleaseSRWLockExclusive(&mailbox_lock);
}
static void publish_world(uint32_t epoch, const unsigned char *key) {
    if (!worker) return;
    unsigned char empty[32] = {0};
    if (!epoch || !CoopWorldKeyValid(key)) { epoch = 0; key = empty; }
    AcquireSRWLockExclusive(&mailbox_lock);
    if (epoch != loaded_world.epoch || memcmp(key, loaded_world.key, 32)) {
        remote.world_authorized = 0; ++loaded_world.revision;
    }
    loaded_world.epoch = epoch; memcpy(loaded_world.key, key, 32);
    loaded_world.published = GetTickCount64();
    ReleaseSRWLockExclusive(&mailbox_lock);
}
void CoopNetworkPublishWorld(uint32_t epoch, const unsigned char *key) {
    if(!visual_mode) publish_world(epoch,key);
}
void CoopNetworkPublishVisualScene(uint32_t epoch) {
    if(visual_mode) publish_world(epoch,epoch ? visual_key : NULL);
}
int CoopNetworkVisualMode(void) {return visual_mode && worker!=NULL;}
static int read_agreed(CoopRemoteSnapshot *out) {
    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    if (!worker || !stop_event || WaitForSingleObject(stop_event,0)!=WAIT_TIMEOUT) return 0;
    CoopRemoteSnapshot snapshot;
    AcquireSRWLockShared(&mailbox_lock);
    snapshot=remote;
    /* The worker may publish while this reader waits for the lock. Take time
       after acquiring the coherent mailbox, never compare newer fields to a
       pre-wait clock. Remote and local gates refer to this same locked state. */
    uint64_t now=GetTickCount64();
    int local=latest.active && latest.epoch==loaded_world.epoch &&
        now>=latest.published && now-latest.published<COOP_STATE_MAX_AGE_MS &&
        now>=loaded_world.published && now-loaded_world.published<COOP_STATE_MAX_AGE_MS;
    ReleaseSRWLockShared(&mailbox_lock);
    if (local && CoopRemoteSnapshotAt(&snapshot,now,out) && out->active && out->world_authorized) return 1;
    memset(out,0,sizeof(*out));return 0;
}
int CoopNetworkReadRemoteWorld(CoopRemoteSnapshot *out) {
    if(!out) return 0;
    if(visual_mode) {memset(out,0,sizeof(*out)); return 0;}
    return read_agreed(out);
}
int CoopNetworkReadRemoteVisual(CoopRemoteSnapshot *out) {
    if(!out) return 0;
    if(!visual_mode) {memset(out,0,sizeof(*out)); return 0;}
    return read_agreed(out);
}
void CoopNetworkStop(void) {
    if (!worker) return;
    SetEvent(stop_event);
    /* No thread termination or DLL unload on a delayed stop. The process
       retains the worker and its handles until it exits. */
    if (WaitForSingleObject(worker,1000) != WAIT_OBJECT_0) return;
    CloseHandle(worker); CloseHandle(stop_event); worker=stop_event=NULL;
}
