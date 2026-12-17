"""Correlate a single isolated load and a Joe transition in one closed log.

No raw save, thread, path, time or physical identity is returned. File order
is evidence of local observation only. Never grants mission/network authority.
"""
import argparse
import io
import json
from pathlib import Path

import quest_event_audit as quest
import restore_call_audit as restore
import save_load_audit as save
from joe_replay_frames import extract_samples


def require(ok, message):
    if not ok:
        raise ValueError(message)


def read_rows(source):
    """One bounded pass. Preserve malformed prefixes for the existing auditors."""
    selected = []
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
                            "observer=mission_", "observer=game_done ") + quest.ROW_PREFIXES):
            retained += len(raw)
            require(retained <= 10 * 1024 * 1024 and len(selected) < 50000, "row budget")
            row = line.removesuffix("\n").removesuffix("\r")
            require(len(row.splitlines()) == 1, "embedded line break")
            selected.append(row)
    return selected


def audit(source):
    lines = read_rows(source)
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
    return report, frame_text


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("private_log", type=Path)
    parser.add_argument("--frames", action="store_true", help="print only the three re-based local frames")
    args = parser.parse_args()
    try:
        with args.private_log.open("rb") as log:
            summary, frames = audit(log)
        if args.frames:
            require(frames, "no same-window completion")
            print(frames)
        else:
            print(json.dumps(summary))
    except (OSError, ValueError) as exc:
        parser.exit(1, "Local Joe audit refused: " + ("input unavailable" if isinstance(exc, OSError) else str(exc)) + "\n")
