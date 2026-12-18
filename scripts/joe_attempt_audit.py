"""Correlate a single isolated load and a Joe transition in one closed log.

No raw save, thread, path, time or physical identity is returned. File order
is evidence of local observation only. Never grants mission/network authority.
"""
import argparse
import io
import json
import re
from pathlib import Path

import quest_event_audit as quest
import restore_call_audit as restore
import save_load_audit as save
from joe_replay_frames import extract_samples, name_words


def require(ok, message):
    if not ok:
        raise ValueError(message)


def read_rows(source, followup=False):
    """One bounded pass. Preserve malformed prefixes for the existing auditors."""
    selected = []
    extra = ("script_progress", "player_", "observer=") if followup else ()
    scanned = retained = 0
    while True:
        raw = source.readline(quest.MAX_LINE_BYTES + 1)
        if not raw:
            break
        require(len(raw) <= quest.MAX_LINE_BYTES, "oversize source line")
        line = raw.decode("utf-8" if scanned else "utf-8-sig")
        scanned += len(raw)
        require(scanned <= quest.MAX_SCAN_BYTES, "source budget")
        if line.startswith(("restore_", "attempt_trace", "save_load_", "observer=load_",
                            "observer=game_paused ", "observer=game_unpaused ",
                            "observer=mission_", "observer=game_done ") + quest.ROW_PREFIXES + extra):
            retained += len(raw)
            require(retained <= 10 * 1024 * 1024 and len(selected) < 50000, "row budget")
            row = line.removesuffix("\n").removesuffix("\r")
            require(len(row.splitlines()) == 1, "embedded line break")
            selected.append(row)
    return selected


PROGRESS = re.compile(r"script_progress ms=([1-9][0-9]{0,19}) event=3 epoch=([1-9][0-9]{0,9}) "
                      r"load_starts=([1-9][0-9]{0,9}) load_phase=2 initialized=1 loaded=1 paused=0 "
                      r"status=5 world_verified=0 checkpoint_verified=0 mission_number=2 mission_part=1")
CONTROL = re.compile(r"player_control status=3 mode=(0|1|10) native_lock_query=([01]) ownership_verified=0")
VEC = r"-?[0-9]{1,9}\.[0-9]{5}(?:,-?[0-9]{1,9}\.[0-9]{5}){2}"
PLAYER = re.compile(r"player_sample ms=([1-9][0-9]{0,19}) epoch=([1-9][0-9]{0,9}) guid=([1-9][0-9]{0,9}) "
                    rf"xyz={VEC} model_valid=1 model={VEC} heading_valid=[01] heading=-?[0-9]{{1,2}}\.[0-9]{{6}}")


def check_route_context(lines, starts, ends, samples, hit, last, *, first=None):
    """Strict for the two pinned control traces, not a general cutscene parser."""
    identity = previous = None
    locked = returned = False
    for i in range(hit-2 if first is None else first, last+1):
        stop = starts[i+1] if i+1 < len(starts) else len(lines)
        context = [(pos, lines[pos]) for pos in range(starts[i], stop)
                   if lines[pos].startswith(("script_progress", "player_"))]
        require(len(context) == 3 and context[0][0] > ends[i], "missing or extra player context")
        progress, control, player = [pattern.fullmatch(row[1]) for pattern, row in
                                     zip((PROGRESS, CONTROL, PLAYER), context)]
        require(progress and control and player, "unexpected chapter, player or control")
        tick = samples[i]["ms"]
        clocks = (int(progress[1]), int(player[1]))
        require(all(tick <= time < tick+1000 for time in clocks) and
                (previous is None or all(0 < b-a <= 1000 for a, b in zip(previous, clocks))),
                "player or progress clock discontinuity")
        previous = clocks
        current = (progress[2], progress[3], player[3])
        require(player[2] == progress[2] and (identity is None or identity == current) and
                all(int(value) <= 0xffffffff for value in current), "changed player, load or epoch")
        identity = current
        mode, lock = map(int, control.groups())
        require((mode == 10) == bool(lock), "ambiguous player lock")
        if lock:
            require(i >= hit and not returned, "unexpected or repeated control loss")
            locked = True
        elif locked:
            returned = True
    require(locked and returned, "cutscene lock or return not witnessed")
    return context[-1][0]


def follow_garage(samples, hit, lines, starts, ends, events, invalidations, owner, terminal, *,
                  first=None, emit_frames=True):
    """Session-local history, not an independent checkpoint or identity key.

    Keep every intermediate observation, including the idle interval in the
    apartment. A late seventh child must not be fabricated at the Joe trigger.
    """
    first_garage = None
    rows = []
    first = hit-2 if first is None else first
    require(0 <= first <= hit-2, "invalid beginning of local objective history")
    base = samples[first]["ms"]
    previous = None
    ids = [251010001, 251010037, 251010002, 251010003, 251010032, 251010003]
    for i in range(first, min(len(samples), first+1200)):
        row = samples[i]
        children = row["objectives"]
        count = row["children"]
        if count == 7 and first_garage is None:
            first_garage = i
        garage = first_garage is not None
        expected = ids + [251010034] if garage else ids
        state = [1]*5 + [int(i >= hit)] + ([0] if garage else [])
        named = row.get("named", {})
        require(row["thread"] == owner and row["event"] == 3 and row["status"] == 5 and
                row["key"] == 2 and row["kind"] == 12 and row["state"] == 0 and
                count == len(expected) and named.get("matched") and named["slot"] == 5 and
                [c["text_id"] for c in children] == expected and
                [c["state"] for c in children] == state and
                all((c["name0"], c["name1"]) == name_words(c["text_id"]) for c in children),
                "unexpected follow-up world, slot history or outcome")
        if previous is not None:
            require(0 < row["ms"] - previous <= 1000, "gap during follow-up")
        previous = row["ms"]
        if i < hit:
            require(row["transition"]["kind"] in ((1, 2) if i == first else (2,)),
                    "interrupted local active history before Joe")
        if i > hit:
            require(row["transition"]["kind"] == (1 if i == first_garage else 2),
                    "follow-up transition discontinuity")
        if emit_frames:
            words = [100 + row["ms"] - base, row["key"], row["kind"], row["state"], count]
            for child in children:
                words.extend(child[k] for k in ("slot", "text_id", "state", "name0", "name1"))
            rows.append(" ".join(map(str, words)))
        if garage and i == first_garage+1:
            break
    require(first_garage is not None and first_garage > hit and i == first_garage+1,
            "missing two successive active garage samples")
    left = starts[first]
    right = check_route_context(lines, starts, ends, samples, hit, i, first=first)
    require(not any(terminal < pos <= right for _, pos in events) and
            not any(left <= pos <= right and lines[pos].startswith("observer=")
                    for pos in invalidations), "load, pause or teardown during follow-up")
    closed = any(line.startswith(("save_load_stop", "restore_stop", "restore_hook restored=",
                                  "save_load_hook restored=")) for line in lines[:right+1])
    detail = {"garage_active_candidate": True, "restore_covered_garage": not closed,
              "garage_delay_ms": samples[first_garage]["ms"] - samples[hit]["ms"],
              "route_sample_count": i-first+1}
    return detail, str(len(rows)) + "\n" + "\n".join(rows) if emit_frames and not closed else None


def audit(source, followup=False):
    lines = read_rows(source, followup)
    data = ("\n".join(lines) + "\n").encode()
    calls = save.audit_stream(io.BytesIO(data))
    samples = quest.audit_stream(io.BytesIO(data))["samples"]
    wrapper = restore.inspect_restore_calls("\n".join(
        line for line in lines if line.startswith(("restore_", "attempt_trace"))))
    require(wrapper["schema"] == 3 and not wrapper["foreign_thread_records"] and
            not wrapper["records_after_stop"] and wrapper["capture_count"] == wrapper["stop_count"],
            "missing or incomplete chain instrumentation")
    require(calls["restoration_observed"] and not calls["restoration_failed"] and
            not calls["captures_after_restore"] and not calls["load_open_at_eof"] and
            len(calls["calls"]) == calls["restoration_count_snapshot"] ==
            calls["candidate_complete_pairs"] == calls["load_starts"] == calls["load_finishes"],
            "incomplete SAVE observation")
    # Interleaving unrelated telemetry is expected. A read or callback outside
    # its bracket must never be matched to the next same-ID request.
    events, starts, ends, invalidations = [], [], [], []
    for pos, line in enumerate(lines):
        prefix = line.partition(" ")[0]
        if prefix == "attempt_trace":
            token = restore.TRACE.fullmatch(line)[2]
        elif prefix in ("restore_request", "save_load_call", "observer=load_started",
                        "observer=load_finished", "restore_call"):
            token = prefix
        else:
            if prefix == "quest_observation":
                starts.append(pos)
            if prefix == "quest_sample_end":
                ends.append(pos)
            if prefix.startswith(("observer=", "save_load_stop", "restore_stop")):
                invalidations.append(pos)
            continue
        events.append((token, pos))
    first = [i for i, item in enumerate(events) if item[0] == "1"]
    require(first and first[0] == 0 and len(first) == len(calls["calls"]), "unpaired load")
    count = len(first)
    attempts, owner, last = [], None, 0
    for i, begin in enumerate(first):
        segment = events[begin:first[i+1] if i+1 < count else len(events)]
        keys = [kind for kind, _ in segment]
        require(keys[:11] == ["1", "restore_request", "save_load_call", "2", "3", "4",
                              "observer=load_started", "5", "observer=load_finished",
                              "6", "restore_call"] and
                all(kind in ("0", "6", "7", "8", "9") for kind in keys[11:]),
                "missing/reordered local load witness")
        trace = restore.TRACE.fullmatch(lines[segment[0][1]])
        req = tuple(map(int, restore.REQUEST.fullmatch(lines[segment[1][1]]).groups()))
        ret = tuple(map(int, restore.CALL.fullmatch(lines[segment[10][1]]).groups()))
        read = calls["calls"][i]
        owner = owner or req[3]
        require(int(trace[1]) == i+1 and int(trace[3]) == req[5] and req[6] == 1 and
                read["owner_match"] and read["result"] == 0 and ret[5] == 1 and
                req[3] == read["thread"] == ret[3] == owner and
                0 < req[4] == read["id"] == ret[4] <= 0x7fffffff and
                last <= req[1] <= req[2] <= read["ms"] <= ret[1] <= ret[2],
                "load request, read and return disagree")
        last = ret[2]
        attempts.append({"mode": req[5], "active": "7" in keys, "done": "8" in keys,
                         "failed": "9" in keys})
    require(len(starts) == len(ends) == len(samples), "incomplete quest groups")
    terminals = [i for i, row in enumerate(samples) if row.get("transition", {}).get("kind", 0) >= 3]
    completed = [i for i, row in enumerate(attempts) if row["done"]]
    frame_text = None
    if terminals or completed:
        require(len(completed) == 1, "terminal without one completed local attempt")
        frame_text = extract_samples(samples)
        hit = terminals[0]
        idx = completed[0]
        sequence = events[first[idx]:first[idx+1] if idx+1 < count else len(events)]
        outer = restore.CALL.fullmatch(lines[sequence[10][1]])
        terminal = next(pos for kind, pos in sequence if kind == "8")
        left, right = starts[hit-2], max(terminal, ends[hit])
        bound = starts[hit+1] if hit+1 < len(samples) else len(lines)
        require(sequence[10][1] < left and int(outer[3]) < samples[hit-2]["ms"] and
                samples[hit]["thread"] == owner and ends[hit-1] < terminal < bound and
                any(kind == "7" and pos < starts[hit-1] for kind, pos in sequence) and
                not any(left <= pos <= right for pos in invalidations) and
                not any(left <= pos <= right and kind not in ("7", "8") for kind, pos in events),
                "terminal spans a pause, different owner, load, or observation gap")
    report = dict(schema=1, loads=attempts, same_window_candidate=bool(frame_text),
                  world_verified=False, host_attempt_verified=False, engine_apply_verified=False)
    if followup:
        require(frame_text, "no same-window completion to follow")
        detail, frame_text = follow_garage(samples, hit, lines, starts, ends, events,
                                            invalidations, owner, terminal)
        report.update(detail)
    return report, frame_text


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("private_log", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--garage", action="store_true", help="validate subsequent garage activation")
    mode.add_argument("--route", action="store_true", help="emit local fixture rows only if both monitors span the route")
    mode.add_argument("--frames", action="store_true", help="print only the three re-based local frames")
    args = parser.parse_args()
    try:
        with args.private_log.open("rb") as log:
            summary, frames = audit(log, followup=args.garage or args.route)
        if args.frames or args.route:
            require(frames, "no same-window completion or monitors stopped before garage")
            print(frames)
        else:
            print(json.dumps(summary))
    except (OSError, ValueError) as exc:
        parser.exit(1, "Local Joe audit refused: " + ("input unavailable" if isinstance(exc, OSError) else str(exc)) + "\n")
