/* Future Windows SPSC stress fixture; no game, UI, sockets or engine calls. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../src/coop/mission_inbox.h"
#include <assert.h>
#include <stdio.h>

enum { EVENTS=20000 };
typedef struct {
    CoopMissionInbox queue;
    CoopMissionScope scope;
    _Atomic(uint32_t) done, failed, stopped, primed;
    uint32_t received, last_revision, overflows;
} Fixture;
static size_t encode(Fixture *f,uint32_t revision,unsigned char *bytes) {
    CoopMissionPacket p={0}; p.type=COOP_MISSION_SNAPSHOT;
    p.payload.snapshot.scope=f->scope; p.payload.snapshot.revision=revision;
    p.payload.snapshot.count=1;
    p.payload.snapshot.objectives[0]=(CoopMissionObjective){1,COOP_OBJECTIVE_ACTIVE,revision,EVENTS+1};
    return CoopMissionEncode(&p,bytes,COOP_MISSION_WIRE_MAX);
}
static DWORD WINAPI produce(void *context) {
    Fixture *f=context; unsigned char bytes[COOP_MISSION_WIRE_MAX];
    for(uint32_t revision=1;revision<=EVENTS && !atomic_load(&f->stopped);++revision) {
        size_t size=encode(f,revision,bytes);
        if(!size){atomic_store(&f->failed,1); break;}
        for(;;) {
            CoopMissionInboxResult result=CoopMissionInboxPush(&f->queue,COOP_MISSION_HOST,17,bytes,size);
            if(result==COOP_INBOX_QUEUED) break;
            if(result!=COOP_INBOX_FULL){atomic_store(&f->failed,1); break;}
            if(atomic_load(&f->stopped)) break;
            Sleep(0);
        }
        if(atomic_load(&f->failed)) break;
        /* Ensure at least one actual cross-thread transfer before flooding;
           otherwise an all-dropped run could vacuously pass consistency. */
        if(revision==1) while(!atomic_load(&f->primed) && !atomic_load(&f->stopped)) Sleep(0);
    }
    atomic_store_explicit(&f->done,1,memory_order_release); return 0;
}
static DWORD WINAPI consume(void *context) {
    Fixture *f=context; CoopMissionEnvelope item;
    while(!atomic_load(&f->stopped)) {
        CoopMissionInboxResult result=CoopMissionInboxPop(&f->queue,17,&f->scope,&item);
        if(result==COOP_INBOX_PACKET) {
            const CoopMissionSnapshot *s=&item.packet.payload.snapshot;
            if(s->count!=1 || s->revision<=f->last_revision || s->revision>EVENTS ||
                s->objectives[0].id!=1 || s->objectives[0].progress!=s->revision ||
                s->objectives[0].goal!=EVENTS+1 || !CoopMissionSnapshotValid(s) ||
                item.authorization_ticket!=17 || item.sender_role!=COOP_MISSION_HOST) {
                atomic_store(&f->failed,1); return 1;
            }
            ++f->received; f->last_revision=(uint32_t)s->revision;
            if(s->revision==1) atomic_store(&f->primed,1);
        } else if(result==COOP_INBOX_OVERFLOW) ++f->overflows;
        else if(result==COOP_INBOX_EMPTY) {
            if(atomic_load_explicit(&f->done,memory_order_acquire)) {
                /* The producer may have finished between the empty read and
                   done load; recheck publication before ending the consumer. */
                if(atomic_load(&f->queue.head)==atomic_load(&f->queue.tail) &&
                    !atomic_load(&f->queue.overflow)) break;
            }
            Sleep(0);
        } else {atomic_store(&f->failed,1); return 1;}
    }
    return 0;
}
int main(void) {
    Fixture f={0}; f.scope.session_id=1; f.scope.connection_id=2;
    f.scope.world_generation=3; f.scope.host_epoch=4; f.scope.checkpoint_key[0]=5;
    CoopMissionInboxInit(&f.queue,COOP_MISSION_GUEST);
    atomic_init(&f.done,0); atomic_init(&f.failed,0); atomic_init(&f.stopped,0); atomic_init(&f.primed,0);
    atomic_store(&f.queue.head,UINT32_MAX-16); atomic_store(&f.queue.tail,UINT32_MAX-16);
    HANDLE threads[2];
    threads[0]=CreateThread(NULL,0,produce,&f,0,NULL);
    threads[1]=CreateThread(NULL,0,consume,&f,0,NULL);
    if(!threads[0] || !threads[1]) {
        atomic_store(&f.stopped,1);
        for(unsigned int i=0;i<2;++i) if(threads[i]) {
            WaitForSingleObject(threads[i],2000); CloseHandle(threads[i]);
        }
        return 2;
    }
    DWORD wait=WaitForMultipleObjects(2,threads,TRUE,15000);
    if(wait!=WAIT_OBJECT_0) {
        atomic_store(&f.stopped,1); WaitForMultipleObjects(2,threads,TRUE,2000);
        CloseHandle(threads[0]); CloseHandle(threads[1]); return 3;
    }
    CloseHandle(threads[0]); CloseHandle(threads[1]);
    assert(!atomic_load(&f.failed) && atomic_load(&f.done) && atomic_load(&f.primed) && f.received);
    /* Overflow deliberately permits drops. The final marker must still be
       delivered after both threads stopped. Transfer count under flood is
       diagnostic, not a throughput or gameplay success metric. */
    unsigned char bytes[COOP_MISSION_WIRE_MAX]; CoopMissionEnvelope final;
    size_t size=encode(&f,EVENTS+1,bytes);
    assert(CoopMissionInboxPush(&f.queue,COOP_MISSION_HOST,17,bytes,size)==COOP_INBOX_QUEUED);
    assert(CoopMissionInboxPop(&f.queue,17,&f.scope,&final)==COOP_INBOX_PACKET);
    assert(final.packet.payload.snapshot.revision==EVENTS+1);
    printf("PASS SPSC consistency/wrap: received=%u overflow_events=%u; synthetic only\n",f.received,f.overflows);
    return 0;
}
