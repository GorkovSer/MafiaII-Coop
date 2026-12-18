/* Read-only state adapter for the SHA256-gated GOG build. See RESEARCH.md.
   Called only on the registered game thread. No engine function calls. */
#define WIN32_LEAN_AND_MEAN
#include "telemetry.h"
#include "../net/game_bridge.h"
#include "story_test.h"
#include "script_progress.h"
#include "load_cycle.h"
#include "joe_local_preview.h"
#include "quest_diagnostics.h"
#ifdef COOP_OBSERVER
#include "restore_evidence.h"
#endif
#include "player_control.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static wchar_t evidence_path[MAX_PATH];
static uint32_t epoch;
static CoopLoadCycle load_cycle;
static CoopJoeLocalPreview joe_preview;
static int initialized, loaded, paused, pause_known, last_status = -1;
static ULONGLONG next_sample, next_log, next_progress_log;

/* Only the standalone fixture build substitutes its own pointer storage and
   clock. The game DLL retains the audited singleton and Windows clock. */
#ifdef COOP_TELEMETRY_TEST
extern uintptr_t CoopTelemetryTestGameSlot(void);
extern ULONGLONG CoopTelemetryTestNow(void);
#define GAME_SLOT CoopTelemetryTestGameSlot()
#define SAMPLE_TIME() CoopTelemetryTestNow()
/* Standalone fixture supplies only its own script storage or zero. */
extern uint32_t CoopTelemetryTestScriptSlot(void);
#define SCRIPT_SLOT CoopTelemetryTestScriptSlot()
#else
#define GAME_SLOT ((uintptr_t)0x1abfe14)
#define SAMPLE_TIME() GetTickCount64()
#define SCRIPT_SLOT 0x1abfe24u
#endif

static int copy_at(uintptr_t at, void *out, size_t size) {
    MEMORY_BASIC_INFORMATION region;
    if (!at || VirtualQuery((void *)at, &region, sizeof(region)) != sizeof(region) ||
        region.State != MEM_COMMIT || (region.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return 0;
    uintptr_t end = (uintptr_t)region.BaseAddress + region.RegionSize;
    if (end < at || size > end - at) return 0;
    memcpy(out, (const void *)at, size);
    return 1;
}

static int pointer_at(uintptr_t at, uintptr_t *out) {
    return copy_at(at, out, sizeof(*out)) && *out != 0;
}

static int finite_position(const float xyz[3]) {
    for (unsigned int i = 0; i < 3; ++i)
        if (!isfinite(xyz[i]) || fabsf(xyz[i]) >= 1000000.0f) return 0;
    return 1;
}

/* The observed virtual GetPosition is 0x938250. Its physics path invokes
   vtable+0x54, whose audited implementation 0x18ae690 returns this+0x1d8.
   Read that storage directly; do not invoke a candidate virtual function. */
static int read_player(CoopPlayerSnapshot *out) {
    uintptr_t game, player, vtable, target, physics, physics_vtable, getter, model;
    memset(out, 0, sizeof(*out));
    out->epoch = epoch;
    if (!pointer_at(GAME_SLOT, &game) || !pointer_at(game + 0x118, &player)) return 1;
    if (!pointer_at(player, &vtable) || !pointer_at(vtable + 0x8c, &target) ||
        target != 0x938250) return 2;
    if (!pointer_at(player + 0x190, &physics) || !pointer_at(physics, &physics_vtable) ||
        !pointer_at(physics_vtable + 0x54, &getter) || getter != 0x18ae690) return 3;
    if (!copy_at(physics + 0x1d8, out->position, sizeof(out->position)) ||
        !finite_position(out->position) || !copy_at(player + 0x1c, &out->local_guid, 4)) return 4;
    if (pointer_at(player + 0x60, &model)) {
        out->model_valid = copy_at(model + 0x44, &out->model_position[0], 4) &&
            copy_at(model + 0x54, &out->model_position[1], 4) &&
            copy_at(model + 0x64, &out->model_position[2], 4) && finite_position(out->model_position);
        /* Visual model basis, matching the pinned frame GetDirection path.
           A missing/degenerate basis leaves facing unknown; never invent it
           from velocity, since a standing player may turn in place. */
        uintptr_t model_table;
        float x, y;
        if (pointer_at(model, &model_table) && model_table == 0x191c850 &&
            copy_at(model + 0x3c, &x, 4) && copy_at(model + 0x4c, &y, 4) &&
            isfinite(x) && isfinite(y) && fabsf(x) <= 100 && fabsf(y) <= 100 &&
            x*x+y*y > 0.000001f) {
            out->heading = atan2f(y, x); out->heading_valid = 1;
        }
    }
    return 0;
}

static void append(const char *line, int size) {
    if (size <= 0 || size >= 512) return;
    HANDLE file = CreateFileW(evidence_path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written;
    WriteFile(file, line, (DWORD)size, &written, NULL);
    CloseHandle(file);
}

static int progress_read(void *context, uint32_t address, void *out, size_t size) {
    (void)context;
    return copy_at(address, out, size);
}

static void log_player_control(uint32_t guid) {
    uintptr_t game, player, game_again, player_again;
    CoopPlayerControl control = {0};
    int status = COOP_PLAYER_CONTROL_UNREADABLE;
    if (pointer_at(GAME_SLOT, &game) && pointer_at(game + 0x118, &player)) {
        status = CoopPlayerControlObserve(progress_read, NULL, (uint32_t)player, guid, &control);
        if (!pointer_at(GAME_SLOT, &game_again) || game_again != game ||
            !pointer_at(game_again + 0x118, &player_again) || player_again != player) {
            status = COOP_PLAYER_CONTROL_CHANGED;
            memset(&control, 0, sizeof(control));
        }
    }
    char line[160];
    int size = snprintf(line, sizeof(line),
        "player_control status=%d mode=%lu native_lock_query=%d ownership_verified=0\r\n",
        status, (unsigned long)control.mode, control.native_lock_query);
    append(line, size);
}

/* joe_local_preview and the additive spectator schema are intentionally distinct from
   mission journal status codes. Avoid passing enum ordinals across that boundary. */
static void joe_row_frame(CoopJoeLocalStatus status,uint32_t load,uint64_t now,
                          uint32_t sample,uint32_t local_epoch,uint32_t actor) {
    uint32_t display=status==COOP_JOE_LOCAL_ACTIVE ? 1u : status==COOP_JOE_LOCAL_DONE ? 2u :
                     status==COOP_JOE_LOCAL_FAILED ? 3u : 0u;
    CoopNetworkPublishHostJoe(now,load,display); /* wire unchanged; never publishes the local binding */
    char line[400];
    int size=CoopJoeLocalFormatRows(line,sizeof(line),status,load,now,sample,local_epoch,actor);
    append(line,size); /* together: an interleaved worker cannot split the two local rows */
}
static void joe_row(CoopJoeLocalStatus status,uint32_t load,uint64_t now) {
    joe_row_frame(status,load,now,0,0,0);
}
static void drop_joe(uint64_t now) {
    if(joe_preview.status) joe_row(COOP_JOE_LOCAL_HIDDEN,joe_preview.load_starts,now);
    CoopJoeLocalDrop(&joe_preview);
}
static void log_script_progress(unsigned int event_id,CoopScriptProgress *same_tick) {
    int transition = event_id == 10 || event_id == 11 || event_id == 12 || event_id == 13 ||
        event_id == 14 || event_id == 19 || event_id == 20 || event_id == 21 ||
        event_id == 27 || event_id == 32 || event_id == 33 || event_id == 39;
    if (!evidence_path[0] || (!transition && event_id != 3 && event_id != 4 && event_id != 22)) return;
    ULONGLONG now = SAMPLE_TIME();
    int log_due=transition || now>=next_progress_log;
    if (!log_due && !same_tick) return;
    if(log_due) next_progress_log=now+500;
    CoopScriptProgress progress;
    CoopProgressStatus status = CoopReadScriptProgress(progress_read, NULL, SCRIPT_SLOT, &progress);
    /* A preview frame cannot use chapter data cached from another tick.
       Reuse this read when ordinary logging and quest sampling coincide. */
    if(status==COOP_PROGRESS_OBSERVED && same_tick) *same_tick=progress;
    if(!log_due) return;
    char line[512];
    int size = snprintf(line, sizeof(line),
        "script_progress ms=%llu event=%u epoch=%lu load_starts=%lu load_phase=%u initialized=%d loaded=%d paused=%d status=%d world_verified=0 checkpoint_verified=0",
        (unsigned long long)now, event_id, (unsigned long)epoch,
        (unsigned long)load_cycle.starts, (unsigned int)load_cycle.phase,
        initialized, loaded, paused, (int)status);
    if (size <= 0 || (size_t)size >= sizeof(line)) return;
    int tail;
    if (status == COOP_PROGRESS_OBSERVED)
        tail = snprintf(line + size, sizeof(line) - (size_t)size, " mission_number=%lu mission_part=%lu\r\n",
            (unsigned long)progress.mission_number, (unsigned long)progress.mission_part);
    else tail = snprintf(line + size, sizeof(line) - (size_t)size, "\r\n");
    if (tail <= 0 || (size_t)tail >= sizeof(line) - (size_t)size) return;
    append(line, size + tail);
}

int CoopTelemetryStart(const wchar_t *path) {
    if (path && wcslen(path) < MAX_PATH) wcscpy(evidence_path, path);
    if(CoopQuestDiagnosticsStart(path))return 1;
    if(CoopStoryTestStart(path))return 1;
    CoopNetworkSetJoeObserverConfigured(CoopQuestDiagnosticsJoeConfigured());
    return CoopNetworkStart(path);
}

void CoopTelemetryEvent(unsigned int event_id) {
    CoopQuestJoeFrame quest;
    CoopQuestDiagnosticsFrame(event_id,&quest);
    /* Diagnostic only: published pose/world epochs and permissions unchanged. */
    CoopLoadCycleObserve(&load_cycle,event_id);
    uint64_t joe_now=0;
    if(quest.owner) {
        CoopJoeLocalStatus before=joe_preview.status;
        uint32_t previous_load=joe_preview.load_starts;
        if(quest.gap) CoopJoeLocalEvent(&joe_preview,39,load_cycle.starts);
        CoopJoeLocalEvent(&joe_preview,event_id,load_cycle.starts);
        if(before || joe_preview.last_ms || quest.sampled) {
            joe_now=SAMPLE_TIME();
            CoopJoeLocalExpire(&joe_preview,joe_now);
            if(before && !joe_preview.status) joe_row(COOP_JOE_LOCAL_HIDDEN,previous_load,joe_now);
        }
    }
    CoopStoryTestEvent(event_id);
    if (event_id == 10) { ++epoch; initialized = loaded = 0; last_status = -1; next_sample = next_log = 0; }
    if (event_id == 13) initialized = 1;
    if (event_id == 32) loaded = 0;
    if (event_id == 33) loaded = 1;
    if (event_id == 34) {paused = 1; pause_known = 1;}
    if (event_id == 35) {paused = 0; pause_known = 1;}
    /* A final paused-frame callback can arrive AFTER explicit unpause. Do not
       let that stale frame relatch pause; lifecycle events own the known state.
       Before any lifecycle observation, paused frames still fail closed. */
    if (event_id == 4 && !pause_known) paused = 1;
    if (event_id == 11 || event_id == 12 || event_id == 14 || event_id == 39) initialized = loaded = 0;
    /* A pause can stop ordinary ticks completely. Invalidate the published
       position at the pause callback instead of retaining it for the worker's
       two-second producer-stall timeout. Only an explicit unpause allows
       subsequent loaded ticks to republish. */
    if (!initialized || !loaded || paused)
        CoopNetworkPublish(epoch, NULL);
    CoopScriptProgress joe_progress={0};
    int joe_tick=quest.sampled && event_id==3 && initialized && loaded && !paused &&
        load_cycle.phase==COOP_LOAD_FINISH_OBSERVED && joe_preview.ready &&
        joe_preview.load_starts==load_cycle.starts && evidence_path[0];
    if(quest.sampled && !joe_tick) drop_joe(joe_now);
    log_script_progress(event_id,joe_tick ? &joe_progress : NULL);
    if (event_id == 39) CoopNetworkStop();
    if (event_id != 3 || !initialized || !loaded || paused || !evidence_path[0]) return;
    ULONGLONG now = SAMPLE_TIME();
    int pose_due=now>=next_sample;
    if (!pose_due && !joe_tick) return;
    if(pose_due) next_sample=now+50;
    CoopPlayerSnapshot snapshot;
    int status = read_player(&snapshot);
    if(joe_tick) {
        CoopJoeLocalStatus before=joe_preview.status;
        uint64_t read_at=SAMPLE_TIME();
        int fresh=read_at>=quest.ms && read_at-quest.ms<=250;
        if(CoopQuestDiagnosticsTakeGap()) CoopJoeLocalEvent(&joe_preview,39,load_cycle.starts);
        CoopJoeLocalSample(&joe_preview,quest.ms,
            !status && snapshot.model_valid && fresh ? snapshot.local_guid : 0,
            joe_progress.mission_number,joe_progress.mission_part,quest.state);
        /* Heartbeats bound the lifetime of a visible row even if the owner
           stops ticking altogether. Do not emit a terminal on first sight. */
        if(joe_preview.status || before)
            joe_row_frame(joe_preview.status,joe_preview.load_starts,quest.ms,quest.index,snapshot.epoch,snapshot.local_guid);
        if(quest.last) drop_joe(read_at);
    }
    if(!pose_due) return; /* A diagnostic frame never changes pose/restore cadence. */
    char line[512];
#ifdef COOP_OBSERVER
    CoopRestoreEvidencePlayer(!status && snapshot.model_valid ? snapshot.local_guid : 0,now);
#endif
    if (status != last_status) {
        int size = snprintf(line, sizeof(line), "player_reader_status=%d epoch=%lu thread=%lu\r\n",
            status, (unsigned long)epoch, (unsigned long)GetCurrentThreadId());
        append(line, size);
        last_status = status;
    }
    if (status) { CoopNetworkPublish(epoch, NULL); return; }
    CoopNetworkPublishPose(epoch, snapshot.position, snapshot.heading_valid ? &snapshot.heading : NULL);
    if (now < next_log) return;
    next_log = now + 500;
    log_player_control(snapshot.local_guid);
    int size = snprintf(line, sizeof(line),
        "player_sample ms=%llu epoch=%lu guid=%lu xyz=%.5f,%.5f,%.5f model_valid=%d model=%.5f,%.5f,%.5f heading_valid=%d heading=%.6f\r\n",
        (unsigned long long)now, (unsigned long)snapshot.epoch, (unsigned long)snapshot.local_guid,
        (double)snapshot.position[0], (double)snapshot.position[1], (double)snapshot.position[2],
        snapshot.model_valid, (double)snapshot.model_position[0], (double)snapshot.model_position[1],
        (double)snapshot.model_position[2], snapshot.heading_valid, (double)snapshot.heading);
    append(line, size);
}
