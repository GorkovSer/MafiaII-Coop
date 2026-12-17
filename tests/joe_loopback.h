/* Reuse the actual ENet endpoints, fenced pump, full-baseline recovery and
   ACK path from test_mission_enet.c. Every permission/scope is synthetic.
   Optional stdin contains only the three audited Joe observations. */
#include "../src/coop/joe_attempt.h"
static uint32_t frame_word(void) {
    unsigned int value=0;
    assert(scanf("%u",&value)==1);
    return value;
}
static void joeframes(CoopQuestObservation *q,uint32_t *ms,int replay) {
    static const unsigned ids[]={251010001,251010037,251010002,251010003,251010032,251010003};
    for(unsigned t=0;t<3;++t) {
        ms[t]=replay ? frame_word() : 100+t*500;
        assert(ms[t] && (!t || (ms[t]>ms[t-1] && ms[t]-ms[t-1]<=1000)));
        q[t].key=replay ? frame_word() : 2;
        q[t].kind=replay ? frame_word() : 12;
        q[t].state=replay ? frame_word() : 0;
        q[t].child_count=replay ? frame_word() : 6;
        assert(q[t].child_count==6);
        for(unsigned i=0;i<6;++i) {
            CoopObjectiveObservation *c=&q[t].children[i];
            if(replay) {
                c->slot=frame_word();c->text_id=frame_word();c->state=frame_word();
                c->name_words[0]=frame_word();c->name_words[1]=frame_word();
            } else {
                char name[16]; snprintf(name,sizeof(name),"%010u",ids[i]);
                c->slot=i;c->text_id=ids[i];c->state=i<5 || t==2;
                assert(CoopQuestNameFromAscii(name,10,c->name_words));
            }
        }
    }
    if(replay) {char extra;assert(scanf(" %c",&extra)==EOF);}
}
static void joe_load(CoopJoeAttempt *a,CoopRestoreChain *r,unsigned mode,unsigned epoch) {
    CoopChainRequest(r,1,mode,0xa000);
    assert(CoopJoeRequest(a)==epoch && !a->host->bound && !a->pump->pending.present);
    assert(!CoopJoeRequest(a)); /* same callback */
    CoopChainRead(r,1,0);CoopChainOuter(r,1);
    CoopChainEvent(r,32);CoopChainEvent(r,33);CoopChainReturn(r,1,1,50);
    assert(r->phase==COOP_CHAIN_RETURNED);
}
static void joe_bind(Endpoint *h,Endpoint *g,CoopJoeGrant *grant) {
    h->scope=g->scope=grant->scope;
    ++h->ticket;++g->ticket;
    assert(CoopMissionBind(&h->state,&grant->scope));
    assert(CoopMissionBind(&g->state,&grant->scope) && !CoopMissionReady(&g->state));
}
static uint64_t joe_leave(Endpoint *h,Endpoint *g) {
    uint64_t nonce=g->state.accepted_baseline;
    h->retiring=g->retiring=1;
    /* Wait for the host to consume the guest's close before reusing its
       single peer slot. A pair of immediate resets leaves old close frames
       in both UDP queues and is not a completed guest disconnect. */
    enet_peer_disconnect_now(g->peer,0);
    ULONGLONG deadline=GetTickCount64()+3000;
    while(h->peer->state!=ENET_PEER_STATE_DISCONNECTED && GetTickCount64()<deadline) {
        service(h);Sleep(1);
    }
    assert(h->peer->state==ENET_PEER_STATE_DISCONNECTED);
    h->peer=g->peer=NULL;
    h->enabled=g->enabled=0;
    assert(CoopMissionFencePublish(&h->fence,h->ticket));
    assert(CoopMissionFencePublish(&g->fence,g->ticket));
    assert(CoopMissionPumpRetire(&h->pump,&h->state,h->ticket));
    assert(CoopMissionPumpRetire(&g->pump,&g->state,g->ticket));
    assert(!CoopMissionReady(&g->state) && CoopMissionReady(&h->state));
    return nonce;
}
static void joe_rejoin(Endpoint *h,Endpoint *g,ENetAddress *address,uint64_t nonce) {
    ++h->scope.connection_id; ++h->scope.world_generation;
    g->scope=h->scope;++h->ticket;++g->ticket;
    assert(CoopMissionHostRebind(&h->state,&h->scope));
    assert(CoopMissionBind(&g->state,&g->scope) && !CoopMissionReady(&g->state));
    g->peer=enet_host_connect(g->host,address,3,0);assert(g->peer);
    ULONGLONG until=GetTickCount64()+3000;
    while((!h->peer || h->peer->state!=ENET_PEER_STATE_CONNECTED ||
          g->peer->state!=ENET_PEER_STATE_CONNECTED) && GetTickCount64()<until) {
        service(h);service(g);Sleep(1);
    }
    assert(h->peer && h->peer->state==ENET_PEER_STATE_CONNECTED && g->peer->state==ENET_PEER_STATE_CONNECTED);
    h->retiring=g->retiring=0;h->enabled=g->enabled=1;
    settle(h,g);
    assert(g->state.accepted_baseline>nonce);
}
static void guest_local_load(CoopRestoreChain *r,const CoopQuestObservation *q,const uint32_t *ms) {
    CoopChainRequest(r,1,2,0xb000);CoopChainRead(r,1,0);CoopChainOuter(r,1);
    CoopChainEvent(r,32);CoopChainEvent(r,33);CoopChainReturn(r,1,1,50);
    CoopChainSample(r,ms[0],93,2,1,&q[0]);CoopChainSample(r,ms[1],93,2,1,&q[1]);
    assert(r->phase==COOP_CHAIN_ACTIVE);
}
static void joe_guards(const CoopQuestObservation *q,const uint32_t *ms) {
    CoopRestoreChain r={0};CoopJoeAttempt a={0};
    CoopMissionState host;CoopMissionPump pump;
    CoopMissionInit(&host,COOP_MISSION_HOST);CoopMissionPumpInit(&pump);
    assert(CoopJoeInit(&a,&host,&pump,&r,501));
    CoopMissionScope w={.session_id=501,.connection_id=77,.world_generation=12,.checkpoint_key={99}};
    CoopMissionObjective next={42,COOP_OBJECTIVE_ACTIVE,0,1};
    for(unsigned epoch=1;epoch<=7;++epoch) {
        joe_load(&a,&r,1,epoch);w.host_epoch=epoch;++w.world_generation;
        assert(CoopMissionBind(&host,&w));
        CoopJoeGrant grant={w,r.generation,31};
        CoopChainSample(&r,ms[0],7,2,1,&q[0]);CoopChainSample(&r,ms[1],7,2,1,&q[1]);
        if(epoch==1) {
            CoopChainSample(&r,ms[2],7,2,1,&q[2]);
            assert(CoopJoeObserve(&a,&grant,ms[2],NULL)==COOP_MISSION_STALE && !host.state.count);
            continue;
        }
        assert(CoopJoeObserve(&a,&grant,ms[1],NULL)==COOP_MISSION_APPLIED);
        if(epoch==4) CoopChainSample(&r,ms[1]+1,7,2,1,&q[1]); /* missed active frame */
        if(epoch==5) {
            ++w.connection_id;assert(CoopMissionHostRebind(&host,&w));
            grant.scope=w; /* old terminal cannot cross a new connection */
        }
        if(epoch==6)
            assert(CoopMissionPumpSetBatch(&pump,&host,&w,&next,1)==COOP_MISSION_APPLIED);
        CoopChainSample(&r,ms[2],7,2,1,&q[2]);assert(r.phase==COOP_CHAIN_FINISHED);
        if(epoch==2 || epoch==3) {
            assert(CoopJoeObserve(&a,epoch==2 ? NULL : &grant,ms[2]+(epoch==3),NULL)==COOP_MISSION_INVALID);
            assert(!host.bound && !pump.pending.present && !a.open);
            assert(CoopJoeObserve(&a,&grant,ms[2],NULL)!=COOP_MISSION_APPLIED);
        } else if(epoch<7) {
            assert(CoopJoeObserve(&a,&grant,ms[2],NULL)==COOP_MISSION_STALE);
            assert(host.state.objectives[0].status==COOP_OBJECTIVE_ACTIVE);
        } else {
            assert(CoopJoeObserve(&a,&grant,ms[2],&next)==COOP_MISSION_APPLIED);
            assert(pump.pending.present && pump.pending.packet.type==COOP_MISSION_SNAPSHOT);
            const CoopMissionSnapshot *s=&pump.pending.packet.payload.snapshot;
            assert(s->revision==3 && s->count==2 && s->objectives[0].status==COOP_OBJECTIVE_DONE &&
                s->objectives[1].id==42 && s->objectives[1].status==COOP_OBJECTIVE_ACTIVE);
        }
    }
    a.last_attempt=UINT32_MAX;CoopChainRequest(&r,1,1,0xa000);
    assert(!CoopJoeRequest(&a) && !host.bound && !pump.pending.present);
}
static void joe_follow_guards(const CoopQuestObservation *q,const uint32_t *ms) {
    CoopRestoreChain r={0};CoopJoeAttempt a={0};
    CoopMissionState host;CoopMissionPump pump;
    CoopMissionInit(&host,COOP_MISSION_HOST);CoopMissionPumpInit(&pump);
    assert(CoopJoeInit(&a,&host,&pump,&r,502));
    CoopMissionScope w={.session_id=502,.connection_id=70,.world_generation=30,.checkpoint_key={9}};
    for(unsigned n=1;n<=17;++n) {
        joe_load(&a,&r,2,n);w.host_epoch=n;++w.world_generation;
        assert(CoopMissionBind(&host,&w));
        CoopJoeGrant grant={w,r.generation,31};
        CoopChainSample(&r,ms[0],7,2,1,&q[0]);CoopChainSample(&r,ms[1],7,2,1,&q[1]);
        assert(CoopJoeObserve(&a,&grant,ms[1],NULL)==COOP_MISSION_APPLIED);
        CoopChainSample(&r,ms[2],7,2,1,&q[2]);
        assert(CoopJoeObserve(&a,&grant,ms[2],NULL)==COOP_MISSION_APPLIED);
        uint64_t t=(uint64_t)ms[2]+500;
        assert(CoopJoeFollow(&a,&grant,t,7,2,1,&q[2],0)==COOP_MISSION_UNCHANGED);
        CoopQuestObservation garage=q[2];garage.child_count=7;
        CoopObjectiveObservation *last=&garage.children[6];
        last->slot=6;last->text_id=251010034;
        assert(CoopQuestNameFromAscii("0251010034",10,last->name_words));
        assert(CoopJoeFollow(&a,&grant,t+500,7,2,1,&garage,42)==COOP_MISSION_UNCHANGED);
        if(n==15) {
            ++w.connection_id;assert(CoopMissionHostRebind(&host,&w));
            grant.scope=w;
            assert(CoopJoeFollow(&a,&grant,t+1000,7,2,1,&garage,42)==COOP_MISSION_UNCHANGED);
            assert(host.state.count==1);
            assert(CoopJoeFollow(&a,&grant,t+1500,7,2,1,&garage,42)==COOP_MISSION_APPLIED);
            assert(host.state.count==2);
            continue;
        }
        CoopQuestObservation sample=garage;
        CoopJoeGrant g=grant;
        if(n==1) sample.children[5].state=0;
        if(n==2) ++sample.children[3].name_words[1];
        if(n==3) sample.children[6].state=1;
        if(n==4) ++sample.children[6].name_words[0];
        if(n==5) ++g.generation;
        if(n==6 || n>=16) CoopChainEvent(&r,34);
        if(n==7) CoopChainEvent(&r,32);
        if(n==8) {
            ++w.connection_id;assert(CoopMissionHostRebind(&host,&w));
        }
        if(n==9) sample.child_count=6;
        uint64_t observed=t+(n==10 ? 1501 : n==11 ? 500 : 1000);
        assert(CoopJoeFollow(&a,n==12 ? NULL : &g,observed,n==13 ? 8 : 7,
               2,1,&sample,n==14 ? 43 : 42)!=COOP_MISSION_APPLIED);
        assert(!a.follow_ms && !a.garage_seen);
        assert(CoopJoeFollow(&a,&grant,t+1000,7,2,1,&garage,42)!=COOP_MISSION_APPLIED);
        if(n==7 || n==12) assert(!host.bound && !pump.pending.present);
        else assert(host.bound && host.state.count==1 && host.state.revision==2 &&
                    host.state.objectives[0].status==COOP_OBJECTIVE_DONE);
        if(n>=16) {
            CoopChainEvent(&r,35);
            if(n==16) CoopChainEvent(&r,14);
            assert(CoopJoeFollow(&a,n==17 ? NULL : &grant,t+1500,7,2,1,&garage,42)==COOP_MISSION_STALE);
            assert(!host.bound && !pump.pending.present);
        }
    }
}
static void joe_loopback(Endpoint *h,Endpoint *g,ENetAddress *address,int replay) {
    CoopQuestObservation q[3]={0};uint32_t ms[3]={0};joeframes(q,ms,replay);joe_guards(q,ms);joe_follow_guards(q,ms);
    CoopRestoreChain r={.generation=40};CoopJoeAttempt a={0};
    CoopMissionWithdraw(&h->state);
    assert(!CoopJoeInit(&a,&g->state,&g->pump,&r,h->scope.session_id));
    assert(CoopJoeInit(&a,&h->state,&h->pump,&r,h->scope.session_id));
    joe_load(&a,&r,2,1);
    CoopJoeGrant grant={h->scope,r.generation,713};
    grant.scope.host_epoch=a.last_attempt;
    /* Even a full load and a unique active slot are not a physical grant. */
    CoopChainSample(&r,ms[0],7,2,1,&q[0]);
    assert(CoopJoeObserve(&a,&grant,r.transition.observed_ms,NULL)==COOP_MISSION_INVALID);
    CoopChainSample(&r,ms[1],7,2,1,&q[1]);
    assert(r.phase==COOP_CHAIN_ACTIVE && r.generation!=grant.scope.host_epoch);
    assert(CoopJoeObserve(&a,NULL,r.transition.observed_ms,NULL)==COOP_MISSION_INVALID);
    assert(CoopJoeObserve(&a,&grant,r.transition.observed_ms,NULL)==COOP_MISSION_INVALID && !h->state.bound);
    joe_bind(h,g,&grant);
    CoopJoeGrant bad=grant;
    ++bad.scope.checkpoint_key[0];assert(CoopJoeObserve(&a,&bad,r.transition.observed_ms,NULL)==COOP_MISSION_STALE);
    bad=grant; ++bad.generation;assert(CoopJoeObserve(&a,&bad,r.transition.observed_ms,NULL)==COOP_MISSION_STALE);
    assert(CoopJoeObserve(&a,&grant,r.transition.observed_ms,NULL)==COOP_MISSION_APPLIED);
    assert(CoopJoeObserve(&a,&grant,r.transition.observed_ms,NULL)==COOP_MISSION_UNCHANGED);
    settle(h,g);
    assert(g->state.state.revision==1 && g->state.state.count==1 &&
        g->state.state.objectives[0].id==713 && g->state.state.objectives[0].status==COOP_OBJECTIVE_ACTIVE);
    CoopRestoreChain local={.generation=300};
    guest_local_load(&local,q,ms);
    CoopJoeGrant view=grant;view.generation=local.generation;
    assert(!CoopJoeGuestStatus(&g->state,&grant,&local,ms[1])); /* wrong local generation */
    assert(!CoopJoeGuestStatus(&h->state,&view,&local,ms[1])); /* wrong role */
    assert(!CoopJoeGuestStatus(&g->state,&view,&local,ms[1]+1001));
    assert(CoopJoeGuestStatus(&g->state,&view,&local,ms[1])==COOP_OBJECTIVE_ACTIVE);
    CoopChainSample(&r,ms[2],7,2,1,&q[2]);assert(r.phase==COOP_CHAIN_FINISHED);
    bad=grant; ++bad.objective_id;
    assert(CoopJoeObserve(&a,&bad,r.transition.observed_ms,NULL)==COOP_MISSION_STALE && h->state.state.revision==1);
    assert(CoopJoeObserve(&a,&grant,r.transition.observed_ms,NULL)==COOP_MISSION_APPLIED);
    assert(CoopJoeObserve(&a,&grant,r.transition.observed_ms,NULL)!=COOP_MISSION_APPLIED);
    settle(h,g);
    assert(g->state.state.revision==2 && g->state.state.count==1 &&
        g->state.state.objectives[0].status==COOP_OBJECTIVE_DONE && h->state.acknowledged_revision==2);
    assert(CoopJoeGuestStatus(&g->state,&view,&local,ms[2])==COOP_OBJECTIVE_DONE);
    assert(local.phase==COOP_CHAIN_ACTIVE); /* display != engine apply */
    /* A pause after a fully acknowledged result must not roll it back,
       even when the next callback uses the disarmed Follow entry point. */
    CoopChainEvent(&r,34);
    assert(CoopJoeFollow(&a,&grant,ms[2]+100,7,2,1,&q[2],0)==COOP_MISSION_STALE);
    CoopChainEvent(&r,35);
    assert(CoopJoeObserve(&a,&grant,ms[2]+101,NULL)==COOP_MISSION_STALE);
    assert(!a.follow_ms && !a.garage_seen && h->state.bound &&
           h->state.state.revision==2 && h->state.acknowledged_revision==2 &&
           h->state.state.objectives[0].status==COOP_OBJECTIVE_DONE && !h->pump.pending.present);
    uint64_t prior=joe_leave(h,g);
    joe_rejoin(h,g,address,prior);
    assert(!CoopJoeGuestStatus(&g->state,&view,&local,ms[2])); /* old connection */
    view.scope=g->scope;
    assert(CoopJoeGuestStatus(&g->state,&view,&local,ms[2])==COOP_OBJECTIVE_DONE);
    assert(g->state.state.revision==2 && g->state.state.objectives[0].status==COOP_OBJECTIVE_DONE);
    CoopMissionSnapshot old;assert(CoopMissionExport(&h->state,&old));
    /* Leave a valid old snapshot and ACK in flight across Replay. The
       receiving adapters must reject both as stale before touching state. */
    CoopMissionPacket late={0};late.type=COOP_MISSION_SNAPSHOT;
    late.payload.snapshot=old;
    unsigned char bytes[COOP_MISSION_WIRE_MAX];
    size_t n=CoopMissionEncode(&late,bytes,sizeof(bytes));
    assert(n && CoopMissionEnetSend(&h->adapter,h->ticket,bytes,n));
    memset(&late,0,sizeof(late));late.type=COOP_MISSION_ACK;
    late.payload.control.scope=g->scope;late.payload.control.revision=g->state.state.revision;
    n=CoopMissionEncode(&late,bytes,sizeof(bytes));
    assert(n && CoopMissionEnetSend(&g->adapter,g->ticket,bytes,n));
    enet_host_flush(h->host);enet_host_flush(g->host);
    unsigned old_h=h->stale_received,old_g=g->stale_received;
    h->allow_stale=g->allow_stale=1;
    CoopJoeGrant stale=grant;
    joe_load(&a,&r,1,2); /* same save, new attempt */
    grant.scope=h->scope; grant.scope.host_epoch=a.last_attempt;
    ++grant.scope.world_generation;grant.generation=r.generation;
    joe_bind(h,g,&grant);
    CoopChainSample(&r,ms[0],7,2,1,&q[0]);CoopChainSample(&r,ms[1],7,2,1,&q[1]);
    assert(CoopJoeObserve(&a,&stale,r.transition.observed_ms,NULL)==COOP_MISSION_STALE);
    assert(CoopJoeObserve(&a,&grant,r.transition.observed_ms,NULL)==COOP_MISSION_APPLIED);settle(h,g);
    h->allow_stale=g->allow_stale=0;
    assert(h->stale_received>old_h && g->stale_received>old_g);
    assert(CoopMissionReceiveSnapshot(&g->state,&old)==COOP_MISSION_INVALID);
    assert(g->state.state.revision==1 && g->state.state.objectives[0].status==COOP_OBJECTIVE_ACTIVE);
    assert(!CoopJoeGuestStatus(&g->state,&view,&local,ms[2])); /* old host attempt */
    guest_local_load(&local,q,ms);view.scope=g->scope;view.generation=local.generation;
    assert(CoopJoeGuestStatus(&g->state,&view,&local,ms[1])==COOP_OBJECTIVE_ACTIVE);
    /* Simulated failure, never mislabeled as an observed gameplay failure. */
    CoopQuestObservation failed=q[2];failed.children[5].state=2;
    CoopChainSample(&r,ms[2],7,2,1,&failed);
    CoopMissionObjective next={714,COOP_OBJECTIVE_ACTIVE,0,1};
    assert(CoopJoeObserve(&a,&grant,r.transition.observed_ms,&next)==COOP_MISSION_INVALID && h->state.state.revision==1);
    assert(CoopJoeObserve(&a,&grant,r.transition.observed_ms,NULL)==COOP_MISSION_APPLIED);settle(h,g);
    assert(g->state.state.count==1 && g->state.state.objectives[0].status==COOP_OBJECTIVE_FAILED);
    assert(CoopJoeGuestStatus(&g->state,&view,&local,ms[2])==COOP_OBJECTIVE_FAILED);
    CoopChainEvent(&r,34);
    assert(CoopJoeObserve(&a,&grant,ms[2]+1,NULL)==COOP_MISSION_STALE);
    assert(h->state.bound && h->state.acknowledged_revision==2 &&
           h->state.state.objectives[0].status==COOP_OBJECTIVE_FAILED);
    CoopChainEvent(&local,34);
    assert(!CoopJoeGuestStatus(&g->state,&view,&local,ms[2]));
    /* Guest leaves while Joe is ACTIVE. The host completes the goal while
       offline and independently confirms an optional next objective. Dropping
       outbound queues must not discard the authoritative host snapshot. */
    joe_load(&a,&r,1,3);
    grant.scope=h->scope;grant.scope.host_epoch=a.last_attempt;
    ++grant.scope.world_generation;grant.generation=r.generation;
    joe_bind(h,g,&grant);
    CoopChainSample(&r,ms[0],7,2,1,&q[0]);CoopChainSample(&r,ms[1],7,2,1,&q[1]);
    assert(CoopJoeObserve(&a,&grant,ms[1],NULL)==COOP_MISSION_APPLIED);
    settle(h,g);
    guest_local_load(&local,q,ms);view.scope=g->scope;view.generation=local.generation;
    assert(CoopJoeGuestStatus(&g->state,&view,&local,ms[1])==COOP_OBJECTIVE_ACTIVE);
    uint64_t nonce=joe_leave(h,g);
    assert(!CoopJoeGuestStatus(&g->state,&view,&local,ms[1]));
    uint64_t sent=h->adapter.sent;
    CoopChainSample(&r,ms[2],7,2,1,&q[2]);
    assert(CoopJoeObserve(&a,&grant,ms[2],&next)==COOP_MISSION_APPLIED);
    assert(CoopJoeObserve(&a,&grant,ms[2],&next)!=COOP_MISSION_APPLIED);
    CoopMissionFencedPumpReport offline=CoopMissionPumpTickFenced(&h->fence,&h->pump,
        &h->inbox,&h->state,0,&h->scope,CoopMissionOutboxSink,&h->outbox,1);
    assert(offline.work.status==COOP_PUMP_WAIT_TRANSPORT && !offline.work.responses_queued &&
           h->adapter.sent==sent && !h->pump.pending.present && h->state.state.revision==3 &&
           h->state.acknowledged_revision==1 && g->state.state.revision==1);
    joe_rejoin(h,g,address,nonce);
    assert(!CoopJoeGuestStatus(&g->state,&view,&local,ms[2]));
    view.scope=g->scope;
    assert(CoopJoeGuestStatus(&g->state,&view,&local,ms[2])==COOP_OBJECTIVE_DONE);
    assert(h->state.acknowledged_revision==3 && g->state.state.revision==3 &&
           g->state.state.count==2 && g->state.state.objectives[1].id==next.id &&
           g->state.state.objectives[1].status==COOP_OBJECTIVE_ACTIVE);
    /* Another load of the same save starts with no connected guest. The
       host gets its own test scope before the peer, never inherits a guest
       revision, and must still be able to finish after late admission. */
    nonce=joe_leave(h,g);
    sent=h->adapter.sent;
    joe_load(&a,&r,2,4);
    grant.scope=h->scope;grant.scope.host_epoch=a.last_attempt;
    ++grant.scope.world_generation;grant.generation=r.generation;
    h->scope=grant.scope;
    assert(CoopMissionBind(&h->state,&grant.scope));
    CoopChainSample(&r,ms[0],7,2,1,&q[0]);CoopChainSample(&r,ms[1],7,2,1,&q[1]);
    assert(CoopJoeObserve(&a,&grant,ms[1],NULL)==COOP_MISSION_APPLIED);
    offline=CoopMissionPumpTickFenced(&h->fence,&h->pump,&h->inbox,&h->state,
        0,&h->scope,CoopMissionOutboxSink,&h->outbox,1);
    assert(offline.work.status==COOP_PUMP_WAIT_TRANSPORT && h->adapter.sent==sent &&
           !h->pump.pending.present && h->state.state.revision==1 && !CoopMissionReady(&g->state));
    joe_rejoin(h,g,address,nonce);
    assert(!CoopJoeGuestStatus(&g->state,&view,&local,ms[1]));
    guest_local_load(&local,q,ms);view.scope=g->scope;view.generation=local.generation;
    assert(CoopJoeGuestStatus(&g->state,&view,&local,ms[1])==COOP_OBJECTIVE_ACTIVE);
    assert(g->state.state.revision==1 && g->state.state.count==1);
    /* The connection changed; first observe one fresh ACTIVE on this scope.
       Rebase timestamps instead of inferring an unseen in-game frame. */
    grant.scope=h->scope;
    uint64_t resume=(uint64_t)ms[1]+100;
    CoopChainSample(&r,resume,7,2,1,&q[1]);
    CoopChainSample(&local,resume,93,2,1,&q[1]);
    assert(CoopJoeObserve(&a,&grant,resume,NULL)==COOP_MISSION_UNCHANGED);
    uint64_t finish=(uint64_t)ms[2]+100;
    CoopChainSample(&r,finish,7,2,1,&q[2]);
    assert(CoopJoeObserve(&a,&grant,finish,NULL)==COOP_MISSION_APPLIED);
    settle(h,g);
    CoopChainSample(&local,finish,93,2,1,&q[1]);
    assert(CoopJoeGuestStatus(&g->state,&view,&local,finish)==COOP_OBJECTIVE_DONE);
    assert(h->state.acknowledged_revision==2 && g->state.state.revision==2);
    /* A guest leaves during the simulated cutscene, while a validated
       host continues to observe six completed children. Rejoin must get
       Joe DONE and no garage until two fresh seven-child observations. */
    uint64_t through=finish;
    for(unsigned i=1;i<=204;++i) {
        through+=500;
        if(i==40) nonce=joe_leave(h,g);
        if(i==150) {
            joe_rejoin(h,g,address,nonce);
            assert(g->state.state.revision==2 && g->state.state.count==1 &&
                   g->state.state.objectives[0].status==COOP_OBJECTIVE_DONE);
            grant.scope=h->scope;
        }
        assert(CoopJoeFollow(&a,&grant,through,7,2,1,&q[2],0)==COOP_MISSION_UNCHANGED);
    }
    CoopQuestObservation garage=q[2];garage.child_count=7;
    garage.children[6].slot=6;garage.children[6].text_id=251010034;
    assert(CoopQuestNameFromAscii("0251010034",10,garage.children[6].name_words));
    assert(CoopJoeFollow(&a,&grant,through+500,7,2,1,&garage,714)==COOP_MISSION_UNCHANGED);
    assert(h->state.state.revision==2 && !h->pump.pending.present);
    assert(CoopJoeFollow(&a,&grant,through+1000,7,2,1,&garage,714)==COOP_MISSION_APPLIED);
    settle(h,g);
    assert(g->state.state.revision==3 && g->state.state.count==2 &&
           g->state.state.objectives[1].id==714 && g->state.state.objectives[1].status==COOP_OBJECTIVE_ACTIVE);
    CoopChainEvent(&r,11);
    assert(CoopJoeObserve(&a,&grant,r.transition.observed_ms,NULL)==COOP_MISSION_STALE && !h->state.bound);
    assert(CoopMissionPumpWithdraw(&g->pump,&g->state) && !CoopMissionReady(&g->state));
    printf("PASS Joe frames=%s local UDP active->done once ACK=2 pause_persisted=1 rejoin=done replay=active stale_refused=1 simulated_failure=1 offline_done_next=1 late_admission=1 cutscene_rejoin=1 scope=synthetic engine_apply=0\n",
        replay ? "audited-stdin" : "synthetic");
}
