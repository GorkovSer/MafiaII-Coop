"""Passive single-PC Joe comparison, not a world or mission producer.

Explicitly supply two closed visual-only probe logs from the SAME Windows
boot. Only relative delays and counts leave this tool, never save IDs,
processes, absolute clock values, player IDs or raw observation rows.
"""
import argparse
from dataclasses import dataclass, field
import io
import json
from pathlib import Path
import re

import quest_event_audit as quest
from joe_attempt_audit import CONTROL, PLAYER, PROGRESS, name_words, require


@dataclass
class Episode:
    ready: int
    active: bool = False
    baseline: tuple | None = None
    rows: list = field(default_factory=list)
    paused_candidates: int = 0
    closed: bool = False
    host_closed: bool = False

    def interrupt(self):
        self.baseline = None

    def feed(self, tick, observed, epoch, cycle, player, state, stable):
        identity = (epoch, cycle, player)
        previous = self.baseline
        self.interrupt()
        if (not self.active or self.closed or tick < self.ready or not all(identity)
                or not 0 <= observed-tick < 500 or observed >= 1 << 64):
            return False
        self.baseline = (identity, tick, observed, state)
        if not previous or previous[0] != identity:
            return True
        # Require two different, coherent local frames. Never bridge over
        # a pause, invalid player, changed load, dropped sample or reconnect.
        if (stable and state == previous[3] and 0 < tick-previous[1] <= 1000
                and 0 < observed-previous[2] <= 1000):
            self.rows.append((tick, observed, state))
        return True


NET = re.compile(r"network=([a-z_]+) thread=([1-9][0-9]{0,9}) sent=[0-9]{1,10} "
                 r"received=[0-9]{1,10} ms=([1-9][0-9]{0,19}) utc_ms=[0-9]{1,20}")
LIFE = re.compile(r"observer=(\w+) value=([0-9]+) thread=([1-9][0-9]{0,9}) detail=[0-9]+")
ORDER = ["load_started", "mission_before_open", "mission_open", "game_init", "load_finished"]
CLOSE = {"mission_before_close", "mission_close", "game_done", "shutdown"}
IDS = [251010001, 251010037, 251010002, 251010003, 251010032, 251010003]


def history(row):
    """Selected instance shape, not identity. Slot 3 has the same name."""
    children, named = row["objectives"], row.get("named", {})
    if not (row["status"] == 5 and row["key"] == 2 and row["kind"] == 12 and
            not row["state"] and row["children"] == 6 and named.get("matched") and
            named["slot"] == 5 and [c["text_id"] for c in children] == IDS and
            [c["state"] for c in children[:5]] == [1]*5 and children[5]["state"] <= 2 and
            all((c["name0"], c["name1"]) == name_words(c["text_id"]) for c in children)):
        return None
    return children[5]["state"]


def observe(episode, row, context):
    state = history(row)
    if row["event"] == 4 and state is not None:
        episode.paused_candidates += 1
    transition = row.get("transition", {}).get("kind")
    if row["event"] != 3 or state is None or transition not in (1, 2, 3, 4) or len(context) != 3:
        return
    progress, control, player = [pattern.fullmatch(line) for pattern, line in
                                  zip((PROGRESS, CONTROL, PLAYER), context)]
    if not progress or not player or not control or control[1] == "10" or control[2] != "0":
        return
    tick = row["ms"]
    epoch, cycle, actor = int(progress[2]), int(progress[3]), int(player[3])
    if (progress[2] != player[2] or max(epoch, cycle, actor) > 0xffffffff or
            not tick <= int(progress[1]) <= int(player[1]) < tick+500):
        return
    require(epoch == cycle == 1, "unexpected epoch or load cycle")
    return episode.feed(tick, int(player[1]), epoch, cycle, actor, state, transition == 2)


def timeline(reader, role):
    require(role in ("host", "guest"), "invalid role")
    data = reader.read(quest.MAX_BYTES+1)
    require(len(data) <= quest.MAX_BYTES and data.endswith(b"\n"), "incomplete or oversize log")
    samples = quest.audit_stream(io.BytesIO(data))["samples"]
    require(samples, "no local goal samples")
    owner = samples[0]["thread"]
    episodes, order, context = [], [], []
    live = current = sample = None
    network_thread = last_tick = 0
    opening = "listening" if role == "host" else "connecting"
    started = finished = stopped = ended = paused = False
    guest_connecting = role == "guest"
    index = 0

    def flush():
        if live and current is live and sample is not None:
            if not ended or not observe(live, sample, context):
                live.interrupt()

    for line in data.decode("utf-8-sig").split("\n"):
        line = line.removesuffix("\r")
        require(len(line.splitlines()) <= 1, "embedded line break")
        if line.startswith("network="):
            event = NET.fullmatch(line)
            require(event and not stopped, "malformed or late network event")
            name, thread, tick = event[1], int(event[2]), int(event[3])
            require(last_tick <= tick < 1 << 64, "network clock changed")
            last_tick = tick
            # Bootstrap runs on the launcher thread; the worker owns all
            # events after worker_started. Never accept two worker owners.
            if not started:
                require(name == opening, "wrong local role")
                started = True
                continue
            if not network_thread:
                require(name == "worker_started", "missing worker")
                network_thread = thread
                continue
            require(thread == network_thread, "network owner changed")
            require(role == "guest" or name != "host_closed", "invalid closure role")
            if name in ("ready_host", "ready_guest"):
                require(name == "ready_"+role and (not live or live.closed), "unexpected peer")
                guest_connecting = False
                live = Episode(tick)
                episodes.append(live)
            elif name == "remote_active":
                require(live and not live.closed, "active before handshake")
                live.active = True
                live.interrupt()
            elif name in ("remote_inactive", "remote_expired", "host_closed", "disconnected",
                          "stopped", "timeout", "retry_wait", "retry_connecting"):
                if live:
                    live.interrupt()
                    live.active = False
                    live.host_closed |= name == "host_closed"
                    live.closed |= name not in ("remote_inactive", "remote_expired")
                if name not in ("remote_inactive", "remote_expired"):
                    guest_connecting = role == "guest" and name == "retry_connecting"
                stopped |= name == "stopped"
            elif name == "pre_ready_state_ignored":
                # A host pose reached this guest before WELCOME. No receipt, admission,
                # active peer or fresh baseline can be inferred from a drop.
                require(guest_connecting and (not live or live.closed), "pose drop outside guest connect")
                continue
            elif name in ("foreign_peer_refused", "reject_busy"):
                # Only a known incumbent is in scope. These worker notices
                # refer to someone else and do not interrupt its local sample.
                require(role == "host" and live and not live.closed, "no known host incumbent")
                continue
            elif name == "world_control":
                continue
            else:
                raise ValueError("unsupported network trace")
            current = None
        elif line.startswith("observer="):
            item = LIFE.fullmatch(line)
            require(item, "malformed callback")
            event = item[1]
            if event in ORDER or event in CLOSE or event in ("game_paused", "game_unpaused"):
                require(int(item[3]) == owner, "foreign lifecycle event")
                if event in ORDER:
                    order.append(event)
                    require(not finished and order == ORDER[:len(order)], "unexpected load order")
                if event in ("game_paused", "game_unpaused") and order == ORDER:
                    paused = event == "game_paused"
                if event in CLOSE:
                    finished = True
                if live:
                    live.interrupt()
                current = None
        elif line.startswith("quest_observation "):
            flush()
            require(index < len(samples), "unmatched sample")
            sample = samples[index]
            index += 1
            current = live if not finished and order == ORDER and live and not live.closed else None
            ended = False
            context = []
        elif line.startswith("quest_sample_end "):
            ended = True
        elif line.startswith(("script_progress", "player_control", "player_sample", "player_reader_status")):
            if current:
                if not ended or (paused and sample["event"] == 3) or len(context) >= 3:
                    current.interrupt()
                    current = None
                else:
                    context.append(line)
    require(index == len(samples) and episodes and order == ORDER and finished and stopped
            and all(e.closed for e in episodes),
            "closed single-load sessions required")
    return episodes


def compare(host, guest):
    """Same boot only. Handshake proximity pairs records, not attempts."""
    require(len(guest) == 1, "single guest connection required")
    g = guest[0]
    candidates = [h for h in host if abs(h.ready-g.ready) <= 1000]
    require(len(candidates) == 1, "no unique local peer window")
    h = candidates[0]
    require(h.rows and g.rows, "no stable local Joe observations")
    paired = equal = active = 0
    i = j = 0
    while i < len(h.rows) and j < len(g.rows):
        a, b = h.rows[i], g.rows[j]
        if abs(a[0]-b[0]) <= 250:
            paired += 1
            equal += a[2] == b[2]
            active += a[2] == b[2] == 0
            i += 1
            j += 1
        elif a[0] < b[0]:
            i += 1
        else:
            j += 1
    require(paired, "no contemporaneous local snapshots")
    return dict(schema=1, connection=host.index(h)+1, paired=paired, both_active=active,
                differing=paired-equal, ignored_paused_guest=g.paused_candidates,
                first_host_delay_ms=h.rows[0][1]-h.ready, first_guest_delay_ms=g.rows[0][1]-g.ready,
                host_closed_notice=g.host_closed, world_verified=False, host_attempt_verified=False,
                goal_instance_verified=False, engine_apply_verified=False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    parser.add_argument("guest", type=Path)
    args = parser.parse_args()
    try:
        with args.host.open("rb") as first, args.guest.open("rb") as second:
            print(json.dumps(compare(timeline(first, "host"), timeline(second, "guest"))))
    except (OSError, ValueError) as exc:
        parser.exit(1, "Joe comparison refused: " + (str(exc) if type(exc) is ValueError else "unavailable input") + "\n")
