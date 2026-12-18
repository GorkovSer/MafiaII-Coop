"""Private, optional evidence of each game's own successor, not remote application.

Consumes only already-written bounded telemetry. It cannot change the running
game or contact anyone. Coordinates, timestamps, player and quest keys and
native frame text are never returned.
"""
from bisect import bisect_left, bisect_right
import re

from joe_attempt_audit import CONTROL, PLAYER, PROGRESS, follow_garage
from joe_replay_frames import extract_samples
from restore_call_audit import TRACE
import quest_event_audit as quest

FRAME = re.compile(r"joe_frame_link sample=([1-9][0-9]{0,3}) ms=([1-9][0-9]{0,19}) "
                   r"load_starts=([1-9][0-9]{0,9}) epoch=([1-9][0-9]{0,9}) actor=([1-9][0-9]{0,9}) "
                   r"status=(active|done|failed) local_only=1")


def need(value):
    if not value:
        raise ValueError("native successor not established")


class NativeRows:
    def __init__(self):
        self.records, self.numbers, self.size = [], [], 0
        self.available = True
        self.requests = []
        self.links, self.link_nums = [], []

    def collect(self, n, line, byte_size):
        if not self.available:
            return
        # The normal visual launch need not enable restore diagnostics. When
        # the log does contain a new request, close this local route immediately,
        # not only when the engine later emits load_started. Keep ONLY positions.
        is_attempt = line.startswith("attempt_trace")
        trace = TRACE.fullmatch(line) if is_attempt else None
        barrier = line.startswith(("restore_request", "save_load_call", "restore_call")) or (
            is_attempt and (not trace or trace[2] not in ("7", "8", "9")))
        is_link = line.startswith("joe_frame_link")
        if not barrier and not is_link and not line.startswith(quest.ROW_PREFIXES + ("script_progress", "player_")):
            return
        self.size += byte_size
        if self.size > 10*1024*1024 or len(self.records)+len(self.requests)+len(self.links) >= 50000:
            self.available = False
            self.records.clear()
            self.numbers.clear()
            self.requests.clear()
            self.links.clear()
            self.link_nums.clear()
            return
        if is_link:
            self.links.append(line)
            self.link_nums.append(n)
            return
        if barrier:
            self.requests.append(n)
            return
        self.records.append(line)
        self.numbers.append(n)

    def verdict(self, episode, packet, role, uninterrupted):
        # A missing/ambiguous local native trace cannot undo independent proof
        # that a spectator packet arrived, nor can it turn into positive proof.
        try:
            self.check(episode, packet, role, uninterrupted)
        except (ValueError, KeyError, IndexError):
            return "not_verified"
        return "garage_active_observed"

    def check(self, e, packet, role, uninterrupted):
        need(self.available and self.records and role in ("host", "guest"))
        pn, _, host_load, pstate = packet
        need(pstate == "done" and e.start < pn < e.end)
        local = e.local
        idx = bisect_left([r[0] for r in local], pn)
        if role == "host":
            need(idx > 0 and local[idx-1][2:] == (host_load, "done"))
            # Find the first terminal in the uninterrupted heartbeat sequence;
            # matching a later heartbeat to an unrelated old native group is not evidence.
            mark = idx-1
            while mark and local[mark-1][3] == "done":
                need(local[mark-1][2] == host_load and
                     0 < local[mark][1]-local[mark-1][1] <= 1000)
                mark -= 1
            load = host_load
            left, right = local[mark][0], pn
        else:
            need(0 < idx < len(local) and local[idx-1][3] == local[idx][3] == "active")
            load = local[idx][2]
            mark = idx
            while mark < len(local) and local[mark][3] == "active":
                need(local[mark][2] == load and 0 < local[mark][1]-local[mark-1][1] <= 1000)
                mark += 1
            need(mark < len(local))
            left, right = local[idx-1][0], local[mark][0]
        need(mark > 0 and local[mark][2:] == (load, "done") and
             local[mark-1][2:] == (load, "active") and
             0 < local[mark][1]-local[mark-1][1] <= 1000 and
             uninterrupted(e.breaks, left, right))

        lines, nums = self.records, self.numbers
        qs = "\n".join(line for line in lines if line.startswith(quest.ROW_PREFIXES))
        samples = quest.audit(qs)["samples"]
        starts = [i for i, line in enumerate(lines) if line.startswith("quest_observation ")]
        ends = [i for i, line in enumerate(lines) if line.startswith("quest_sample_end ")]
        times = [s["ms"] for s in samples]
        need(len(starts) == len(ends) == len(times) and times)

        def bind(local_row):
            # For legacy captures keep the exact previously supported ordering.
            # A new producer binds the same-tick actor/load directly in one
            # private write. Never infer it from the nearest timestamp alone:
            # the periodic progress/pose evidence can belong to a later tick.
            n, ms, local_load, status = local_row
            i = bisect_left(times, ms)
            need(i < len(times) and times[i] == ms)
            stop = starts[i+1] if i+1 < len(starts) else len(lines)
            insert = bisect_right(nums, n)
            need(ends[i] < insert < stop and insert >= 1 and local_load == load and
                 samples[i].get("named", {}).get("state") == (1 if status == "done" else 0))
            if not self.links:
                p = PROGRESS.fullmatch(lines[insert-1])
                need(p and int(p[3]) == load and lines[insert].startswith("player_control "))
                return i
            lo = bisect_right(self.link_nums, nums[ends[i]])
            hi = bisect_left(self.link_nums, nums[stop]) if stop < len(nums) else len(self.links)
            need(hi == lo+1 and self.link_nums[lo] == n+1)
            link = FRAME.fullmatch(self.links[lo])
            need(link and int(link[1]) == samples[i]["sample"] and int(link[2]) == ms and
                 int(link[3]) == load and link[6] == status)
            positions = [j for j in range(ends[i]+1, stop)
                         if lines[j].startswith(("script_progress", "player_"))]
            need(len(positions) == 3 and insert <= positions[1])
            p = PROGRESS.fullmatch(lines[positions[0]])
            control = CONTROL.fullmatch(lines[positions[1]])
            player = PLAYER.fullmatch(lines[positions[2]])
            need(p and control and player and int(p[3]) == load and
                 p[2] == player[2] == link[4] and player[3] == link[5] and
                 ms <= int(p[1]) <= int(player[1]) <= ms+250)
            return i

        hit = bind(local[mark])
        need(hit >= 2 and bind(local[mark-1]) == hit-1)
        first = hit-2
        if role == "guest":
            # The very active rows bracketing the real spectator delivery must
            # be snapshots in this same local sequence before the terminal.
            origin = bind(local[idx-1])
            need(origin <= hit-2 and all(bind(local[j]) == origin+j-idx+1
                                        for j in range(idx, mark+1)))
            first = origin
        extract_samples(samples[hit-2:hit+1])  # validated full active/active/done history; never return its text
        detail, _ = follow_garage(samples, hit, lines, starts, ends, [], [],
                                  samples[hit]["thread"], ends[hit], first=first, emit_frames=False)
        need(detail.get("garage_active_candidate"))
        last = first+detail["route_sample_count"]-1
        stop = starts[last+1] if last+1 < len(starts) else len(lines)
        last_context = [i for i in range(ends[last]+1, stop) if lines[i].startswith("player_sample ")]
        need(len(last_context) == 1)
        first_n, last_n = nums[starts[first]], nums[last_context[0]]
        need(e.start < first_n < last_n < e.end and
             uninterrupted(e.breaks, min(first_n, left), max(last_n, right)) and
             uninterrupted(self.requests, min(first_n, left), max(last_n, right)))
