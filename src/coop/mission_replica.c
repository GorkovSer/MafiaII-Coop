#include "mission_replica.h"
#include <string.h>
static void control(const CoopMissionState *s,uint32_t type,CoopMissionResponse *out) {
    if(type==COOP_MISSION_RESYNC && (!s->expected_baseline || s->baseline_exhausted)) return;
    out->packet.type=type;
    out->packet.payload.control.scope=s->state.scope;
    out->packet.payload.control.revision=s->state.revision;
    out->packet.payload.control.baseline_id=type==COOP_MISSION_RESYNC ? s->expected_baseline : 0;
    out->present=1;
}
int CoopMissionRequestSnapshot(const CoopMissionState *s,CoopMissionResponse *out) {
    if(!out) return 0;
    memset(out,0,sizeof(*out));
    if(!s || !s->bound || s->role!=COOP_MISSION_GUEST || !s->needs_snapshot ||
        !s->expected_baseline || s->baseline_exhausted) return 0;
    control(s,COOP_MISSION_RESYNC,out); return 1;
}
CoopMissionResult CoopMissionHandle(CoopMissionState *s,uint32_t sender,
    const CoopMissionPacket *p,CoopMissionResponse *out) {
    if(out) memset(out,0,sizeof(*out));
    if(!s || !p || !out || !s->bound ||
        !((s->role==COOP_MISSION_HOST && sender==COOP_MISSION_GUEST) ||
          (s->role==COOP_MISSION_GUEST && sender==COOP_MISSION_HOST))) return COOP_MISSION_INVALID;
    if(s->role==COOP_MISSION_HOST) {
        if(p->type!=COOP_MISSION_ACK && p->type!=COOP_MISSION_RESYNC) return COOP_MISSION_INVALID;
        if((p->type==COOP_MISSION_RESYNC)!=(p->payload.control.baseline_id!=0)) return COOP_MISSION_INVALID;
        if(!CoopMissionScopeEqual(&s->state.scope,&p->payload.control.scope) ||
            p->payload.control.revision>s->state.revision) return COOP_MISSION_INVALID;
        if(p->type==COOP_MISSION_ACK) {
            if(p->payload.control.revision<s->acknowledged_revision) return COOP_MISSION_STALE;
            if(p->payload.control.revision==s->acknowledged_revision) return COOP_MISSION_UNCHANGED;
            return CoopMissionAcknowledge(s,&p->payload.control.scope,p->payload.control.revision) ?
                COOP_MISSION_APPLIED : COOP_MISSION_INVALID;
        }
        out->packet.type=COOP_MISSION_SNAPSHOT;
        if(!CoopMissionExport(s,&out->packet.payload.snapshot)) {
            memset(out,0,sizeof(*out)); return COOP_MISSION_INVALID;
        }
        out->packet.payload.snapshot.baseline_id=p->payload.control.baseline_id;
        out->present=1; return COOP_MISSION_APPLIED;
    }
    CoopMissionResult result;
    if(p->type==COOP_MISSION_SNAPSHOT) result=CoopMissionReceiveSnapshot(s,&p->payload.snapshot);
    else if(p->type==COOP_MISSION_DELTA) result=CoopMissionReceiveDelta(s,&p->payload.delta);
    else return COOP_MISSION_INVALID;
    if(result==COOP_MISSION_APPLIED || result==COOP_MISSION_UNCHANGED || result==COOP_MISSION_STALE) {
        if(s->needs_snapshot) control(s,COOP_MISSION_RESYNC,out);
        else if(s->have_baseline) control(s,COOP_MISSION_ACK,out);
    } else if(result==COOP_MISSION_NEED_SNAPSHOT || result==COOP_MISSION_CONFLICT || result==COOP_MISSION_FULL) {
        control(s,COOP_MISSION_RESYNC,out);
    }
    return result;
}
