#include "mission_wire.h"
#include <string.h>
const CoopMissionScope *CoopMissionPacketScope(const CoopMissionPacket *p) {
    if(!p) return NULL;
    if(p->type==COOP_MISSION_SNAPSHOT) return &p->payload.snapshot.scope;
    if(p->type==COOP_MISSION_DELTA) return &p->payload.delta.scope;
    if(p->type==COOP_MISSION_ACK || p->type==COOP_MISSION_RESYNC) return &p->payload.control.scope;
    return NULL;
}
static void put32(unsigned char *b,uint32_t n) {
    for(unsigned int i=0;i<4;++i) b[i]=(unsigned char)(n>>(24-8*i));
}
static uint32_t get32(const unsigned char *b) {
    uint32_t n=0; for(unsigned int i=0;i<4;++i) n=(n<<8)|b[i]; return n;
}
static void put64(unsigned char *b,uint64_t n) {put32(b,(uint32_t)(n>>32)); put32(b+4,(uint32_t)n);}
static uint64_t get64(const unsigned char *b) {return ((uint64_t)get32(b)<<32)|get32(b+4);}
static void put_scope(unsigned char *b,const CoopMissionScope *s) {
    put64(b,s->session_id); put64(b+8,s->connection_id);
    put32(b+16,s->world_generation); put32(b+20,s->host_epoch); memcpy(b+24,s->checkpoint_key,32);
}
static void get_scope(const unsigned char *b,CoopMissionScope *s) {
    s->session_id=get64(b); s->connection_id=get64(b+8);
    s->world_generation=get32(b+16); s->host_epoch=get32(b+20); memcpy(s->checkpoint_key,b+24,32);
}
static void put_objective(unsigned char *b,const CoopMissionObjective *o) {
    put32(b,o->id); put32(b+4,o->status); put32(b+8,o->progress); put32(b+12,o->goal);
}
static void get_objective(const unsigned char *b,CoopMissionObjective *o) {
    o->id=get32(b); o->status=get32(b+4); o->progress=get32(b+8); o->goal=get32(b+12);
}
size_t CoopMissionEncode(const CoopMissionPacket *p,unsigned char *out,size_t capacity) {
    if(!p || !out) return 0;
    unsigned char b[COOP_MISSION_WIRE_MAX]={0}; size_t length;
    memcpy(b,"M2MJ",4); b[4]=COOP_MISSION_WIRE_VERSION;
    if(p->type==COOP_MISSION_SNAPSHOT) {
        const CoopMissionSnapshot *s=&p->payload.snapshot;
        if(!CoopMissionSnapshotValid(s)) return 0;
        length=84u+16u*s->count;
        put_scope(b+8,&s->scope); put64(b+64,s->revision); put64(b+72,s->baseline_id); put32(b+80,s->count);
        for(unsigned int i=0;i<s->count;++i) put_objective(b+84+16*i,&s->objectives[i]);
    } else if(p->type==COOP_MISSION_DELTA) {
        const CoopMissionDelta *d=&p->payload.delta;
        if(!CoopMissionDeltaValid(d)) return 0;
        length=96; put_scope(b+8,&d->scope);
        put64(b+64,d->base_revision); put64(b+72,d->revision); put_objective(b+80,&d->objective);
    } else if(p->type==COOP_MISSION_ACK || p->type==COOP_MISSION_RESYNC) {
        if(!CoopMissionScopeValid(&p->payload.control.scope)) return 0;
        if((p->type==COOP_MISSION_RESYNC)!=(p->payload.control.baseline_id!=0)) return 0;
        length=80; put_scope(b+8,&p->payload.control.scope); put64(b+64,p->payload.control.revision);
        put64(b+72,p->payload.control.baseline_id);
    } else return 0;
    if(capacity<length) return 0;
    b[5]=(unsigned char)p->type; memcpy(out,b,length); return length;
}
int CoopMissionDecode(const unsigned char *b,size_t length,CoopMissionPacket *out) {
    if(!out) return 0;
    memset(out,0,sizeof(*out));
    if(!b || length<80 || length>COOP_MISSION_WIRE_MAX || memcmp(b,"M2MJ",4) ||
        b[4]!=COOP_MISSION_WIRE_VERSION || b[6] || b[7]) return 0;
    CoopMissionPacket p={0}; p.type=b[5];
    if(p.type==COOP_MISSION_SNAPSHOT) {
        CoopMissionSnapshot *s=&p.payload.snapshot;
        if(length<84) return 0;
        s->count=get32(b+80);
        if(s->count>COOP_MISSION_OBJECTIVES || length!=84u+16u*s->count) return 0;
        get_scope(b+8,&s->scope); s->revision=get64(b+64); s->baseline_id=get64(b+72);
        for(unsigned int i=0;i<s->count;++i) get_objective(b+84+16*i,&s->objectives[i]);
        if(!CoopMissionSnapshotValid(s)) return 0;
    } else if(p.type==COOP_MISSION_DELTA) {
        CoopMissionDelta *d=&p.payload.delta;
        if(length!=96) return 0;
        get_scope(b+8,&d->scope); d->base_revision=get64(b+64); d->revision=get64(b+72);
        get_objective(b+80,&d->objective);
        if(!CoopMissionDeltaValid(d)) return 0;
    } else if(p.type==COOP_MISSION_ACK || p.type==COOP_MISSION_RESYNC) {
        if(length!=80) return 0;
        get_scope(b+8,&p.payload.control.scope); p.payload.control.revision=get64(b+64);
        p.payload.control.baseline_id=get64(b+72);
        if((p.type==COOP_MISSION_RESYNC)!=(p.payload.control.baseline_id!=0)) return 0;
        if(!CoopMissionScopeValid(&p.payload.control.scope)) return 0;
    } else return 0;
    *out=p; return 1;
}
