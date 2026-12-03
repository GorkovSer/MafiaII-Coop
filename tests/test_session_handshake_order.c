/* Real ENet channels; deliberately delayed WELCOME. Synthetic data only. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../src/net/session.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int send_raw(ENetHost *host,ENetPeer *peer,CoopMessage *message,unsigned channel,int reliable) {
    unsigned char bytes[COOP_WIRE_MAX];size_t n=CoopWireEncode(message,bytes);
    if(!n)return 0;
    ENetPacket *p=enet_packet_create(bytes,n,reliable?ENET_PACKET_FLAG_RELIABLE:0);
    if(!p)return 0;
    if(enet_peer_send(peer,(enet_uint8)channel,p)<0){enet_packet_destroy(p);return 0;}
    enet_host_flush(host);return 1;
}
static void pump(ENetHost *server,ENetPeer **peer,CoopSession *guest) {
    ENetEvent e;
    while(enet_host_service(server,&e,0)>0) {
        if(e.type==ENET_EVENT_TYPE_CONNECT)*peer=e.peer;
        if(e.type==ENET_EVENT_TYPE_RECEIVE)enet_packet_destroy(e.packet);
    }
    CoopSessionTick(guest);Sleep(5);
}
#define CHECK(x,label) do{if(!(x)){fprintf(stderr,"FAIL handshake order: %s\n",label);goto done;}}while(0)
static int run(uint16_t port,unsigned early_channel) {
    CoopSession guest={0};ENetHost *server=NULL;ENetPeer *peer=NULL;int result=1;
    CHECK(!enet_initialize(),"ENet initialization");
    ENetAddress address={0};enet_address_set_host_ip(&address,"127.0.0.1");address.port=port;
    server=enet_host_create(&address,1,2,0,0);CHECK(server,"raw server");
    server->checksum=enet_crc32;
    CoopSessionConfig c={0};c.role=COOP_GUEST;c.address="127.0.0.1";c.port=port;
    c.auto_reconnect=1;c.capabilities=COOP_CAP_TELEMETRY;c.module_version=COOP_MODULE_VERSION;
    memcpy(c.build,CoopGameBuild,32);
    CHECK(!CoopSessionStart(&guest,&c,NULL,NULL),"guest starts");
    ULONGLONG until=GetTickCount64()+2000;
    while(GetTickCount64()<until && (!peer || !guest.guest_connected))pump(server,&peer,&guest);
    CHECK(peer && guest.guest_connected && !guest.ready,"connected before application welcome");
    uint32_t deadline=guest.deadline;
    CoopMessage state={0};state.type=COOP_STATE;state.session=123;state.sequence=2;
    state.player_id=1;state.epoch=1;state.active=1;state.position[0]=9;
    CHECK(send_raw(server,peer,&state,early_channel,0),"send early state");
    until=GetTickCount64()+2000;
    while(GetTickCount64()<until && !guest.stale && !guest.retry_blocked)pump(server,&peer,&guest);
    if(early_channel==0) {
        CHECK(guest.retry_blocked && !guest.ready && !guest.have_sequence,"wrong-channel phase still refuses");
    } else {
        CHECK(guest.stale==1 && !guest.retry_blocked && guest.peer && !guest.ready &&
            !guest.have_sequence && !guest.remote_active && !guest.received_states &&
            !guest.session && !guest.player_id && guest.deadline==deadline,"early state ignored without authority/deadline");
        CoopMessage welcome={0};welcome.type=COOP_WELCOME;welcome.session=123;
        welcome.sequence=1;welcome.player_id=2;welcome.capabilities=c.capabilities;
        welcome.module_version=c.module_version;
        CHECK(send_raw(server,peer,&welcome,0,1),"send delayed welcome");
        until=GetTickCount64()+2000;
        while(GetTickCount64()<until && !guest.ready)pump(server,&peer,&guest);
        CHECK(guest.ready && guest.session==123,"welcome accepted after early state");
        state.sequence=3;CHECK(send_raw(server,peer,&state,1,0),"send post-welcome state");
        until=GetTickCount64()+2000;
        while(GetTickCount64()<until && !guest.remote_active)pump(server,&peer,&guest);
        CHECK(guest.remote_active && guest.received_states==1 && guest.rx_sequence==3 &&
            guest.remote.position[0]==9,"only new post-welcome state accepted");
    }
    result=0;
done:
    CoopSessionStop(&guest);if(server)enet_host_destroy(server);enet_deinitialize();return result;
}
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    char *end;unsigned long port=strtoul(argv[1],&end,10);
    if(!*argv[1] || *end || port<1024 || port>=65535)return 2;
    if(run((uint16_t)port,1) || run((uint16_t)(port+1),0))return 1;
    puts("PASS handshake ordering: early channel1 state ignored, deadline/identity unchanged, welcome then fresh state, wrong channel refused");return 0;
}
