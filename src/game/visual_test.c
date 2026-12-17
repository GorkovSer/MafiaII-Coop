/* Opt-in visual-only FrameWrapper and offline lifecycle batch. No Human/AI APIs.
   The observer establishes the full pinned EXE hash before this module starts. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "visual_test.h"
#include "entity_registry.h"
#include "../net/game_bridge.h"
#include "../net/remote_timeline.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int CoopProfileWasRedirected(void);
static wchar_t log_path[MAX_PATH];
static int enabled, initialized, loaded, paused, pause_known, attempted, busy, invalidate;
static uint32_t entity, guid, model, pending;
static DWORD owner_thread;
static ULONGLONG ready_at, born_at, next_pose, next_sample;
static float origin[3];
static int last_phase=-1;
static int network_mode;
static int scene_seen, scene_ended, stop_due, stop_requested;
static uint32_t local_epoch;
static CoopRemoteSnapshot owner_scope;
static CoopRemoteTimeline timeline;
static ULONGLONG retry_at;
#ifdef COOP_VISUAL_EVENT_TEST
extern ULONGLONG CoopVisualEventTime(void);
#define EventTime CoopVisualEventTime
#else
#define EventTime GetTickCount64
#endif
static ULONGLONG next_timeline_sample;
typedef void *(__attribute__((stdcall)) *ModelFactory)(void *);
typedef void *(__attribute__((cdecl)) *EntityFactory)(unsigned int);
typedef int (__attribute__((thiscall)) *Clone)(void *, void *);
typedef unsigned int (__attribute__((thiscall)) *ModelRelease)(void *);
typedef void *(__attribute__((thiscall)) *SetModel)(void *, void *);
typedef void (__attribute__((thiscall)) *EntityCall)(void *);
typedef void (__attribute__((thiscall)) *SetVector)(void *, const float *);

static int read_at(void *context, uint32_t at, void *out, size_t size) {
    (void)context;
    MEMORY_BASIC_INFORMATION r;
    if (!at || VirtualQuery((void *)(uintptr_t)at,&r,sizeof(r))!=sizeof(r) ||
        r.State!=MEM_COMMIT || (r.Protect&(PAGE_GUARD|PAGE_NOACCESS))) return 0;
    uintptr_t end=(uintptr_t)r.BaseAddress+r.RegionSize;
    if (end<at || size>end-at) return 0;
    memcpy(out,(void *)(uintptr_t)at,size); return 1;
}
static int word(uint32_t base, uint32_t offset, uint32_t *out) {
    return base && offset<=UINT32_MAX-base && read_at(NULL,base+offset,out,4);
}
static void append(const char *line, int n) {
    if(n<=0 || n>=320) return;
    HANDLE f=CreateFileW(log_path,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
        NULL,OPEN_EXISTING,0,NULL);
    if(f==INVALID_HANDLE_VALUE) return;
    DWORD written; WriteFile(f,line,(DWORD)n,&written,NULL); CloseHandle(f);
}
static void record(const char *stage, uint32_t value) {
    char line[160]; int n=snprintf(line,sizeof(line),
        "visual_test=%s value=%lu ms=%llu thread=%lu\r\n",stage,(unsigned long)value,
        (unsigned long long)GetTickCount64(),(unsigned long)GetCurrentThreadId());
    append(line,n);
}
static CoopEntityStatus lookup(uint32_t id, uint32_t *out) {
    uint32_t manager,table,method;
    *out=0;
    if(!word(0x1abe8d8,0,&manager) || !word(manager,0,&table) ||
        !word(table,0x1c,&method) || method!=0x5a0c70) return COOP_ENTITY_INVALID;
    return CoopEntityLookup(read_at,NULL,manager,id,out);
}
static int valid(void) {
    uint32_t current,table,id,current_model;
    return entity && GetCurrentThreadId()==owner_thread && CoopProfileWasRedirected() &&
        (guid&255)==0x37 && lookup(guid,&current)==COOP_ENTITY_PRESENT && current==entity &&
        word(entity,0,&table) && table==0x196d6e0 && word(entity,0x1c,&id) && id==guid &&
        (!model || (word(entity,0x60,&current_model) && current_model==model));
}
static void poll_removed(void) {
    uint32_t current;
    if(pending && lookup(pending,&current)==COOP_ENTITY_ABSENT) {
        record("removal_registry_confirmed",pending); pending=0;
    }
}
static void retire(void) {
    /* Model lifetime is not stream lifetime. Keep packet watermark, adaptive
       warm-up and diagnostics unless the receiver/scene explicitly withdraws. */
    if(!entity) return;
    if(GetCurrentThreadId()!=owner_thread) return; /* Keep ownership for the game thread. */
    if(!valid()) {record("lost_identity_no_release",guid); entity=model=0; return;}
    uint32_t retiring=entity;
    pending=guid; entity=model=0; /* No reads or second release after this call. */
    record("release_requested",pending);
    ((EntityCall)(uintptr_t)0x119ddd0)((void *)(uintptr_t)retiring);
    record("release_returned",pending); poll_removed();
}
static int vector_ok(const float p[3]) {
    for(unsigned int i=0;i<3;++i) if(!isfinite(p[i]) || fabsf(p[i])>=1000000) return 0;
    return 1;
}
static int local_source(uint32_t *source, float p[3]) {
    uint32_t game,player,table,physics,physics_table,getter;
    return word(0x1abfe14,0,&game) && word(game,0x118,&player) &&
        word(player,0,&table) && table==0x18f14b8 &&
        word(player,0x60,source) && word(*source,0,&table) && table==0x191c850 &&
        word(player,0x190,&physics) && word(physics,0,&physics_table) &&
        word(physics_table,0x54,&getter) && getter==0x18ae690 &&
        physics<=UINT32_MAX-0x1e4 && read_at(NULL,physics+0x1d8,p,12) && vector_ok(p);
}
static void create(const float *remote_position) {
    uint32_t source,parent,link;
    if(!CoopProfileWasRedirected() || !local_source(&source,origin)) return;
    attempted=1; owner_thread=GetCurrentThreadId();
    if(remote_position) {
        float dx=remote_position[0]-origin[0],dy=remote_position[1]-origin[1];
        if(!vector_ok(remote_position) || dx*dx+dy*dy>400 ||
            fabsf(remote_position[2]-origin[2])>3) return;
        memcpy(origin,remote_position,sizeof(origin));
    } else {origin[0]-=2; origin[1]+=2;}
    void *copy=((ModelFactory)(uintptr_t)0x14ec940)(NULL);
    if(!copy) {record("model_allocation_failed",0); return;}
    int status=((Clone)(uintptr_t)0x14ec8f0)(copy,(void *)(uintptr_t)source);
    if(status<0 || invalidate || !loaded || !initialized || paused ||
        !word((uint32_t)(uintptr_t)copy,0x1c,&parent) || parent ||
        !word((uint32_t)(uintptr_t)copy,0x20,&link) || link) {
        ((ModelRelease)(uintptr_t)0x14e5bc0)(copy);
        record("clone_not_detached_or_context_changed",0); return;
    }
    void *created=((EntityFactory)(uintptr_t)0x1167a60)(0x37);
    uint32_t table,empty_model;
    if(!created || !word((uint32_t)(uintptr_t)created,0,&table) || table!=0x196d6e0 ||
        !word((uint32_t)(uintptr_t)created,0x60,&empty_model) || empty_model ||
        !word((uint32_t)(uintptr_t)created,0x1c,&guid)) {
        ((ModelRelease)(uintptr_t)0x14e5bc0)(copy);
        record("factory_contract_incomplete",0); return;
    }
    entity=(uint32_t)(uintptr_t)created;
    if(!valid()) {
        entity=0; ((ModelRelease)(uintptr_t)0x14e5bc0)(copy);
        record("creation_registry_refused",0); return;
    }
    record("creation_registry_confirmed",guid);
    ((SetModel)(uintptr_t)0x1164d00)(created,copy);
    *(uint32_t *)((char *)created+0x20)|=0x800; /* Transfer the single owned model reference. */
    model=(uint32_t)(uintptr_t)copy; copy=NULL;
    if(invalidate || !loaded || !initialized || paused) {retire(); return;}
    ((SetVector)(uintptr_t)0x1164d40)(created,origin);
    ((EntityCall)(uintptr_t)0x11a31b0)(created); /* Common game-entity setup, not Human Setup. */
    if(!valid() || invalidate || !loaded || !initialized || paused) {retire(); return;}
    ((EntityCall)(uintptr_t)0x1192170)(created); /* Dispatches FrameWrapper activation. */
    uint32_t flags;
    if(invalidate || !loaded || !initialized || paused || !valid() ||
       !word(entity,0x20,&flags) || !(flags&1)) {
        record("activation_incomplete",0); retire(); return;
    }
    record("active",guid); born_at=GetTickCount64(); next_pose=next_sample=0;
}
static int apply_direction(const float *direction) {
    if(!direction) return 1;
    ((SetVector)(uintptr_t)0x1175120)((void *)(uintptr_t)entity,direction);
    if(invalidate || !valid()) {retire(); return 0;}
    return 1;
}
static void apply_pose(const float p[3], const float *direction, int phase, ULONGLONG now) {
    ((SetVector)(uintptr_t)0x1164d40)((void *)(uintptr_t)entity,p);
    if(invalidate || !valid()) {retire(); return;}
    if(!apply_direction(direction)) return;
    if(now>=next_sample && valid()) {
        next_sample=now+500;
        float xyz[3],x,y;
        if(word(model,0x44,(uint32_t *)&xyz[0]) && word(model,0x54,(uint32_t *)&xyz[1]) &&
            word(model,0x64,(uint32_t *)&xyz[2]) && word(model,0x3c,(uint32_t *)&x) &&
            word(model,0x4c,(uint32_t *)&y) && vector_ok(xyz) && isfinite(x) && isfinite(y)) {
            char line[320]; int n=snprintf(line,sizeof(line),
                "visual_sample ms=%llu phase=%d xyz=%.5f,%.5f,%.5f heading=%.6f\r\n",
                (unsigned long long)now,phase,(double)xyz[0],(double)xyz[1],(double)xyz[2],
                (double)atan2f(y,x)); append(line,n);
        }
    }
}
static void tick(void) {
    ULONGLONG now=GetTickCount64();
    if(!valid()) {retire(); return;}
    if(now-born_at>=15000) {retire(); return;}
    if(now<next_pose) return;
    next_pose=now+50;
    float t=(float)(now-born_at)/1000.0f;
    float p[3]={origin[0],origin[1],origin[2]}, direction[3]={1,0,0};
    int phase=t<4 ? 0 : t<7 ? 1 : t<11 ? 2 : 3;
    if(phase==0) p[0]+=fmaxf(0,t-1)*2.0f/3.0f;
    else {p[0]+=2; direction[0]=0; direction[1]=1;}
    if(phase>=2) p[1]+=fminf(4,t-7)*0.5f;
    if(phase!=last_phase) {last_phase=phase; record("phase",(uint32_t)phase);}
    apply_pose(p,direction,phase,now);
}
static void network_tick(void) {
    CoopRemoteSnapshot s;
    if(!CoopNetworkReadRemoteVisual(&s)) {
        if(entity) record("scope_withdrawn",guid);
        CoopRemoteTimelineWithdraw(&timeline);
        retire(); return;
    }
    /* Read first, then sample the comparison clock. The worker can publish
       a newer millisecond between an earlier clock read and this mailbox copy. */
    ULONGLONG now=GetTickCount64();
    if(entity && (s.session_id!=owner_scope.session_id ||
        s.connection_generation!=owner_scope.connection_generation ||
        s.world_generation!=owner_scope.world_generation || s.epoch!=owner_scope.epoch ||
        s.player_id!=owner_scope.player_id)) {
        record("scope_changed",guid); CoopRemoteTimelineWithdraw(&timeline);
        retire(); return;
    }
    CoopRemoteFrame frame;
    if(!CoopRemoteTimelineAt(&timeline,&s,now,&frame)) {
        if(entity) record("timeline_refused",s.received_sequence);
        /* Timeline owns its rejection watermark. Removing the visible model
           must not let the same rejected mailbox seed an empty timeline. */
        retire(); return;
    }
    uint32_t source; float local[3];
    if(!local_source(&source,local)) {retire(); return;}
    float dx=s.position[0]-local[0],dy=s.position[1]-local[1];
    float render_dx=frame.position[0]-local[0],render_dy=frame.position[1]-local[1];
    if(dx*dx+dy*dy>400 || fabsf(s.position[2]-local[2])>3 ||
        render_dx*render_dx+render_dy*render_dy>400 ||
        fabsf(frame.position[2]-local[2])>3) {retire(); return;}
    float direction[3]={cosf(frame.heading),sinf(frame.heading),0};
    const float *facing=frame.heading_valid ? direction : NULL;
    if(!entity) {
        if(pending || now<retry_at) return;
        retry_at=now+500;
        create(frame.position);
        if(!entity) return;
        owner_scope=s;
        record("network_bound",s.received_sequence);
        /* Activation already set the position. Apply the matching heading
           before returning to the renderer, even on the first frame. */
        apply_direction(facing);
        return;
    }
    if(!valid()) {retire(); return;}
    /* Present on each owner callback, independently of 20Hz packet delivery.
       Offline diagnostics retain their separate next_pose timer. Raw s above
       still owns scope/distance checks; no new game API or authority is used. */
    apply_pose(frame.position,facing,4,now);
    if(entity && now>=next_timeline_sample) {
        next_timeline_sample=now>UINT64_MAX-500 ? UINT64_MAX : now+500;
        CoopTimelineDiagnostics d;
        if(CoopRemoteTimelineReadDiagnostics(&timeline,&d)) {
            char line[320]; int n=snprintf(line,sizeof(line),
                "visual_timeline ms=%llu mode=%u delay=%u age=%u snapshots=%u holding=%u warming=%u reset=%u refusal=%u clamps=%llu\r\n",
                (unsigned long long)now,d.mode,d.delay_ms,d.effective_delay_ms,
                d.snapshot_count,d.holding,d.warming,d.last_reset_reason,
                d.last_refusal_reason,(unsigned long long)d.delivery.latency_clamps);
            append(line,n);
            /* Scope-local delivery counters, sampled alongside the existing
               500ms diagnostics. These are not RTT, lost-packet counts, frame
               times or a measurement of how long the avatar was holding. */
            n=snprintf(line,sizeof(line),
                "visual_delivery ms=%llu accepted=%llu intervals=%llu underruns=%llu evictions=%llu mean_us=%u variation_us=%u gap_ms=%u peak=%u\r\n",
                (unsigned long long)now,
                (unsigned long long)d.delivery.accepted_snapshots,
                (unsigned long long)d.delivery.positive_intervals,
                (unsigned long long)d.delivery.underrun_events,
                (unsigned long long)d.delivery.history_evictions,
                d.delivery.mean_interval_us,d.delivery.variation_us,
                d.delivery.last_interval_ms,d.delivery.history_peak);
            append(line,n);
        }
    }
}
int CoopVisualTestStart(const wchar_t *path) {
    if(!path || wcslen(path)>=MAX_PATH) return 1;
    wcscpy(log_path,path);
    wchar_t ini[MAX_PATH]; wcscpy(ini,path);
    wchar_t *tail=wcsrchr(ini,L'\\'); if(!tail) return 1; *tail=0;
    size_t length=wcslen(ini);
    if(length+32>=MAX_PATH) return 1;
    wcscat(ini,L"\\visual-test.ini");
    int offline=GetPrivateProfileIntW(L"test",L"visual_once",0,ini)==1;
    ini[length]=0; wcscat(ini,L"\\coop-session.ini");
    network_mode=GetPrivateProfileIntW(L"network",L"visual_only",0,ini)==1;
    if(offline && network_mode) return 2;
    enabled=offline || network_mode;
    if(!enabled) return 0;
    if(network_mode) {
        /* Local opt-in only; never negotiated or accepted from a peer. */
        wchar_t mode[16];
        DWORD count=GetPrivateProfileStringW(L"network",L"avatar_interpolation",L"fixed",
            mode,sizeof(mode)/sizeof(mode[0]),ini);
        if(count>=sizeof(mode)/sizeof(mode[0])-1 ||
            (lstrcmpiW(mode,L"fixed") && lstrcmpiW(mode,L"adaptive"))) {
            enabled=0; record("interpolation_config_refused",0); return 2;
        }
        CoopTimelineConfig config; CoopRemoteTimelineDefaultConfig(&config);
        if(!lstrcmpiW(mode,L"adaptive")) config.mode=COOP_INTERPOLATION_ADAPTIVE;
        if(!CoopRemoteTimelineConfigure(&timeline,&config)) {
            enabled=0; record("interpolation_config_refused",0); return 2;
        }
        record("interpolation_mode",config.mode);
    }
    const wchar_t *conflicts[]={L"\\coop-session.ini",L"\\human-test.ini",
        L"\\model-test.ini",L"\\story-test.ini"};
    for(unsigned int i=0;i<sizeof(conflicts)/sizeof(conflicts[0]);++i) {
        if(network_mode && i==0) continue;
        ini[length]=0; wcscat(ini,conflicts[i]);
        DWORD attributes=GetFileAttributesW(ini),error=GetLastError();
        if(attributes!=INVALID_FILE_ATTRIBUTES ||
            (error!=ERROR_FILE_NOT_FOUND && error!=ERROR_PATH_NOT_FOUND)) {enabled=0; return 2;}
    }
    record(network_mode ? "enabled_visual_network" : "enabled_offline",1); return 0;
}
void CoopVisualTestEvent(unsigned int id) {
    if(!enabled) return;
    if(id==10) ++local_epoch;
    int close=id==10 || id==11 || id==12 || id==14 || id==32 || id==39;
    if(network_mode && close && scene_seen && !scene_ended) {
        scene_ended=1; record("scene_approval_ended",id);
    }
    /* The fixed-scene preview is permanently over after teardown. Normal
       game exit has been observed without event 39, so do not wait for that
       callback alone to notify the peer. Never stop for a pause, initial
       menu teardown, load-start alone or a future non-visual story mode. */
    if(network_mode && scene_seen && !stop_requested && (id==14 || id==11 || id==12))
        stop_due=1;
    if(id==10 || id==11 || id==12 || id==14 || id==39) initialized=loaded=0;
    if(id==13) initialized=1;
    if(id==32) {loaded=0; ready_at=0;}
    if(id==33) loaded=1;
    if(id==34) {paused=1; pause_known=1;}
    if(id==35) {
        /* Quit confirmation can unpause briefly before mission teardown.
           Keep the network handshake live but defer local model allocation.
           Never shorten the initial three-second scene warmup. */
        if(network_mode && paused && initialized && loaded && !scene_ended && ready_at) {
            ULONGLONG now=EventTime();
            ULONGLONG resume=now>UINT64_MAX-350 ? UINT64_MAX : now+350;
            if(resume>ready_at) ready_at=resume;
        }
        paused=0; pause_known=1;
    }
    if(id==4 && !pause_known) paused=1;
    if(close || (network_mode && paused)) invalidate=1;
    if(network_mode) {
        int approved=local_epoch && initialized && loaded && !paused && !scene_ended;
        if(approved) scene_seen=1;
        CoopNetworkPublishVisualScene(approved ? local_epoch : 0);
    }
    if(busy) return;
    busy=1; poll_removed();
    if(invalidate) {
        if(network_mode) CoopRemoteTimelineWithdraw(&timeline);
        if(entity) record("scene_invalidated",id);
        retire();
    }
    else if(id==3 && initialized && loaded && !paused) {
        if(network_mode) {
            ULONGLONG now=EventTime();
            if(!ready_at) ready_at=now>UINT64_MAX-3000 ? UINT64_MAX : now+3000;
            if(now>=ready_at) network_tick();
        } else if(entity) tick();
        else if(!attempted && !pending) {
            if(!ready_at) ready_at=GetTickCount64()+3000;
            if(GetTickCount64()>=ready_at) create(NULL);
        }
    }
    if(invalidate) {
        if(network_mode) CoopRemoteTimelineWithdraw(&timeline);
        retire(); if(!entity) invalidate=0;
    }
    if(stop_due && !entity) {
        /* Nested teardown requests are drained by the outer owner after
           withdrawal. If another thread still owns a live avatar, defer
           the stop until its owner has retired it or lost its identity. */
        stop_due=0;stop_requested=1;
        CoopNetworkStop();
    }
    busy=0;
}
