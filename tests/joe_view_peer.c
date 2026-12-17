/* Synthetic, loopback-only process for tests/test_joe_view_pair.py. Ordinary
   session API calls, no direct packet injection, game, profile, or GUI. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "session.h"
#include "host_view_log.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { CoopSession *s; unsigned positives, rows, scopes; } Capture;
static void on_event(void *context, const char *event) {
    Capture *c = (Capture *)context;
    char line[256]; int n=0; const uint64_t now=GetTickCount64();
    if (!strcmp(event, "host_view_scope")) {
        ++c->scopes;
        n=CoopHostViewFormatScope(line,sizeof(line),c->s->session,c->s->connections,now);
        printf("scope=%" PRIu64 "\n", c->s->view.nonce);
    } else if (!strcmp(event, "host_view_row")) {
        ++c->rows;
        if (c->s->view.status) ++c->positives;
        n=CoopHostViewFormatRow(line,sizeof(line),c->s->session,c->s->connections,now,
            c->s->view.deadline,c->s->view.load_floor,c->s->view.status);
    } else {
        printf("event=%s\n", event);
    }
    if (n>=2) printf("%.*s\n",n-2,line); /* native CRLF body; stdout supplies its newline */
}

typedef struct { const char *name; uint32_t load, status; } Phase;
static const Phase phases[] = {
    {"quiet",0,0}, {"old",41,2}, {"active",41,1}, {"done",41,2}, {"withdraw",0,0},
    {"replay",42,1}, {"failed",42,3}, {"after",43,1}, {"fresh",43,2}, {"stop",0,0}
};
/* Coordinator atomically publishes one fixed token followed by LF. No path
   or command supplied by a remote peer is interpreted. */
static int read_phase(const char *filename) {
    char line[20]; int result=-1;
    FILE *file=fopen(filename,"rb");
    if (!file) return -1; /* A reader can briefly contend with local rename. */
    if (fgets(line,sizeof(line),file) && strchr(line,'\n') && fgetc(file)==EOF) {
        line[strcspn(line,"\r\n")]='\0';
        for (size_t i=0;i<sizeof(phases)/sizeof(phases[0]);++i)
            if (!strcmp(line,phases[i].name)) { result=(int)i; break; }
    }
    fclose(file); return result;
}

int main(int argc,char **argv) {
    if (argc!=4) return 2;
    CoopSessionConfig config={0};
    if (!strcmp(argv[1],"host-on") || !strcmp(argv[1],"host-off")) {
        config.role=COOP_HOST;config.share_host_view=!strcmp(argv[1],"host-on");
    }
    else if (!strcmp(argv[1],"guest-on") || !strcmp(argv[1],"guest-off")) {
        config.role=COOP_GUEST;config.request_host_view=!strcmp(argv[1],"guest-on");
    } else return 2;
    char *end=NULL; unsigned long port=strtoul(argv[2],&end,10);
    if (!*argv[2] || *end || port<1 || port>65535) return 2;
    config.address="127.0.0.1"; config.port=(uint16_t)port;
    config.capabilities=COOP_CAP_TELEMETRY|COOP_CAP_VISUAL_SCENE|COOP_CAP_HOST_VIEW;
    config.module_version=COOP_MODULE_VERSION;memcpy(config.build,CoopGameBuild,sizeof(config.build));
    CoopSession s; Capture cap={&s,0,0,0}; setvbuf(stdout,NULL,_IONBF,0);
    if (CoopSessionStart(&s,&config,on_event,&cap)) return 3;
    const float pos[3]={(float)config.role,2.0f,3.0f}; CoopSessionPublishPose(&s,1,pos,NULL);
    const uint64_t start=GetTickCount64(); uint64_t next_input=0, next_sample=0;
    uint32_t last_poll=0, lively=0; int current=-1, world_seen=0, normal=0;
    while (GetTickCount64()-start<90000) {
        uint64_t now=GetTickCount64();
        if (now>=next_input) {
            int phase=read_phase(argv[3]);next_input=now+15;
            if (phase>=0 && phase!=current) {
                current=phase; next_sample=now;
                if (!strcmp(phases[current].name,"stop")) { normal=1; break; }
                if (config.role==COOP_HOST && strcmp(phases[current].name,"quiet")) {
                    CoopSessionHostView(&s,now,phases[current].load,phases[current].status);next_sample=now+80;
                }
                printf("phase=%s\n",phases[current].name);
            }
        }
        if (config.role==COOP_HOST && current>=0 && strcmp(phases[current].name,"quiet") && now>=next_sample) {
            CoopSessionHostView(&s,now,phases[current].load,phases[current].status);next_sample=now+80;
        }
        CoopSessionTick(&s);
        if (s.world.ready || s.world.offer.generation || s.world.pending_type) world_seen=1;
        if (config.role==COOP_GUEST && s.view.request && !s.view.waiting &&
            s.view.request!=last_poll) {
            last_poll=s.view.request;
            printf("answered=%u status=%u load_floor=%u\n",s.view.request,s.view.status,s.view.load_floor);
        }
        uint32_t next=lively==0 ? 20 : 45;
        if (config.role==COOP_GUEST && lively<2 && s.ready && s.sent_states>=next && s.received_states>=next) {
            printf("pose_link_lively=%u\n",++lively);
        }
        Sleep(3);
    }
    const uint32_t connections=s.connections, requests=s.view.request;
    const uint64_t nonce=s.view.nonce;
    CoopSessionStop(&s);
    printf("summary connections=%u scopes=%u rows=%u positive=%u requests=%u nonce_present=%u world_seen=%u stopped=%u\n",
        connections,cap.scopes,cap.rows,cap.positives,requests,nonce!=0,world_seen,normal);
    return normal && !world_seen ? 0:4;
}
