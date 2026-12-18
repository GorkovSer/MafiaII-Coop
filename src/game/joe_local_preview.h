#ifndef COOP_JOE_LOCAL_PREVIEW_H
#define COOP_JOE_LOCAL_PREVIEW_H
#include <stdint.h>
#include <stddef.h>

/* Local, read-only display telemetry for an explicitly enabled key-2 probe.
   None of these numbers identify a shared checkpoint, grant or mission.
   Call Event in order on the owner thread. Never cache a quest frame for
   another callback, and never send this value to a mission journal. */
typedef enum {
    COOP_JOE_LOCAL_HIDDEN=0, COOP_JOE_LOCAL_ACTIVE,
    COOP_JOE_LOCAL_DONE, COOP_JOE_LOCAL_FAILED
} CoopJoeLocalStatus;
typedef struct {
    uint32_t load_starts, player, loading, ready, terminal_seen;
    uint64_t last_ms;
    CoopJoeLocalStatus status;
} CoopJoeLocalPreview;
void CoopJoeLocalEvent(CoopJoeLocalPreview *s, unsigned event, uint32_t load_starts);
void CoopJoeLocalDrop(CoopJoeLocalPreview *s);
void CoopJoeLocalExpire(CoopJoeLocalPreview *s,uint64_t now);
/* quest_state is -1 (absent/ambiguous) or a fully matched control history's
   slot 5 state (0/1/2). Require two adjacent ACTIVE samples before a terminal. */
void CoopJoeLocalSample(CoopJoeLocalPreview *s,uint64_t now,uint32_t player,
                        uint32_t chapter,uint32_t part,int quest_state);
/* Local log only. If complete, append the exact scalar sample binding to
   the compatible UI row in a single write. No pointers, coordinates or
   guest data. No decoder in a network or gameplay path consumes this row. */
int CoopJoeLocalFormatRows(char *out,size_t cap,CoopJoeLocalStatus status,
                           uint32_t load,uint64_t ms,uint32_t sample,uint32_t epoch,uint32_t actor);
#endif
