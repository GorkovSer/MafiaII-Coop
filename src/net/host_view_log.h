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
#endif
