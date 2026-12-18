#include "joe_local_preview.h"
#include <stdio.h>

void CoopJoeLocalDrop(CoopJoeLocalPreview *s) {
    s->player=0;s->last_ms=0;s->status=COOP_JOE_LOCAL_HIDDEN;
}
static void close_observation(CoopJoeLocalPreview *s) {
    CoopJoeLocalDrop(s);s->loading=0;s->ready=0;
}
void CoopJoeLocalEvent(CoopJoeLocalPreview *s,unsigned event,uint32_t starts) {
    if(event==32) {
        close_observation(s);
        /* LoadCycle's count saturates. Never reuse the exhausted generation. */
        if(starts && starts>s->load_starts) {
            s->load_starts=starts;s->loading=1;s->terminal_seen=0;
        }
    } else if(event==33) {
        int ordered=s->loading && starts==s->load_starts;
        close_observation(s);s->ready=ordered!=0;
    } else if(event==9 || event==10 || event==13) {
        if(!s->loading) close_observation(s);
    } else if(event==11 || event==12 || event==14 || event==20 ||
              event==21 || event==39) {
        close_observation(s);
    } else if(event!=3 && event!=5 && event!=7) {
        /* Includes pause/unpause and non-ordinary ticks; require fresh
           evidence after the break. A recorded terminal cannot be replayed. */
        CoopJoeLocalDrop(s);
    }
}
void CoopJoeLocalExpire(CoopJoeLocalPreview *s,uint64_t now) {
    if(s->last_ms && (now<s->last_ms || now-s->last_ms>1000))
        CoopJoeLocalDrop(s);
}
void CoopJoeLocalSample(CoopJoeLocalPreview *s,uint64_t now,uint32_t player,
                        uint32_t chapter,uint32_t part,int q) {
    if(!s->ready || !now || !player || chapter!=2 || part!=1 || q<0 || q>2) {
        CoopJoeLocalDrop(s);return;
    }
    CoopJoeLocalExpire(s,now);
    if((s->player && s->player!=player) || (s->last_ms && now<=s->last_ms))
        CoopJoeLocalDrop(s);
    if(s->terminal_seen) {
        /* Heartbeat only the uninterrupted, already observed terminal.
           Reacquiring the same-name slot later cannot resurrect this result. */
        if(s->player!=player || !s->last_ms ||
           (s->status!=COOP_JOE_LOCAL_DONE && s->status!=COOP_JOE_LOCAL_FAILED) ||
           (s->status==COOP_JOE_LOCAL_DONE ? q!=1 : q!=2)) {
            CoopJoeLocalDrop(s);return;
        }
    } else if(q==0) {
        s->status=s->last_ms ? COOP_JOE_LOCAL_ACTIVE : COOP_JOE_LOCAL_HIDDEN;
    } else {
        /* Observing an already-finished history is NOT seeing its transition. */
        s->terminal_seen=1;
        if(s->status!=COOP_JOE_LOCAL_ACTIVE) {CoopJoeLocalDrop(s);return;}
        s->status=q==1 ? COOP_JOE_LOCAL_DONE : COOP_JOE_LOCAL_FAILED;
    }
    s->player=player;s->last_ms=now;
}

int CoopJoeLocalFormatRows(char *out,size_t cap,CoopJoeLocalStatus status,
                           uint32_t load,uint64_t ms,uint32_t sample,uint32_t epoch,uint32_t actor) {
    const char *label=status==COOP_JOE_LOCAL_ACTIVE ? "active" :
        status==COOP_JOE_LOCAL_DONE ? "done" : status==COOP_JOE_LOCAL_FAILED ? "failed" : "withdrawn";
    if(!out || !cap || (unsigned)status>(unsigned)COOP_JOE_LOCAL_FAILED) return 0;
    int n=snprintf(out,cap,
        "joe_local_observation status=%s load_starts=%lu observer_only=1 shared_attempt_verified=0 guest_applied=0 ms=%llu\r\n",
        label,(unsigned long)load,(unsigned long long)ms);
    if(n<=0 || (size_t)n>=cap) return 0;
    if(status==COOP_JOE_LOCAL_HIDDEN || !ms || !load || !sample || sample>1200 || !epoch || !actor) return n;
    int k=snprintf(out+n,cap-(size_t)n,
        "joe_frame_link sample=%lu ms=%llu load_starts=%lu epoch=%lu actor=%lu status=%s local_only=1\r\n",
        (unsigned long)sample,(unsigned long long)ms,(unsigned long)load,(unsigned long)epoch,(unsigned long)actor,label);
    return k>0 && (size_t)k<cap-(size_t)n ? n+k : 0;
}
