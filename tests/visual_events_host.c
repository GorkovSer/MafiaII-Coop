/* Production visual event policy with no game/network calls. Profile guard is
   always false; the stub receiver never supplies an actor-creation candidate. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../src/game/visual_test.h"
#include "../src/net/game_bridge.h"
#include <stdio.h>
#include <string.h>
static uint32_t published,reads,stops,stopped_live;
static ULONGLONG now=1000;
ULONGLONG CoopVisualEventTime(void) {return now;}
int CoopProfileWasRedirected(void) {return 0;}
void CoopNetworkPublishVisualScene(uint32_t epoch) {published=epoch;}
void CoopNetworkStop(void) {++stops;if(published) ++stopped_live;}
int CoopNetworkReadRemoteVisual(CoopRemoteSnapshot *out) {++reads;memset(out,0,sizeof(*out));return 0;}
#define CHECK(x) do {if(!(x)){fprintf(stderr,"FAIL visual events line %d\n",__LINE__);return 1;}}while(0)
int wmain(int argc,wchar_t **argv) {
    if(argc!=2 && (argc!=3 || wcscmp(argv[2],L"exit"))) return 2;
    CHECK(!CoopVisualTestStart(argv[1]));
    CoopVisualTestEvent(13);CoopVisualTestEvent(33); /* No world open: epoch is zero. */
    CHECK(!published);
    CoopVisualTestEvent(14);CoopVisualTestEvent(11);CoopVisualTestEvent(12);
    CHECK(!stops); /* Menu teardown before the approved scene. */
    CoopVisualTestEvent(10); CoopVisualTestEvent(13); CoopVisualTestEvent(32);
    CHECK(!published); /* Initial pre-load teardown must not consume approval. */
    CoopVisualTestEvent(33); CHECK(published==1);
    CoopVisualTestEvent(3); CHECK(!reads);
    CoopVisualTestEvent(34); CHECK(!published);
    CoopVisualTestEvent(4); CoopVisualTestEvent(3); CHECK(!published);
    CoopVisualTestEvent(35); CHECK(published==1);
    CoopVisualTestEvent(4); CoopVisualTestEvent(3); CHECK(published==1);
    now=3999; CoopVisualTestEvent(3); CHECK(!reads);
    now=4000; CoopVisualTestEvent(3); CHECK(reads==1);
    CoopVisualTestEvent(34); now=5000; CoopVisualTestEvent(35); CHECK(published==1);
    now=5203; CoopVisualTestEvent(3); CHECK(reads==1);
    CoopVisualTestEvent(35); /* Duplicate unpause must not extend the wait. */
    now=5350; CoopVisualTestEvent(3); CHECK(reads==2);
    CoopVisualTestEvent(34); now=6000; CoopVisualTestEvent(35);
    now=6266; CoopVisualTestEvent(3); CHECK(reads==2);
    CHECK(!stops); /* Pause/resume, even on the quit path, is not exit. */
    if(argc==2) {
        CoopVisualTestEvent(32); CHECK(!published && !stops);
        CoopVisualTestEvent(33); CoopVisualTestEvent(35); CoopVisualTestEvent(3); CHECK(!published);
        CoopVisualTestEvent(10); CoopVisualTestEvent(13); CoopVisualTestEvent(33); CHECK(!published);
        CHECK(!stops);
    }
    /* Observed normal shutdown order can omit event 39 completely. */
    CoopVisualTestEvent(14);
    CHECK(stops==1 && !published && !stopped_live);
    CoopVisualTestEvent(11);CoopVisualTestEvent(12);CoopVisualTestEvent(21);
    CHECK(stops==1 && !published && !stopped_live);
    puts("PASS visual event policy: initial load, pause/resume ordering, one-load approval and teardown without shutdown callback");
    return 0;
}
