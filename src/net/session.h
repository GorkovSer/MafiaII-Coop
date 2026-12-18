#ifndef COOP_SESSION_H
#define COOP_SESSION_H
#include "wire.h"
#include <enet/enet.h>
enum { COOP_HOST = 1, COOP_GUEST = 2 };
/* ENet control reason, not a new application packet/channel. Legacy hosts use
   REJECTED for both busy and incompatibility; never reinterpret that value. */
enum { COOP_DISCONNECT_REJECTED=1, COOP_DISCONNECT_TIMEOUT=2, COOP_DISCONNECT_BUSY=3,
       COOP_DISCONNECT_HOST_CLOSED=4 };
typedef struct {
    int role;
    const char *address;
    uint16_t port;
    uint32_t capabilities;
    uint32_t module_version;
    int share_host_view; /* host operator opt-in only: default off, no status replies */
    int request_host_view; /* guest operator opt-in only, never changes capabilities */
    int auto_reconnect; /* Local guest policy; never sent on the wire. */
    unsigned char build[32];
} CoopSessionConfig;
typedef void (*CoopSessionLog)(void *, const char *);
typedef struct {
    ENetHost *host;
    ENetPeer *peer;
    int role, ready, remote_active, have_sequence, guest_connected;
    uint64_t session;
    uint32_t player_id, tx_sequence, rx_sequence, deadline, next_send;
    uint32_t sent_states, received_states, rejected, stale, connections;
    uint32_t remote_received_at;
    uint32_t retry_at;
    int retry_pending, retry_blocked;
    CoopMessage local, remote;
    CoopWorldSync world;
    struct {uint64_t at;uint32_t load,status;} host_observed;
    struct {
        uint64_t nonce,opened,request_at,deadline,next_poll;
        uint32_t request,waiting,load_floor,terminal_floor,status;
        uint32_t paired,delivery_load,delivery_status; /* private reception receipts only */
    } view; /* worker-owned and cleared across every peer change */
    CoopSessionConfig config;
    char address[16];
    CoopSessionLog log;
    void *log_context;
} CoopSession;
int CoopSessionStart(CoopSession *session, const CoopSessionConfig *config, CoopSessionLog log, void *context);
void CoopSessionPublish(CoopSession *session, uint32_t epoch, const float *position);
void CoopSessionPublishPose(CoopSession *session, uint32_t epoch,
    const float *position, const float *heading);
void CoopSessionWorld(CoopSession *session, uint32_t loaded_epoch, const unsigned char *verified_key);
/* Current host observer's local sample; no authority or clocks cross from
   guest. Same-time withdrawal wins over a coalesced old host heartbeat. */
void CoopSessionHostView(CoopSession *session,uint64_t at,uint32_t load,uint32_t status);
void CoopSessionTick(CoopSession *session);
uint32_t CoopSessionRemoteAge(const CoopSession *session, uint32_t now);
void CoopSessionStop(CoopSession *session);
#endif
