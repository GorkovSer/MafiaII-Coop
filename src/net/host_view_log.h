#ifndef COOP_HOST_VIEW_LOG_H
#define COOP_HOST_VIEW_LOG_H
#include "wire.h"
#include <stdio.h>
/* Own process's monotonic clock only. Same formatter in the runtime writer
   and portable socket fixture; no session names, IPs, paths or game memory. */
static inline int CoopHostViewFormatScope(char *out,size_t size,uint64_t session,
                                         uint32_t connection,uint64_t now) {
    if(!out || !size || !session || !connection)return 0;
    int n=snprintf(out,size,"joe_host_scope session_id=%016llx connection_generation=%lu ms=%llu\r\n",
        (unsigned long long)session,(unsigned long)connection,(unsigned long long)now);
    return n>0 && (size_t)n<size ? n : 0;
}
static inline int CoopHostViewFormatRow(char *out,size_t size,uint64_t session,uint32_t connection,
                                 uint64_t now,uint64_t deadline,uint32_t load,uint32_t status) {
    if(!out || !size || !session || !connection)return 0;
    uint32_t ttl=deadline>now && deadline-now<=COOP_VIEW_TTL ? (uint32_t)(deadline-now) : 0;
    if(!ttl || !load || status>COOP_VIEW_FAILED)status=COOP_VIEW_HIDDEN;
    const char *label=status==COOP_VIEW_ACTIVE ? "active" : status==COOP_VIEW_DONE ? "done" :
        status==COOP_VIEW_FAILED ? "failed" : "withdrawn";
    int n=snprintf(out,size,
        "joe_host_observation status=%s load_starts=%lu session_id=%016llx connection_generation=%lu spectator_only=1 shared_attempt_verified=0 guest_applied=0 ms=%llu valid_for_ms=%lu\r\n",
        label,(unsigned long)load,(unsigned long long)session,(unsigned long)connection,
        (unsigned long long)now,(unsigned long)(status ? ttl : 0));
    return n>0 && (size_t)n<size ? n : 0;
}
/* These correlation values are for the two owners' private diagnostic logs.
   The paired report never returns them. Neither a token nor a receipt grants
   a common game attempt. "host" is queued; "guest" is an admitted receipt. */
static inline int CoopHostViewFormatPair(char *out,size_t size,const char *role,uint64_t session,
    uint64_t nonce,uint32_t connection,const unsigned char build[32],uint64_t now) {
    if(!out || !size || !role || !session || !nonce || !connection || !build)return 0;
    char token[65];unsigned char any=0;const char hex[]="0123456789abcdef";
    for(unsigned i=0;i<32;++i) {token[2*i]=hex[build[i]>>4];token[2*i+1]=hex[build[i]&15];any|=build[i];}
    if(!any)return 0;
    token[64]=0;
    int n=snprintf(out,size,"joe_pair_link role=%s session=%016llx nonce=%016llx generation=%lu build=%s ms=%llu\r\n",
        role,(unsigned long long)session,(unsigned long long)nonce,(unsigned long)connection,
        token,(unsigned long long)now);
    return n>0 && (size_t)n<size ? n : 0;
}
static inline int CoopHostViewFormatDelivery(char *out,size_t size,const char *role,uint32_t request,
    uint32_t load,uint32_t status,uint64_t now) {
    if(!out || !size || !role || !request || !load ||
       (status!=COOP_VIEW_DONE && status!=COOP_VIEW_FAILED))return 0;
    int n=snprintf(out,size,"joe_pair_terminal role=%s request=%lu host_load=%lu status=%s ms=%llu\r\n",
        role,(unsigned long)request,(unsigned long)load,status==COOP_VIEW_DONE ? "done" : "failed",
        (unsigned long long)now);
    return n>0 && (size_t)n<size ? n : 0;
}
#endif
