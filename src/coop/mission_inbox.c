#include "mission_inbox.h"
#include <string.h>

void CoopMissionInboxInit(CoopMissionInbox *q,uint32_t role) {
    if(!q) return;
    atomic_init(&q->head,0); atomic_init(&q->tail,0); atomic_init(&q->overflow,0);
    q->receiver_role=(role==COOP_MISSION_HOST || role==COOP_MISSION_GUEST) ? role : 0;
    memset(q->slots,0,sizeof(q->slots));
}
CoopMissionInboxResult CoopMissionInboxPush(CoopMissionInbox *q,uint32_t sender,
    uint32_t ticket,const unsigned char *bytes,size_t length) {
    if(!q || !ticket || !((q->receiver_role==COOP_MISSION_GUEST && sender==COOP_MISSION_HOST) ||
        (q->receiver_role==COOP_MISSION_HOST && sender==COOP_MISSION_GUEST))) return COOP_INBOX_INVALID;
    CoopMissionPacket packet;
    if(!CoopMissionDecode(bytes,length,&packet)) return COOP_INBOX_INVALID;
    if(q->receiver_role==COOP_MISSION_GUEST) {
        if(packet.type!=COOP_MISSION_SNAPSHOT && packet.type!=COOP_MISSION_DELTA) return COOP_INBOX_INVALID;
    } else if(packet.type!=COOP_MISSION_ACK && packet.type!=COOP_MISSION_RESYNC) return COOP_INBOX_INVALID;
    uint32_t head=atomic_load_explicit(&q->head,memory_order_relaxed);
    uint32_t tail=atomic_load_explicit(&q->tail,memory_order_acquire);
    if((uint32_t)(head-tail)>=COOP_MISSION_INBOX_CAPACITY) {
        atomic_store_explicit(&q->overflow,1,memory_order_release);
        return COOP_INBOX_FULL;
    }
    CoopMissionEnvelope *slot=&q->slots[head%COOP_MISSION_INBOX_CAPACITY];
    slot->authorization_ticket=ticket; slot->sender_role=sender; slot->packet=packet;
    atomic_store_explicit(&q->head,head+1,memory_order_release);
    return COOP_INBOX_QUEUED;
}
int CoopMissionInboxTakeOverflow(CoopMissionInbox *q) {
    if(!q || !atomic_exchange_explicit(&q->overflow,0,memory_order_acq_rel)) return 0;
    uint32_t head=atomic_load_explicit(&q->head,memory_order_acquire);
    atomic_store_explicit(&q->tail,head,memory_order_release);
    return 1;
}
CoopMissionInboxResult CoopMissionInboxPop(CoopMissionInbox *q,uint32_t ticket,
    const CoopMissionScope *scope,CoopMissionEnvelope *out) {
    if(!out) return COOP_INBOX_INVALID;
    memset(out,0,sizeof(*out));
    if(!q || !q->receiver_role) return COOP_INBOX_INVALID;
    if(CoopMissionInboxTakeOverflow(q)) {
        /* Only the consumer owns tail. Never move head or overwrite a slot
           that the producer may currently be publishing. */
        return COOP_INBOX_OVERFLOW;
    }
    uint32_t tail=atomic_load_explicit(&q->tail,memory_order_relaxed);
    uint32_t head=atomic_load_explicit(&q->head,memory_order_acquire);
    if(tail==head) return COOP_INBOX_EMPTY;
    CoopMissionEnvelope item=q->slots[tail%COOP_MISSION_INBOX_CAPACITY];
    atomic_store_explicit(&q->tail,tail+1,memory_order_release);
    if(!ticket || item.authorization_ticket!=ticket || !CoopMissionScopeValid(scope) ||
        !CoopMissionScopeEqual(scope,CoopMissionPacketScope(&item.packet))) return COOP_INBOX_STALE;
    *out=item; return COOP_INBOX_PACKET;
}
