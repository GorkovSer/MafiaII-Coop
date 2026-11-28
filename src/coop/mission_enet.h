#ifndef COOP_MISSION_ENET_H
#define COOP_MISSION_ENET_H
#include <enet/enet.h>
#include "mission_inbox.h"

#define COOP_MISSION_CHANNEL 2u
#define COOP_MISSION_FORMAT COOP_MISSION_WIRE_VERSION
typedef struct {
    ENetPeer *peer;
    CoopMissionInbox *incoming;
    uint32_t local_role, negotiated_format, physical_world_verified, visual_only;
    uint32_t authorization_ticket;
    CoopMissionScope scope;
} CoopMissionEnetGate;
/* Network-owner reader, called fresh for every send/receive. Returns exactly1
   after verifying the loaded PHYSICAL checkpoint, approved peer role, format
   negotiation and local ticket; 0 otherwise. Default/no reader fails closed.
   Peer/inbox references remain live for the complete operation. No reentry,
   engine calls or game-thread state mutation. Static fixture gates are not
   actual game-world evidence and MUST NOT become a production producer. */
typedef int (*CoopMissionReadGate)(void *context,CoopMissionEnetGate *out);
typedef struct {
    CoopMissionReadGate read;
    void *context;
    uint32_t active;
    uint64_t sent, received, rejected, stale, full;
} CoopMissionEnet;
void CoopMissionEnetInit(CoopMissionEnet *adapter,CoopMissionReadGate read,void *context);
/* Matches the network reliable-send callback. Copies bytes into ENet packet;
   enet_peer_send return0 maps to1. NO_ALLOCATE is never used. Single owner. */
int CoopMissionEnetSend(void *adapter,uint32_t ticket,const unsigned char *bytes,size_t length);
/* Borrows event/packet; caller destroys the received ENetPacket exactly once
   after return. Only copies into incoming SPSC queue, never applies objectives.
   Requires channel2 reliable delivery and approved peer. Existing two-channel
   protocol3 sessions do not satisfy this gate and are not modified here. */
CoopMissionInboxResult CoopMissionEnetReceive(CoopMissionEnet *adapter,const ENetEvent *event);
#endif
