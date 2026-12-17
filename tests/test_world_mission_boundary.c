/* In-process contract regression, not UDP or Mafia/game acceptance.
   ENet receive structs are stack fixtures; no ENet function/socket is called.
   Positive authorization below is SYNTHETIC, never a physical-world producer. */
#include "../src/net/world_sync.h"
#include "../src/coop/mission_enet.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    CoopMissionEnetGate gate;
} Fixture;

static int read_gate(void *context, CoopMissionEnetGate *out) {
    *out = ((Fixture *)context)->gate;
    return 1;
}

static void deliver(CoopWorldSync *from, CoopWorldSync *to) {
    assert(from->pending_type);
    assert(CoopWorldReceive(to, from->pending_type, &from->pending));
    CoopWorldSent(from);
}

static CoopMissionScope scope_for(const CoopWorldSync *guest) {
    CoopMissionScope scope = {0};
    scope.session_id = 1; scope.connection_id = 2;
    scope.world_generation = guest->offer.generation;
    scope.host_epoch = guest->remote_epoch;
    memcpy(scope.checkpoint_key, guest->local_key, 32);
    assert(CoopMissionScopeValid(&scope));
    return scope;
}

static size_t snapshot_bytes(const CoopMissionScope *scope, unsigned char *bytes) {
    CoopMissionPacket packet = {0};
    packet.type = COOP_MISSION_SNAPSHOT;
    packet.payload.snapshot.scope = *scope;
    packet.payload.snapshot.revision = 1;
    packet.payload.snapshot.count = 1;
    packet.payload.snapshot.objectives[0] =
        (CoopMissionObjective){5, COOP_OBJECTIVE_DONE, 1, 1};
    size_t length = CoopMissionEncode(&packet, bytes, COOP_MISSION_WIRE_MAX);
    assert(length);
    return length;
}

static void unchanged_inbox(CoopMissionEnet *adapter, ENetEvent *event,
                            CoopMissionInbox *inbox, CoopMissionInboxResult expected) {
    CoopMissionInbox before;
    memcpy(&before, inbox, sizeof(before));
    uint64_t received = adapter->received;
    assert(CoopMissionEnetReceive(adapter, event) == expected);
    assert(adapter->received == received);
    assert(!memcmp(&before, inbox, sizeof(before)));
}

int main(void) {
    CoopWorldSync host, guest;
    unsigned char key[32] = {1};
    CoopWorldInit(&host, 1); CoopWorldInit(&guest, 2);
    CoopWorldSetLocal(&host, 10, key); CoopWorldSetLocal(&guest, 90, key);
    deliver(&host, &guest); deliver(&guest, &host); deliver(&host, &guest);
    assert(host.ready && guest.ready);
    CoopMissionScope old_scope = scope_for(&guest);

    /* Allowed world contract: same-key rewind completes a new agreement while
       the guest still reports its previous local load epoch. This transport
       handshake alone must not authorize a mission packet. */
    CoopWorldSetLocal(&host, 11, key);
    assert(!host.ready);
    deliver(&host, &guest); deliver(&guest, &host); deliver(&host, &guest);
    assert(host.ready && guest.ready && guest.local_epoch == 90);
    assert(CoopWorldAccepts(&guest, guest.offer.generation, 11));
    CoopMissionScope current = scope_for(&guest);
    assert(current.world_generation != old_scope.world_generation);
    assert(current.host_epoch == 11);

    CoopMissionInbox inbox;
    CoopMissionInboxInit(&inbox, COOP_MISSION_GUEST);
    ENetPeer peer = {0};
    peer.state = ENET_PEER_STATE_CONNECTED;
    peer.channelCount = COOP_MISSION_CHANNEL + 1;
    Fixture fixture = {0};
    fixture.gate.peer = &peer; fixture.gate.incoming = &inbox;
    fixture.gate.local_role = COOP_MISSION_GUEST;
    fixture.gate.negotiated_format = COOP_MISSION_FORMAT;
    fixture.gate.authorization_ticket = 17;
    fixture.gate.scope = current;
    CoopMissionEnet adapter;
    CoopMissionEnetInit(&adapter, read_gate, &fixture);
    unsigned char bytes[COOP_MISSION_WIRE_MAX];
    ENetPacket packet = {0};
    packet.data = bytes; packet.flags = ENET_PACKET_FLAG_RELIABLE;
    ENetEvent event = {0};
    event.type = ENET_EVENT_TYPE_RECEIVE; event.peer = &peer;
    event.channelID = COOP_MISSION_CHANNEL; event.packet = &packet;

    /* Both old and current packets are rejected with no queue mutation even
       though all fields except physical evidence are acceptable. */
    packet.dataLength = snapshot_bytes(&old_scope, bytes);
    unchanged_inbox(&adapter, &event, &inbox, COOP_INBOX_INVALID);
    packet.dataLength = snapshot_bytes(&current, bytes);
    unchanged_inbox(&adapter, &event, &inbox, COOP_INBOX_INVALID);

    /* A fresh local epoch also does not manufacture physical approval. */
    CoopWorldSetLocal(&guest, 91, key);
    deliver(&guest, &host); deliver(&host, &guest);
    assert(host.ready && guest.ready && guest.local_epoch == 91);
    unchanged_inbox(&adapter, &event, &inbox, COOP_INBOX_INVALID);

    /* SYNTHETIC positive control: proves rejection above was the physical
       gate, not a malformed packet/peer/role/channel or invalid wire format. */
    fixture.gate.physical_world_verified = 1;
    packet.dataLength = snapshot_bytes(&old_scope, bytes);
    unchanged_inbox(&adapter, &event, &inbox, COOP_INBOX_STALE);
    packet.dataLength = snapshot_bytes(&current, bytes);
    assert(CoopMissionEnetReceive(&adapter, &event) == COOP_INBOX_QUEUED);
    CoopMissionEnvelope envelope;
    assert(CoopMissionInboxPop(&inbox, 17, &current, &envelope) == COOP_INBOX_PACKET);
    assert(envelope.packet.payload.snapshot.objectives[0].status == COOP_OBJECTIVE_DONE);
    fixture.gate.physical_world_verified = 0;
    unchanged_inbox(&adapter, &event, &inbox, COOP_INBOX_INVALID);
    puts("PASS world READY != physical mission approval; synthetic inbox only");
    return 0;
}
