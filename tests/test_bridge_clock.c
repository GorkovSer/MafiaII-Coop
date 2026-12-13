/* Deterministic lock-wait publication seam in the production bridge. No game,
   sockets or actual worker. All ordinary bridge/session code still links. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
static ULONGLONG clock_ms=1000;
static int publication_on_lock;
static void publication(void);
static ULONGLONG test_clock(void) {return clock_ms;}
static void test_lock(PSRWLOCK lock) {
    AcquireSRWLockShared(lock);
    /* Models a worker finishing publication while the reader waited for its
       lock, before any coherent reader copy. No unsynchronized test writes. */
    publication();
}
#define GetTickCount64 test_clock
#define AcquireSRWLockShared test_lock
#include "../src/net/game_bridge.c"
#undef GetTickCount64
#undef AcquireSRWLockShared
static void publication(void) {
    if (!publication_on_lock) return;
    ++clock_ms;
    latest.published=loaded_world.published=clock_ms;
    remote.mailbox_published_ms=remote.state_received_ms=remote.world_observed_ms=clock_ms;
}
static void reset(void) {
    clock_ms=1000;publication_on_lock=0;visual_mode=1;
    memset(&remote,0,sizeof(remote));memset(&latest,0,sizeof(latest));memset(&loaded_world,0,sizeof(loaded_world));
    remote.ready=remote.active=remote.have_state=remote.world_authorized=remote.world_generation=1;
    remote.visual_only=1;remote.player_id=2;remote.epoch=7;remote.session_id=44;remote.connection_generation=9;
    remote.mailbox_published_ms=remote.state_received_ms=remote.world_observed_ms=clock_ms;
    latest.active=1;latest.epoch=loaded_world.epoch=7;
    latest.published=loaded_world.published=clock_ms;
}
#define CHECK(x) do {if(!(x)){fprintf(stderr,"bridge clock FAIL line%d\n",__LINE__);return 1;}}while(0)
static int refused(void) {
    CoopRemoteSnapshot out,zero={0};memset(&out,0xaa,sizeof(out));
    return !CoopNetworkReadRemoteVisual(&out) && !memcmp(&out,&zero,sizeof(out));
}
int main(void) {
    worker=(HANDLE)(uintptr_t)1;
    stop_event=CreateEventW(NULL,TRUE,FALSE,NULL);CHECK(stop_event);
    reset();CoopRemoteSnapshot out;
    CHECK(CoopNetworkReadRemoteVisual(&out) && out.session_id==44);
    reset();publication_on_lock=1;
    CHECK(CoopNetworkReadRemoteVisual(&out) && out.active && out.world_authorized);
    CHECK(clock_ms==1001 && out.mailbox_published_ms==1001);
    reset();visual_mode=0;remote.visual_only=0;publication_on_lock=1;
    CHECK(CoopNetworkReadRemoteWorld(&out) && out.active && out.world_authorized);
    CHECK(clock_ms==1001 && out.mailbox_published_ms==1001);
    reset();latest.published=1001;CHECK(refused());
    reset();loaded_world.published=1001;CHECK(refused());
    reset();remote.mailbox_published_ms=1001;CHECK(refused());
    reset();clock_ms+=COOP_STATE_MAX_AGE_MS;CHECK(refused());
    reset();clock_ms+=COOP_STATE_MAX_AGE_MS-1;CHECK(CoopNetworkReadRemoteVisual(&out));
    /* Reader fails for one frame, then recovers before the next worker poll.
       Reusing the previous authorization would briefly resurrect the model. */
    float position[3]={1,2,3};
    reset();CoopNetworkPublish(7,position);CHECK(CoopNetworkReadRemoteVisual(&out));
    CHECK(!latest.discontinuity);
    CoopNetworkPublish(7,NULL);CHECK(refused());
    CoopNetworkPublish(7,NULL);CHECK(latest.discontinuity==1 && !loaded_world.revision);
    CoopNetworkPublish(7,position);CHECK(refused());
    remote.world_authorized=1;CHECK(CoopNetworkReadRemoteVisual(&out));
    reset();CoopNetworkPublish(8,position);CoopNetworkPublish(7,position);CHECK(refused());
    reset();latest.active=0;CHECK(refused());
    reset();latest.epoch=8;CHECK(refused());
    reset();remote.world_authorized=0;CHECK(refused());
    reset();remote.state_received_ms=1001;CHECK(refused());
    reset();remote.world_observed_ms=1001;CHECK(refused());
    reset();SetEvent(stop_event);CHECK(refused());ResetEvent(stop_event);
    reset();worker=NULL;CHECK(refused());
    CHECK(!CoopNetworkReadRemoteVisual(NULL));
    CloseHandle(stop_event);stop_event=NULL;
    puts("bridge clock: coherent publication after lock wait, future/TTL/withdrawal/scope/stop guards PASS; synthetic only");
    return 0;
}
