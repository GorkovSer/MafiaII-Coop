/* Two separate fixture processes, loopback only, synthetic authority.
   The host gets sanitized observations. The guest gets no host logfile. */
static void pair_progress(Endpoint *e,uint32_t revision) {
    ULONGLONG until=GetTickCount64()+5000;
    while(GetTickCount64()<until) {
        service(e);step(e);
        if(e->role==COOP_MISSION_HOST) {
            if(e->state.acknowledged_revision==revision) return;
        } else if(CoopMissionReady(&e->state) && e->state.state.revision==revision) return;
        Sleep(1);
    }
    assert(!"Missing expected Joe fixture revision");
}
static void pair_connect(Endpoint *e,uint16_t port) {
    ENetAddress address={0};
    assert(!enet_address_set_host_ip(&address,"127.0.0.1"));
    int host=e->role==COOP_MISSION_HOST;
    e->host=enet_host_create(&address,1,3,0,0);
    assert(e->host && e->host->address.port);
    e->host->maximumPacketSize=COOP_MISSION_WIRE_MAX;
    if(host) {printf("loopback_port=%u\n",e->host->address.port);fflush(stdout);}
    else {
        address.port=port;
        e->peer=enet_host_connect(e->host,&address,3,0);assert(e->peer);
    }
    ULONGLONG until=GetTickCount64()+5000;
    while(GetTickCount64()<until && (!e->peer || e->peer->state!=ENET_PEER_STATE_CONNECTED)) {
        service(e);Sleep(1);
    }
    assert(e->peer && e->peer->state==ENET_PEER_STATE_CONNECTED);
}
static void pair_host(Endpoint *h) {
    CoopRestoreChain r={.generation=40};CoopJoeAttempt a={0};
    CoopMissionWithdraw(&h->state);
    assert(CoopJoeInit(&a,&h->state,&h->pump,&r,h->scope.session_id));
    joe_load(&a,&r,2,1);
    CoopJoeGrant grant={h->scope,r.generation,713};
    assert(CoopMissionBind(&h->state,&grant.scope));
    uint32_t count=frame_word();
    assert(count>=5 && count<=1200);
    for(uint32_t i=0;i<count;++i) {
        CoopQuestObservation q={0};
        uint32_t ms=frame_word();
        q.key=frame_word();q.kind=frame_word();q.state=frame_word();q.child_count=frame_word();
        assert(q.child_count==(i<count-2 ? 6u : 7u));
        for(uint32_t j=0;j<q.child_count;++j) {
            CoopObjectiveObservation *c=&q.children[j];
            c->slot=frame_word();c->text_id=frame_word();c->state=frame_word();
            c->name_words[0]=frame_word();c->name_words[1]=frame_word();
        }
        if(i<3) {
            CoopChainSample(&r,ms,7,2,1,&q);
            if(i==0) {assert(r.phase==COOP_CHAIN_RETURNED);continue;}
            assert(r.phase==(i==1 ? COOP_CHAIN_ACTIVE : COOP_CHAIN_FINISHED));
            assert(CoopJoeObserve(&a,&grant,ms,NULL)==COOP_MISSION_APPLIED);
            assert(h->state.state.revision==i && h->state.state.count==1);
            if(i==1) pair_connect(h,0);
            pair_progress(h,i);
        } else {
            uint32_t mapped=q.child_count==7 ? 714u : 0;
            CoopMissionResult result=CoopJoeFollow(&a,&grant,ms,7,2,1,&q,mapped);
            if(i+1<count) {
                assert(result==COOP_MISSION_UNCHANGED && h->state.state.count==1 &&
                       h->state.state.revision==2 && !h->pump.pending.present);
            } else {
                assert(result==COOP_MISSION_APPLIED && h->state.state.revision==3);
                assert(CoopJoeFollow(&a,&grant,ms,7,2,1,&q,mapped)!=COOP_MISSION_APPLIED);
                pair_progress(h,3);
            }
        }
    }
    char extra;assert(scanf(" %c",&extra)==EOF);
    printf("PASS host observations=%u ack=3 scope=synthetic game=0\n",count);
}
static void pair_guest(Endpoint *g,uint16_t port,int replay) {
    CoopRestoreChain local={.generation=300};
    CoopQuestObservation q[3]={0};uint32_t ms[3]={0};joeframes(q,ms,replay);
    guest_local_load(&local,q,ms);
    CoopJoeGrant view={g->scope,local.generation,713};
    pair_connect(g,port);
    for(uint32_t i=1;i<=3;++i) {
        pair_progress(g,i);
        if(replay) {
            /* An independent local trace, not an engine apply. After revision
               one, this process sees its own DONE first. A host still marked
               ACTIVE is not displayable; no guest event is sent upstream. */
            const uint32_t now=i==1 ? ms[1] : i==2 ? ms[2] : ms[2]+1001;
            uint32_t candidate=CoopJoeGuestStatus(&g->state,&view,&local,now);
            if(i==1) {
                assert(candidate==COOP_OBJECTIVE_ACTIVE);
                CoopChainSample(&local,ms[2],93,2,1,&q[2]);
                assert(local.phase==COOP_CHAIN_FINISHED);
                assert(!CoopJoeGuestStatus(&g->state,&view,&local,ms[2]));
                assert(g->state.state.objectives[0].status==COOP_OBJECTIVE_ACTIVE);
            } else if(i==2) assert(candidate==COOP_OBJECTIVE_DONE);
            else assert(!candidate); /* Local terminal is past freshness. */
        } else {
            /* Fresh simulated local ACTIVE even after DONE at host. */
            CoopChainSample(&local,ms[1]+i*250,93,2,1,&q[1]);
            uint32_t joe=CoopJoeGuestStatus(&g->state,&view,&local,ms[1]+i*250);
            assert(joe==(i==1 ? COOP_OBJECTIVE_ACTIVE : COOP_OBJECTIVE_DONE));
        }
        CoopMissionSnapshot *s=&g->state.state;
        assert(s->count==(i==3 ? 2u : 1u) && s->objectives[0].id==713);
        if(i==3) assert(s->objectives[1].id==714 && s->objectives[1].status==COOP_OBJECTIVE_ACTIVE);
        assert(s->objectives[0].status==(i==1 ? COOP_OBJECTIVE_ACTIVE : COOP_OBJECTIVE_DONE));
        printf("host_observation revision=%u joe=%s garage=%s local_joe=%s engine_apply=0\n",
               i,i==1 ? "active" : "done",i==3 ? "active" : "unknown",
               replay ? (i==1 ? "done_conflict" : i==2 ? "done" : "expired") : "active");
    }
    assert(local.phase==(replay ? COOP_CHAIN_FINISHED : COOP_CHAIN_ACTIVE));
    puts("PASS guest journal=3 hud=0 engine_apply=0");
}
static int joe_pair(uint16_t port,int replay) {
    assert(!enet_initialize());
    CoopMissionScope scope={.session_id=91,.connection_id=27,.world_generation=5,
        .host_epoch=1,.checkpoint_key={13}};
    Endpoint e;init(&e,port ? COOP_MISSION_GUEST : COOP_MISSION_HOST,&scope);
    if(port) pair_guest(&e,port,replay); else pair_host(&e);
    e.retiring=1;
    if(!port) enet_peer_disconnect(e.peer,0);
    ULONGLONG until=GetTickCount64()+3000;
    while(e.peer->state!=ENET_PEER_STATE_DISCONNECTED && GetTickCount64()<until) {
        service(&e);Sleep(1);
    }
    assert(e.peer->state==ENET_PEER_STATE_DISCONNECTED);
    assert(CoopMissionPumpRetire(&e.pump,&e.state,e.ticket));
    assert(CoopMissionReady(&e.state)==!port);
    enet_host_destroy(e.host);enet_deinitialize();return 0;
}
