/* Real local UDP; synthetic poses. Never evict the incumbent to admit a retry. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../src/net/session.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned busy,retries,refused;
static void log_event(void *context,const char *name) {
    (void)context;
    busy+=!strcmp(name,"retry_busy");retries+=!strcmp(name,"retry_connecting");
    refused+=!strcmp(name,"retry_refused");
}
static CoopSessionConfig config(int role,uint16_t port,int automatic) {
    CoopSessionConfig c={0};c.role=role;c.address="127.0.0.1";c.port=port;
    c.auto_reconnect=automatic;c.capabilities=COOP_CAP_TELEMETRY;
    c.module_version=COOP_MODULE_VERSION;memcpy(c.build,CoopGameBuild,32);return c;
}
static void step(CoopSession *s) {
    if(!s->host)return;
    float p[3]={1,2,3};CoopSessionPublish(s,1,p);CoopSessionTick(s);
}
#define CHECK(x,label) do{if(!(x)){fprintf(stderr,"FAIL busy: %s\n",label);goto done;}}while(0)
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    char *end;unsigned long port=strtoul(argv[1],&end,10);
    if(!*argv[1] || *end || port<1024 || port>65535)return 2;
    CoopSession host={0},incumbent={0},waiting={0};int result=1;
    CoopSessionConfig hc=config(COOP_HOST,(uint16_t)port,0);
    CoopSessionConfig ic=config(COOP_GUEST,(uint16_t)port,0);
    CoopSessionConfig wc=config(COOP_GUEST,(uint16_t)port,1);
    CHECK(!CoopSessionStart(&host,&hc,NULL,NULL),"host starts");
    CHECK(!CoopSessionStart(&incumbent,&ic,NULL,NULL),"incumbent starts");
    ULONGLONG until=GetTickCount64()+3000;
    while(GetTickCount64()<until && (!host.ready || !incumbent.ready)) {
        step(&host);step(&incumbent);Sleep(5);
    }
    CHECK(host.ready && incumbent.ready,"first handshake");
    ENetPeer *owner=host.peer;
    CHECK(!CoopSessionStart(&waiting,&wc,log_event,NULL),"waiting guest starts");
    until=GetTickCount64()+3000;
    while(GetTickCount64()<until && !busy && !waiting.retry_blocked) {
        step(&host);step(&incumbent);step(&waiting);Sleep(5);
    }
    CHECK(busy==1 && !refused && !waiting.retry_blocked && waiting.retry_pending,"busy is temporary");
    CHECK(host.peer==owner && host.ready && incumbent.ready && host.connections==1,"incumbent not evicted");
    CHECK(!waiting.ready && !waiting.remote_active && !waiting.have_sequence &&
        !waiting.session && !waiting.player_id && !waiting.world.ready,"no stale/new state before admission");
    unsigned before=retries;
    until=GetTickCount64()+800;
    while(GetTickCount64()<until){step(&host);step(&incumbent);step(&waiting);Sleep(5);}
    CHECK(retries==before,"retry backoff prevents connection storm");
    CoopSessionStop(&incumbent);
    until=GetTickCount64()+6500;
    while(GetTickCount64()<until && !waiting.remote_active){step(&host);step(&waiting);Sleep(5);}
    CHECK(waiting.ready && waiting.remote_active && host.connections==2 && waiting.connections==1,
        "waiting guest admitted after old peer retirement");
    CHECK(retries>=1 && !refused && !waiting.retry_blocked,"new transport attempt succeeds");
    puts("PASS busy recovery: incumbent preserved, state withdrawn, backoff, fresh admission after retirement");
    result=0;
done:
    CoopSessionStop(&waiting);CoopSessionStop(&incumbent);CoopSessionStop(&host);return result;
}
