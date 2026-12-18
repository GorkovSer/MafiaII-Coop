#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include "session.h"
#include <stdio.h>
#include <string.h>

enum { ACTIVE_SEND_MS=50, IDLE_SEND_MS=500, HOST_CLOSE_GRACE_MS=500, HOST_CLOSE_POLL_MS=10 };

static void record(CoopSession *s, const char *event) { if (s->log) s->log(s->log_context, event); }
static int ipv4(const char *text, enet_uint32 *result) {
    unsigned char bytes[4];
    const char *at = text;
    if (!at) return 0;
    for (unsigned int i = 0; i < 4; ++i) {
        unsigned int n = 0, digits = 0;
        const char *begin=at;
        while (*at >= '0' && *at <= '9') { n = n*10 + (unsigned int)(*at++-'0'); if (++digits > 3 || n > 255) return 0; }
        if (digits>1 && *begin=='0') return 0;
        if (!digits || (i < 3 ? *at++ != '.' : *at != 0)) return 0;
        bytes[i] = (unsigned char)n;
    }
    memcpy(result, bytes, 4);
    return *result != 0xffffffffu;
}
static int send_message(CoopSession *s, CoopMessage *message, unsigned char channel, int reliable) {
    unsigned char bytes[COOP_WIRE_MAX];
    message->session = s->session; message->sequence = ++s->tx_sequence;
    size_t length = CoopWireEncode(message, bytes);
    if (!length || !s->peer) return 0;
    ENetPacket *packet = enet_packet_create(bytes, length, reliable ? ENET_PACKET_FLAG_RELIABLE : 0);
    if (!packet) return 0;
    if (enet_peer_send(s->peer, channel, packet) < 0) { enet_packet_destroy(packet); return 0; }
    return 1;
}
static void pair_receipt(CoopSession *s) {
    if(!s->view.paired) {s->view.paired=1;record(s,"host_view_pair");}
}
static void delivery_receipt(CoopSession *s,const CoopMessage *m) {
    if(m->view_status!=COOP_VIEW_DONE && m->view_status!=COOP_VIEW_FAILED)return;
    s->view.delivery_load=m->view_load;s->view.delivery_status=m->view_status;
    record(s,"host_view_delivery");
}
static void hide_view(CoopSession *s) {
    if(s->view.status) {s->view.status=0;s->view.deadline=0;record(s,"host_view_row");}
}
static int view_capable(const CoopSession *s) {
    uint32_t mask=COOP_CAP_TELEMETRY|COOP_CAP_VISUAL_SCENE|COOP_CAP_HOST_VIEW;
    return (s->config.capabilities&mask)==mask;
}
void CoopSessionHostView(CoopSession *s,uint64_t at,uint32_t load,uint32_t status) {
    if(!s || s->role!=COOP_HOST || !s->config.share_host_view || !at || at<s->host_observed.at)return;
    if(!load || status>COOP_VIEW_FAILED)status=0;
    if(at==s->host_observed.at && status)return;
    s->host_observed.at=at;s->host_observed.load=status ? load : 0;s->host_observed.status=status;
}
/* No effect on the base transport deadline, world handshake, pose or journal.
   Only answer a current guest poll on this exact peer/session. The guest
   bounds end-to-end age using its OWN poll clock and the relative age at
   the host. A queued/stale reply cannot become fresh at arrival. */
static void receive_view(CoopSession *s,const CoopMessage *m,unsigned channel,uint64_t now) {
    if(!s->ready || channel!=0 || !view_capable(s) || m->session!=s->session)return;
    if(m->type==COOP_VIEW_REQUEST && s->role==COOP_HOST && s->config.share_host_view) {
        if(!s->view.nonce) {s->view.nonce=m->view_nonce;s->view.opened=now;}
        if(s->view.nonce!=m->view_nonce || m->view_request<=s->view.request)return;
        /* At most the newest outstanding poll and no more than 4 replies/s.
           Dropped requests do not mark any state or keep the session alive. */
        if(s->view.request && now>=s->view.request_at && now-s->view.request_at<250)return;
        s->view.request=m->view_request;s->view.request_at=now;
        CoopMessage reply={0};reply.type=COOP_VIEW_SAMPLE;reply.view_nonce=m->view_nonce;
        reply.view_request=m->view_request;
        if(s->host_observed.status && s->host_observed.at>s->view.opened &&
           now>=s->host_observed.at && now-s->host_observed.at<COOP_VIEW_TTL) {
            reply.view_load=s->host_observed.load;reply.view_status=s->host_observed.status;
            reply.view_age=(uint32_t)(now-s->host_observed.at);
        }
        if(send_message(s,&reply,0,1)) {
            pair_receipt(s);delivery_receipt(s,&reply); /* Only means queued on host. */
        }
        return;
    }
    if(m->type!=COOP_VIEW_SAMPLE || s->role!=COOP_GUEST || !s->config.request_host_view ||
       !s->view.waiting || m->view_nonce!=s->view.nonce || m->view_request!=s->view.request)return;
    s->view.waiting=0;
    if(now<s->view.request_at || now-s->view.request_at>=COOP_VIEW_TTL ||
       m->view_age>=COOP_VIEW_TTL-(now-s->view.request_at)) {hide_view(s);return;}
    pair_receipt(s); /* A corresponding host actually replied within this guest poll. */
    if(!m->view_status) {hide_view(s);return;}
    if(m->view_load<s->view.load_floor ||
       (m->view_load==s->view.load_floor && s->view.terminal_floor &&
        m->view_status!=s->view.terminal_floor)) {hide_view(s);return;}
    if(m->view_load>s->view.load_floor) {s->view.load_floor=m->view_load;s->view.terminal_floor=0;}
    if(m->view_status==COOP_VIEW_DONE || m->view_status==COOP_VIEW_FAILED)s->view.terminal_floor=m->view_status;
    s->view.status=m->view_status;s->view.deadline=s->view.request_at+(COOP_VIEW_TTL-m->view_age);
    delivery_receipt(s,m);record(s,"host_view_row");
}
static void poll_view(CoopSession *s,uint64_t now) {
    if(!s->ready || s->role!=COOP_GUEST || !s->config.request_host_view ||
       !s->view.nonce || !view_capable(s))return;
    if(s->view.status && (now<s->view.request_at || now>=s->view.deadline))hide_view(s);
    if(now<s->view.next_poll || (s->view.waiting && now>=s->view.request_at &&
       now-s->view.request_at<COOP_VIEW_TTL) || s->view.request==UINT32_MAX)return;
    CoopMessage query={0};query.type=COOP_VIEW_REQUEST;query.view_nonce=s->view.nonce;
    query.view_request=s->view.request+1;s->view.next_poll=now+500;
    if(send_message(s,&query,0,1)) {
        s->view.request=query.view_request;s->view.request_at=now;s->view.waiting=1;
    }
}
static void reset_peer(CoopSession *s) {
    hide_view(s);memset(&s->view,0,sizeof(s->view));
    s->peer = NULL; s->ready = s->remote_active = s->have_sequence = s->guest_connected = 0;
    s->retry_pending=0;
    memset(&s->remote, 0, sizeof(s->remote));
    s->remote_received_at = 0;
    CoopWorldInit(&s->world, (uint32_t)s->role);
    if (s->role == COOP_GUEST) { s->session = 0; s->player_id = 0; }
}
static void reject(CoopSession *s, ENetPeer *peer, const char *reason) {
    ++s->rejected;
    /* Refusing a stray third endpoint does not disconnect the incumbent.
       Do not let this unrelated event retire its launcher status either. */
    record(s,s->peer && s->peer!=peer ? "foreign_peer_refused" : reason);
    enet_peer_disconnect_now(peer, COOP_DISCONNECT_REJECTED);
    if (s->peer == peer) {
        if(s->role==COOP_GUEST && s->config.auto_reconnect)
            s->retry_blocked=1; /* Observed protocol refusal requires operator action. */
        reset_peer(s);
    }
}
int CoopSessionStart(CoopSession *s, const CoopSessionConfig *config, CoopSessionLog log, void *context) {
    memset(s, 0, sizeof(*s));
    s->role = config->role; s->config = *config; s->log = log; s->log_context = context;
    CoopWorldInit(&s->world, (uint32_t)s->role);
    ENetAddress address = {0}; address.port = config->port;
    if ((s->role != COOP_HOST && s->role != COOP_GUEST) || !address.port ||
        !ipv4(config->address, &address.host) || (s->role == COOP_GUEST && !address.host) ||
        (config->share_host_view!=0 && config->share_host_view!=1) ||
        (config->share_host_view && (s->role!=COOP_HOST || !view_capable(s))) ||
        (config->request_host_view!=0 && config->request_host_view!=1) ||
        (config->request_host_view && (s->role!=COOP_GUEST || !view_capable(s))) ||
        (config->auto_reconnect!=0 && config->auto_reconnect!=1) ||
        (config->auto_reconnect && s->role!=COOP_GUEST)) return 1;
    strcpy(s->address,config->address); s->config.address=s->address;
    if (enet_initialize() < 0) return 2;
    s->host = enet_host_create(s->role == COOP_HOST ? &address : NULL, s->role == COOP_HOST ? 2 : 1, 2, 0, 0);
    if (!s->host) { enet_deinitialize(); return 3; }
    s->host->maximumPacketSize = COOP_WIRE_MAX;
    s->host->maximumWaitingData = 65536;
    s->host->checksum = enet_crc32;
    s->deadline = enet_time_get() + 5000;
    if (s->role == COOP_HOST) {
        if (BCryptGenRandom(NULL, (PUCHAR)&s->session, sizeof(s->session), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0 || !s->session) {
            CoopSessionStop(s); return 4;
        }
        s->player_id = 1;
        record(s, "listening");
    } else {
        s->peer = enet_host_connect(s->host, &address, 2, COOP_PROTOCOL);
        if (!s->peer) { CoopSessionStop(s); return 5; }
        record(s, "connecting");
    }
    return 0;
}
void CoopSessionPublish(CoopSession *s, uint32_t epoch, const float *position) {
    CoopSessionPublishPose(s, epoch, position, NULL);
}
void CoopSessionPublishPose(CoopSession *s, uint32_t epoch, const float *position,
    const float *heading) {
    memset(&s->local, 0, sizeof(s->local));
    s->local.type = COOP_STATE; s->local.epoch = epoch; s->local.active = position != NULL;
    if (position) memcpy(s->local.position, position, sizeof(s->local.position));
    if (position && heading && CoopHeadingValid(*heading, 1)) {
        s->local.heading = *heading; s->local.heading_valid = 1;
    }
}
void CoopSessionWorld(CoopSession *s, uint32_t epoch, const unsigned char *key) {
    CoopWorldSetLocal(&s->world, epoch, key);
}
static void receive(CoopSession *s, ENetEvent *event, uint32_t now) {
    CoopMessage message;
    if (!CoopWireDecode(event->packet->data, event->packet->dataLength, &message)) {
        reject(s, event->peer, "reject_wire"); return;
    }
    if (event->peer != s->peer) { reject(s, event->peer, "reject_peer"); return; }
    if(message.type==COOP_VIEW_REQUEST || message.type==COOP_VIEW_SAMPLE) {
        receive_view(s,&message,event->channelID,GetTickCount64());return;
    }
    /* Channels order independently: an unreliable pose can overtake reliable
       WELCOME. Drop it without caching state, refreshing the deadline or
       opening authority. Malformed packets/other channels still refuse. */
    if(s->role==COOP_GUEST && !s->ready && message.type==COOP_STATE && event->channelID==1) {
        ++s->stale;record(s,"pre_ready_state_ignored");return;
    }
    if (message.type == COOP_HELLO && s->role == COOP_HOST && !s->ready && event->channelID == 0) {
        if (message.session || message.capabilities != s->config.capabilities ||
            message.module_version!=s->config.module_version || memcmp(message.build, s->config.build, 32)) {
            reject(s, event->peer, "reject_compatibility"); return;
        }
        CoopMessage welcome = {0}; welcome.type = COOP_WELCOME; welcome.player_id = 2;
        welcome.capabilities = s->config.capabilities;
        welcome.module_version=s->config.module_version;
        send_message(s, &welcome, 0, 1);
        s->ready = 1; s->next_send = now;
        ++s->connections; record(s, "ready_host");
    } else if (message.type == COOP_WELCOME && s->role == COOP_GUEST && !s->ready && event->channelID == 0) {
        if (!message.session || message.player_id != 2 || message.capabilities != s->config.capabilities ||
            message.module_version!=s->config.module_version) {
            reject(s, event->peer, "reject_welcome"); return;
        }
        s->session = message.session; s->player_id = message.player_id;
        s->ready = 1; s->next_send = now;
        ++s->connections; record(s, "ready_guest");
        if(s->config.request_host_view && view_capable(s) && s->connections &&
           BCryptGenRandom(NULL,(PUCHAR)&s->view.nonce,sizeof(s->view.nonce),
                           BCRYPT_USE_SYSTEM_PREFERRED_RNG)>=0 && s->view.nonce)
            record(s,"host_view_scope");
        else s->view.nonce=0; /* Optional display failure cannot affect gameplay. */
    } else if (message.type >= COOP_WORLD_OFFER && message.type <= COOP_WORLD_COMMIT &&
               s->ready && event->channelID == 0) {
        if (message.session != s->session || !CoopWorldReceive(&s->world, message.type, &message.world)) {
            reject(s, event->peer, "reject_world"); return;
        }
        record(s, "world_control");
    } else if (message.type == COOP_STATE && s->ready && event->channelID == 1) {
        uint32_t remote_id = s->role == COOP_HOST ? 2 : 1;
        if (message.session != s->session || message.player_id != remote_id) {
            reject(s, event->peer, "reject_identity"); return;
        }
        if (message.world.generation && !CoopWorldAccepts(&s->world, message.world.generation, message.epoch)) {
            ++s->stale; return;
        }
        if (s->have_sequence && !CoopSequenceNewer(message.sequence, s->rx_sequence)) { ++s->stale; return; }
        if (s->have_sequence && message.epoch != s->remote.epoch && !CoopSequenceNewer(message.epoch, s->remote.epoch)) {
            ++s->stale; return;
        }
        s->remote = message; s->rx_sequence = message.sequence; s->have_sequence = 1;
        s->remote_received_at = now; /* Only accepted new state refreshes validity. */
        if (s->remote_active != (int)message.active) record(s, message.active ? "remote_active" : "remote_inactive");
        s->remote_active = (int)message.active; ++s->received_states;
    } else { reject(s, event->peer, "reject_phase"); return; }
    s->deadline = now + 10000;
}
uint32_t CoopSessionRemoteAge(const CoopSession *s, uint32_t now) {
    return s && s->have_sequence ? now - s->remote_received_at : UINT32_MAX;
}
void CoopSessionTick(CoopSession *s) {
    if (!s->host) return;
    uint32_t now = enet_time_get();
    ENetEvent event;
    for (unsigned int count = 0; count < 32 && enet_host_service(s->host, &event, 0) > 0; ++count) {
        if (event.type == ENET_EVENT_TYPE_CONNECT) {
            if(s->role==COOP_GUEST && event.peer!=s->peer) {
                reject(s,event.peer,"reject_peer"); continue;
            }
            if (s->role == COOP_HOST) {
                if(event.data!=COOP_PROTOCOL) {reject(s,event.peer,"reject_protocol");continue;}
                if(s->peer) {
                    ++s->rejected;record(s,"reject_busy");
                    enet_peer_disconnect_now(event.peer,COOP_DISCONNECT_BUSY);
                    continue; /* Keep the incumbent, its world and deadline. */
                }
                s->peer = event.peer;
            }
            enet_peer_timeout(event.peer, 8, 3000, 10000);
            s->deadline = now + 5000;
            if (s->role == COOP_GUEST) {
                s->guest_connected = 1;
                CoopMessage hello = {0}; hello.type = COOP_HELLO;
                memcpy(hello.build, s->config.build, 32); hello.capabilities = s->config.capabilities;
                hello.module_version=s->config.module_version;
                send_message(s, &hello, 0, 1);
            }
        } else if (event.type == ENET_EVENT_TYPE_RECEIVE) {
            receive(s, &event, now); enet_packet_destroy(event.packet);
        } else if (event.type == ENET_EVENT_TYPE_DISCONNECT && event.peer == s->peer) {
            if(event.data==COOP_DISCONNECT_HOST_CLOSED && s->role==COOP_GUEST && s->ready) {
                record(s,"host_closed"); /* Still retry; the host may restart. */
            } else if(event.data==COOP_DISCONNECT_REJECTED && s->role==COOP_GUEST && s->config.auto_reconnect) {
                s->retry_blocked=1; record(s,"retry_refused");
            } else if(event.data==COOP_DISCONNECT_BUSY && s->role==COOP_GUEST && s->config.auto_reconnect) {
                record(s,"retry_busy"); /* Existing two-second reconnect backoff. */
            }
            reset_peer(s); record(s, "disconnected");
        }
    }
    if (s->peer && (int32_t)(now - s->deadline) >= 0) {
        enet_peer_disconnect_now(s->peer, COOP_DISCONNECT_TIMEOUT); reset_peer(s); record(s, "timeout");
    }
    if (s->remote_active && CoopSessionRemoteAge(s, now) >= COOP_STATE_MAX_AGE_MS) {
        s->remote_active = 0; s->remote.active = 0;
        memset(s->remote.position, 0, sizeof(s->remote.position));
        s->remote.heading = 0; s->remote.heading_valid = 0;
        record(s, "remote_expired");
    }
    if(s->role==COOP_GUEST && s->config.auto_reconnect && !s->peer && !s->retry_blocked) {
        if(!s->retry_pending) {
            s->retry_pending=1; s->retry_at=now+2000; record(s,"retry_wait");
        } else if((int32_t)(now-s->retry_at)>=0) {
            ENetAddress address={0}; address.port=s->config.port;
            /* The address was validated and copied at startup. */
            if(!ipv4(s->address,&address.host)) {s->retry_blocked=1; return;}
            s->peer=enet_host_connect(s->host,&address,2,COOP_PROTOCOL);
            s->retry_pending=0;
            if(s->peer) {s->deadline=now+5000; record(s,"retry_connecting");}
            else record(s,"retry_unavailable");
        }
    }
    poll_view(s,GetTickCount64());
    if (s->ready && s->world.pending_type) {
        CoopMessage control = {0}; control.type = (uint16_t)s->world.pending_type;
        control.world = s->world.pending;
        if (send_message(s, &control, 0, 1)) {
            CoopWorldSent(&s->world);
            enet_host_flush(s->host);
        }
    }
    /* A menu/load/pause heartbeat may already be scheduled 500 ms away.
       Once a real pose returns, restore the ordinary active cadence without
       emitting a burst. Steady idle cadence and receive validity are unchanged. */
    if(s->ready && s->local.active && (int32_t)(s->next_send-now)>ACTIVE_SEND_MS)
        s->next_send=now+ACTIVE_SEND_MS;
    if (s->ready && (int32_t)(now - s->next_send) >= 0) {
        CoopMessage state = s->local; state.type = COOP_STATE; state.player_id = s->player_id;
        state.world.generation = s->world.ready ? s->world.offer.generation : 0;
        if (send_message(s, &state, 1, 0)) ++s->sent_states;
        s->next_send = now + (state.active ? ACTIVE_SEND_MS : IDLE_SEND_MS);
        enet_host_flush(s->host);
    }
}
/* Give an established guest an acknowledged close on the same ENet peer.
   An unsequenced disconnect_now is a one-shot UDP datagram. Do not pump
   game messages during shutdown or wait indefinitely for the guest. */
static void close_linked_host(CoopSession *s) {
    ENetPeer *peer=s->peer;
    uint64_t started=GetTickCount64();
    enet_peer_disconnect(peer,COOP_DISCONNECT_HOST_CLOSED);
    enet_host_flush(s->host);
    while(peer->state==ENET_PEER_STATE_DISCONNECTING) {
        uint64_t elapsed=GetTickCount64()-started;
        if(elapsed>=HOST_CLOSE_GRACE_MS) break;
        uint32_t left=(uint32_t)(HOST_CLOSE_GRACE_MS-elapsed);
        ENetEvent event;
        /* A short service interval also advances ENet retransmissions when
           no inbound datagram wakes the socket. Fits the worker's 1 s stop. */
        int n=enet_host_service(s->host,&event,left<HOST_CLOSE_POLL_MS ? left : HOST_CLOSE_POLL_MS);
        if(n<0)break;
        if(n>0 && event.type==ENET_EVENT_TYPE_RECEIVE)enet_packet_destroy(event.packet);
        if(n>0 && event.type==ENET_EVENT_TYPE_DISCONNECT && event.peer==peer)break;
    }
}
void CoopSessionStop(CoopSession *s) {
    if (!s->host) return;
    if(s->peer && s->role==COOP_HOST && s->ready)close_linked_host(s);
    else if(s->peer)enet_peer_disconnect_now(s->peer,0);
    reset_peer(s); enet_host_destroy(s->host); s->host = NULL;
    s->retry_pending=0;
    enet_deinitialize(); record(s, "stopped");
}
