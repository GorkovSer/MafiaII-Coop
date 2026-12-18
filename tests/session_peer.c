/* Two-process ENet integration fixture. Positions are test vectors, not
   game observations. This executable is not the user-facing mod. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../src/net/session.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void log_line(void *context, const char *event) {
    (void)context; printf("event=%s\n",event); fflush(stdout);
}
int main(int argc,char **argv) {
    if(argc<5 || argc>6) return 2;
    CoopSessionConfig config={0};
    config.role=!strcmp(argv[1],"host")?COOP_HOST:!strcmp(argv[1],"guest")?COOP_GUEST:0;
    config.address=argv[2];
    char *end=NULL; unsigned long port=strtoul(argv[3],&end,10);
    if(!*argv[3] || *end || port<1 || port>65535) return 2;
    config.port=(uint16_t)port; config.capabilities=COOP_CAP_TELEMETRY;
    config.module_version=COOP_MODULE_VERSION;
    memcpy(config.build,CoopGameBuild,32);
    int mode=argc==6 ? atoi(argv[5]):0;
    if(mode==1) config.build[0]^=1;
    if(mode==2) config.capabilities^=2;
    if(mode==3) ++config.module_version;
    CoopSession session;
    int started=CoopSessionStart(&session,&config,log_line,NULL);
    if(started) {printf("start_error=%d\n",started);return 3;}
    float xyz[3]={config.role==COOP_HOST?10.25f:-4.0f,20.5f,3.0f};
    float heading=1.25f;
    CoopSessionPublishPose(&session,1,xyz,&heading);
    ULONGLONG start=GetTickCount64(), duration=(ULONGLONG)strtoul(argv[4],NULL,10);
    if(duration>30000) {CoopSessionStop(&session);return 2;}
    int cleared=0, remote_fixture_seen=0, expired_while_ready=0;
    int world_seen=0, world_withdrawn=0, world_recovered=0, scene_published=0;
    while(GetTickCount64()-start<duration) {
        ULONGLONG elapsed = GetTickCount64()-start;
        if (mode == 5) {
            /* Synthetic identities exist only in this fixture executable. */
            unsigned char key[32] = {1};
            uint32_t epoch = config.role == COOP_HOST ? 10 : 90;
            if (elapsed > duration/3 && elapsed < 2*duration/3 && config.role == COOP_GUEST) {
                key[0] = 2; epoch = 91;
            } else if (elapsed >= 2*duration/3 && config.role == COOP_GUEST) epoch = 92;
            CoopSessionWorld(&session, epoch, key);
            CoopSessionPublishPose(&session, epoch, xyz,&heading);
            if(!scene_published) {
                scene_published=1;
                puts("fixture_scene_published=1"); fflush(stdout);
            }
        } else if(mode==4 && elapsed>1000) {
            /* Service ENet/control traffic but deliberately send no more app state. */
            session.next_send=enet_time_get()+60000;
        } else if(!cleared && elapsed>duration/2) {CoopSessionPublish(&session,1,NULL);cleared=1;}
        CoopSessionTick(&session);
        if (mode == 5) {
            if (CoopWorldAccepts(&session.world, session.remote.world.generation, session.remote.epoch)) {
                world_seen = 1;
                if (world_withdrawn) world_recovered = 1;
            } else if (world_seen) world_withdrawn = 1;
        }
        if(session.remote_active && session.remote.position[0]==(config.role==COOP_HOST?-4.0f:10.25f)) remote_fixture_seen=1;
        if(remote_fixture_seen && session.ready && !session.remote_active && session.have_sequence &&
            CoopSessionRemoteAge(&session,enet_time_get())>=COOP_STATE_MAX_AGE_MS &&
            !session.remote.active && !session.remote.position[0] && !session.remote.position[1] && !session.remote.position[2])
            expired_while_ready=1;
        Sleep(5);
    }
    printf("transport_fixture=1 connections=%lu sent=%lu received=%lu rejected=%lu remote_fixture_seen=%d remote_active=%d\n",
        (unsigned long)session.connections,(unsigned long)session.sent_states,(unsigned long)session.received_states,
        (unsigned long)session.rejected,remote_fixture_seen,session.remote_active);
    CoopSessionStop(&session);
    printf("remote_expired_while_ready=%d\n",expired_while_ready);
    printf("world_fixture=1 world_seen=%d world_withdrawn=%d world_recovered=%d\n",
        world_seen,world_withdrawn,world_recovered);
    return 0;
}
