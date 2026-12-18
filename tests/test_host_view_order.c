/* Controlled two-socket ENet fixture for legitimate duplicate/delayed host
   snapshots. No game, no mission or physical world and no remote servers. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../src/net/session.h"
#include "../src/net/host_view_log.h"
#include "../src/net/host_view_opt.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef struct {ENetHost *server;ENetPeer *peer;CoopSession guest;uint64_t session;
    CoopMessage query;uint32_t scopes,rows,withdrawals,pairs,delivered; char row[256],scope[160];} Pair;
static void event(void *context,const char *name) {
    Pair *p=context;
    if(!strcmp(name,"host_view_pair")) {
        char line[256];if(CoopHostViewFormatPair(line,sizeof(line),"guest",p->guest.session,p->guest.view.nonce,
            p->guest.connections,p->guest.config.build,GetTickCount64()))++p->pairs;
    }
    if(!strcmp(name,"host_view_delivery")) {
        char line[160];if(CoopHostViewFormatDelivery(line,sizeof(line),"guest",p->guest.view.request,
            p->guest.view.delivery_load,p->guest.view.delivery_status,GetTickCount64()))++p->delivered;
    }
    if(!strcmp(name,"host_view_scope")) {
        if(CoopHostViewFormatScope(p->scope,sizeof(p->scope),p->guest.session,p->guest.connections,
                                  GetTickCount64()))++p->scopes;
    }
    if(!strcmp(name,"host_view_row")) {
        if(CoopHostViewFormatRow(p->row,sizeof(p->row),p->guest.session,p->guest.connections,
            GetTickCount64(),p->guest.view.deadline,p->guest.view.load_floor,p->guest.view.status))++p->rows;
        if(!p->guest.view.status)++p->withdrawals;
    }
}
static int transmit(Pair *p,CoopMessage *m,unsigned channel) {
    unsigned char bytes[COOP_WIRE_MAX];size_t n=CoopWireEncode(m,bytes);
    if(!n || !p->peer)return 0;
    ENetPacket *packet=enet_packet_create(bytes,n,ENET_PACKET_FLAG_RELIABLE);
    if(!packet)return 0;
    if(enet_peer_send(p->peer,(enet_uint8)channel,packet)<0){enet_packet_destroy(packet);return 0;}
    enet_host_flush(p->server);return 1;
}
static void step(Pair *p) {
    CoopSessionTick(&p->guest);
    if(p->guest.host)enet_host_flush(p->guest.host);
    ENetEvent e;
    while(enet_host_service(p->server,&e,0)>0) {
        if(e.type==ENET_EVENT_TYPE_CONNECT)p->peer=e.peer;
        else if(e.type==ENET_EVENT_TYPE_RECEIVE) {
            CoopMessage m;
            if(CoopWireDecode(e.packet->data,e.packet->dataLength,&m)) {
                if(m.type==COOP_HELLO) {
                    CoopMessage w={0};w.type=COOP_WELCOME;w.session=p->session;
                    w.player_id=2;w.capabilities=m.capabilities;w.module_version=m.module_version;
                    (void)transmit(p,&w,0);
                }
                if(m.type==COOP_VIEW_REQUEST)p->query=m;
            }
            enet_packet_destroy(e.packet);
        }
    }
    Sleep(3);
}
static void pump(Pair *p,unsigned ms) {
    uint64_t until=GetTickCount64()+ms;do {step(p);}while(GetTickCount64()<until);
}
static int next_query(Pair *p,uint32_t last,unsigned ms) {
    uint64_t until=GetTickCount64()+ms;
    do {step(p);if(p->query.view_request>last && p->guest.view.waiting)return 1;}while(GetTickCount64()<until);
    return 0;
}
static CoopMessage snapshot(Pair *p,uint32_t load,uint32_t status,uint32_t age) {
    CoopMessage m={0};m.type=COOP_VIEW_SAMPLE;m.session=p->session;m.view_nonce=p->query.view_nonce;
    m.view_request=p->query.view_request;m.view_load=load;m.view_status=status;m.view_age=age;return m;
}
#define REQUIRE(x,why) do {if(!(x)){fprintf(stderr,"FAIL host view ordering: %s\n",why);goto done;}}while(0)
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    char *end;unsigned long port=strtoul(argv[1],&end,10);if(!*argv[1] || *end || port<1024 || port>=65535)return 2;
    Pair p={0};p.session=0x0102030405060708ULL;
    int result=1,enet_started=0;CoopSession invalid={0};
    uint32_t caps=COOP_CAP_TELEMETRY|COOP_CAP_VISUAL_SCENE|COOP_CAP_HOST_VIEW;
    CoopSessionConfig c={0};c.role=COOP_GUEST;c.address="127.0.0.1";c.port=(uint16_t)port;
    c.auto_reconnect=1;c.capabilities=caps;c.module_version=COOP_MODULE_VERSION;c.request_host_view=1;
    memcpy(c.build,CoopGameBuild,32);
    REQUIRE(!CoopHostViewConsent(1,1,L"0",1) && !CoopHostViewConsent(1,1,L"",0) &&
       !CoopHostViewConsent(1,1,L"1other",6) && !CoopHostViewConsent(1,1,L"1 ",2) &&
       !CoopHostViewConsent(1,1,NULL,0) && !CoopHostViewConsent(0,1,L"1",1) &&
       !CoopHostViewConsent(1,0,L"1",1) && CoopHostViewConsent(1,1,L"1",1),
       "local key2 does NOT imply share/request; only exact new opt-in");
    CoopSessionConfig unsupported=c;unsupported.capabilities=COOP_CAP_TELEMETRY|COOP_CAP_VISUAL_SCENE;
    REQUIRE(CoopSessionStart(&invalid,&unsupported,NULL,NULL)==1,"old capability cannot enable guest view");
    unsupported=c;unsupported.role=COOP_HOST;unsupported.auto_reconnect=0;
    REQUIRE(CoopSessionStart(&invalid,&unsupported,NULL,NULL)==1,"host cannot subscribe to guest quest");
    unsupported=c;unsupported.request_host_view=0;unsupported.share_host_view=1;
    REQUIRE(CoopSessionStart(&invalid,&unsupported,NULL,NULL)==1,"guest cannot opt in as host");
    unsupported=c;unsupported.request_host_view=0;unsupported.role=COOP_HOST;unsupported.auto_reconnect=0;
    REQUIRE(!CoopSessionStart(&invalid,&unsupported,NULL,NULL),"legacy local-only host still starts");
    CoopSessionHostView(&invalid,100,1,COOP_VIEW_DONE);
    REQUIRE(!invalid.host_observed.at && !invalid.host_observed.status,"unshared local host observation never enters network state");
    CoopSessionStop(&invalid);
    REQUIRE(!enet_initialize(),"enet");enet_started=1;
    ENetAddress a={0};a.port=c.port;enet_address_set_host_ip(&a,"127.0.0.1");
    p.server=enet_host_create(&a,1,2,0,0);REQUIRE(p.server,"server");p.server->checksum=enet_crc32;
    REQUIRE(!CoopSessionStart(&p.guest,&c,event,&p),"guest");REQUIRE(next_query(&p,0,1800),"first query");
    REQUIRE(p.guest.ready && p.scopes==1 && p.query.view_nonce && !p.guest.view.status,"empty fresh scope");
    REQUIRE(strstr(p.scope,"joe_host_scope session_id=0102030405060708 connection_generation=1 ms="),
            "scope records admitted guest and connection");
    CoopMessage a1=snapshot(&p,7,1,10),m=a1;uint32_t req=a1.view_request;
    m.view_nonce^=0x55;REQUIRE(transmit(&p,&m,0),"other connection nonce");m=a1;m.session++;
    REQUIRE(transmit(&p,&m,0),"old session");m=a1;m.view_request++;
    REQUIRE(transmit(&p,&m,0) && transmit(&p,&a1,1),"other poll or channel");pump(&p,40);
    REQUIRE(!p.rows && !p.pairs && !p.delivered && p.guest.view.waiting && !p.guest.world.ready,"nothing unrelated displayed");
    REQUIRE(transmit(&p,&a1,0),"current active");pump(&p,40);
    REQUIRE(p.rows==1 && p.pairs==1 && !p.delivered && p.guest.view.status==1 && p.guest.view.load_floor==7 &&
        p.guest.view.deadline==p.guest.view.request_at+990,"only current active; host relative age deducted");
    REQUIRE(strstr(p.row,"joe_host_observation status=active load_starts=7 session_id=0102030405060708 connection_generation=1 spectator_only=1 shared_attempt_verified=0 guest_applied=0"),
            "visible row explicitly distinguishes host from guest apply");
    uint64_t deadline=p.guest.view.deadline;
    REQUIRE(transmit(&p,&a1,0),"duplicate");pump(&p,35);
    REQUIRE(p.rows==1 && p.guest.view.deadline==deadline,"duplicate cannot extend freshness");
    REQUIRE(next_query(&p,req,1300),"next poll");m=snapshot(&p,7,2,0);req=m.view_request;
    REQUIRE(transmit(&p,&m,0),"done");pump(&p,40);
    REQUIRE(p.delivered==1 && p.guest.view.status==2 && p.guest.view.terminal_floor==2,"same-load terminal");
    REQUIRE(next_query(&p,req,1300),"terminal rollback");m=snapshot(&p,7,1,0);req=m.view_request;
    REQUIRE(transmit(&p,&m,0),"late active");pump(&p,40);
    REQUIRE(!p.guest.view.status && p.guest.view.terminal_floor==2,"old active cannot replace done");
    REQUIRE(next_query(&p,req,1300),"replay");m=snapshot(&p,8,1,0);req=m.view_request;
    REQUIRE(transmit(&p,&m,0),"next load active");pump(&p,40);
    REQUIRE(p.guest.view.status==1 && p.guest.view.load_floor==8 && !p.guest.view.terminal_floor,"new load");
    REQUIRE(next_query(&p,req,1300),"old load result");m=snapshot(&p,7,2,0);req=m.view_request;
    REQUIRE(transmit(&p,&m,0),"previous load");pump(&p,40);
    REQUIRE(!p.guest.view.status && p.guest.view.load_floor==8,"older done cannot be attributed to replay");
    REQUIRE(next_query(&p,req,1300),"nearly old sample");m=snapshot(&p,8,3,970);req=m.view_request;
    Sleep(55);REQUIRE(transmit(&p,&m,0),"reply delayed");pump(&p,35);
    REQUIRE(!p.guest.view.status && !p.guest.view.terminal_floor,"host age plus whole guest poll age exceeds TTL");
    REQUIRE(next_query(&p,req,1300),"fresh later terminal");m=snapshot(&p,8,3,0);req=m.view_request;
    REQUIRE(transmit(&p,&m,0),"failed");pump(&p,35);
    REQUIRE(p.delivered==2 && p.guest.view.status==3 && !p.guest.world.ready,"no physical authority");
    pump(&p,1020);REQUIRE(!p.guest.view.status && p.guest.ready,"missing reply expires display without hang");
    uint64_t old_nonce=m.view_nonce;
    enet_peer_disconnect_now(p.peer,COOP_DISCONNECT_HOST_CLOSED);enet_host_flush(p.server);p.peer=NULL;
    memset(&p.query,0,sizeof(p.query));
    REQUIRE(next_query(&p,0,5200),"reconnect poll (same host session)");
    REQUIRE(p.scopes==2 && p.guest.connections==2 && p.guest.view.nonce!=old_nonce &&
        !p.guest.view.load_floor && !p.guest.view.terminal_floor,"new scope no resurrected load/terminal");
    CoopMessage current=snapshot(&p,1,1,0);m=current;m.view_nonce=old_nonce;
    REQUIRE(transmit(&p,&m,0),"earlier connection ID1");pump(&p,35);
    REQUIRE(!p.guest.view.status && p.guest.view.waiting,"reused request sequence needs the fresh nonce");
    REQUIRE(transmit(&p,&current,0),"current after reconnect");pump(&p,35);
    REQUIRE(p.pairs==2 && p.delivered==2 && p.guest.view.status==1 && p.guest.view.load_floor==1 && !p.guest.world.ready,"fresh in new scope");
    req=p.query.view_request;REQUIRE(next_query(&p,req,1300),"withdraw poll");m=snapshot(&p,0,0,0);
    REQUIRE(transmit(&p,&m,0),"host withdraw");pump(&p,30);
    REQUIRE(!p.guest.view.status && p.withdrawals>=3 && p.guest.ready && !p.guest.world.ready,
        "withdrawals do not grant or revoke gameplay authority");
    REQUIRE(strstr(p.row,"status=withdrawn load_starts=1 session_id=0102030405060708 connection_generation=2") &&
            strstr(p.row,"valid_for_ms=0\r\n"),"withdrawal cannot be rendered as new or fresh");
    puts("PASS host-view ordering: correct nonce/session/poll/channel; duplicate, replay, old terminal, total age, timeout, reconnect, withdrawal; no world grant");
    result=0;
done:
    CoopSessionStop(&invalid);CoopSessionStop(&p.guest);if(p.server)enet_host_destroy(p.server);if(enet_started)enet_deinitialize();
    return result;
}
