"""Validate complete private quest event samples; never derive mission authority."""
import argparse
import hashlib
import json
from pathlib import Path

MAX_BYTES = 8 * 1024 * 1024
MAX_SCAN_BYTES = 64 * 1024 * 1024
MAX_LINE_BYTES = 4096
ROW_PREFIXES = ("quest_observation", "quest_child", "quest_named", "quest_transition", "quest_budget", "quest_sample_end")
HEADER = {"sample", "ms", "event", "thread", "status", "key", "kind", "state", "children", "identity_verified"}
CHILD = {"sample", "slot", "text_id", "state", "name0", "name1"}
END = {"sample", "budget_end"}
NAMED = {"sample", "matched", "slot", "text_id", "state", "name0", "name1"}
TRANSITION = {"sample", "kind", "before_ms", "after_ms", "slot", "from_state", "to_state"}
BUDGET = {"samples", "interval_ms"}


def fields(line, expected):
    pairs = line.split()[1:]
    result = {}
    for pair in pairs:
        parts = pair.split("=")
        if len(parts) != 2 or parts[0] in result or not parts[1].isascii() or not parts[1].isdigit():
            raise ValueError("invalid/duplicate diagnostic field")
        result[parts[0]] = int(parts[1])
    if result.keys() != expected:
        raise ValueError("unexpected diagnostic fields")
    for key, value in result.items():
        if value > (2**64 - 1 if key in ("ms", "before_ms", "after_ms") else 2**32 - 1):
            raise ValueError("diagnostic integer overflow")
    return result


def audit(text):
    if len(text.encode("utf-8")) > MAX_BYTES:
        raise ValueError("private log exceeds budget")
    samples = []
    pending = None
    owner = None
    named_mode = None
    transition_mode = None
    sample_limit = 240
    budget_seen = False
    for line in text.splitlines():
        if line.startswith("quest_budget "):
            row = fields(line, BUDGET)
            if budget_seen or pending is not None or samples or not 1 <= row["samples"] <= 1200 or row["interval_ms"] != 500:
                raise ValueError("invalid/late/duplicate observation budget")
            sample_limit = row["samples"]
            budget_seen = True
        elif line.startswith("quest_observation "):
            row = fields(line, HEADER)
            if pending is not None or row["sample"] != len(samples) + 1 or row["sample"] > sample_limit:
                raise ValueError("incomplete/out-of-order sample")
            if row["event"] not in (3, 4, 22) or not row["thread"] or row["identity_verified"]:
                raise ValueError("invalid callback/identity claim")
            if row["status"] > 5 or row["kind"] > 255 or row["children"] > 32:
                raise ValueError("invalid reader status/budget")
            if row["status"] != 5 and (row["kind"] or row["state"] or row["children"]):
                raise ValueError("failure retained candidate data")
            if owner is not None and owner != row["thread"]:
                raise ValueError("diagnostic owner changed")
            if samples and row["ms"] - samples[-1]["ms"] < 500:
                raise ValueError("clock/cadence violation")
            owner = row["thread"]
            pending = dict(row, objectives=[])
        elif line.startswith("quest_child "):
            row = fields(line, CHILD)
            if pending is None or row["sample"] != pending["sample"] or row["slot"] != len(pending["objectives"]):
                raise ValueError("orphan/out-of-order child")
            if len(pending["objectives"]) >= pending["children"]:
                raise ValueError("excess child")
            pending["objectives"].append(row)
        elif line.startswith("quest_named "):
            row = fields(line, NAMED)
            if pending is None or row["sample"] != pending["sample"] or "named" in pending:
                raise ValueError("orphan/duplicate named result")
            if row["matched"] not in (0, 1):
                raise ValueError("invalid named match flag")
            if not row["matched"] and any(row[key] for key in NAMED - {"sample", "matched"}):
                raise ValueError("unmatched result retained candidate")
            if row["matched"] and (pending["status"] != 5 or row["slot"] >= pending["children"]):
                raise ValueError("named match outside observed snapshot")
            pending["named"] = row
        elif line.startswith("quest_transition "):
            row = fields(line, TRANSITION)
            if pending is None or row["sample"] != pending["sample"] or "transition" in pending or row["kind"] > 4:
                raise ValueError("orphan/duplicate/invalid transition row")
            pending["transition"] = row
        elif line.startswith("quest_sample_end "):
            row = fields(line, END)
            if pending is None or row["sample"] != pending["sample"] or row["budget_end"] != int(row["sample"] == sample_limit):
                raise ValueError("invalid sample end")
            if len(pending["objectives"]) != pending["children"]:
                raise ValueError("missing child")
            named = pending.get("named")
            if named_mode is not None and named_mode != (named is not None):
                raise ValueError("named observation row missing or configuration changed")
            named_mode = named is not None
            if named and named["matched"]:
                child = pending["objectives"][named["slot"]]
                if any(named[key] != child[key] for key in CHILD):
                    raise ValueError("named result differs from selected child")
                if any(child["name0"] == named["name0"] and child["name1"] == named["name1"]
                       for child in pending["objectives"][named["slot"] + 1:]):
                    raise ValueError("named result selected an older duplicate")
            change = pending.get("transition")
            if transition_mode is not None and transition_mode != (change is not None):
                raise ValueError("transition row missing or configuration changed")
            transition_mode = change is not None
            if change:
                if named is None:
                    raise ValueError("transition without configured named query")
                kind = change["kind"]
                if kind and (not named["matched"] or named["state"] > 2 or pending["event"] != 3 or pending["state"] != 0):
                    raise ValueError("transition/baseline outside active observation")
                if kind < 3 and any(change[key] for key in TRANSITION - {"sample", "kind"}):
                    raise ValueError("non-event retained transition payload")
                if kind >= 2:
                    previous = samples[-1] if samples else None
                    old = previous.get("named", {}) if previous else {}
                    identity = lambda frame: [(c["slot"], c["text_id"], c["name0"], c["name1"])
                                              for c in frame["objectives"]]
                    if (not previous or previous["event"] != 3 or previous["status"] != 5 or
                            previous["state"] != 0 or not old.get("matched") or
                            old["slot"] != named["slot"] or not 0 < pending["ms"] - previous["ms"] <= 1000 or
                            previous["key"] != pending["key"] or previous["kind"] != pending["kind"] or
                            identity(previous) != identity(pending)):
                        raise ValueError("transition crosses visible continuity break")
                    if kind == 2 and old["state"] != named["state"]:
                        raise ValueError("unchanged result changed raw state")
                    if kind >= 3 and (old["state"] != 0 or change["from_state"] != 0 or
                            change["to_state"] != kind - 2 or named["state"] != kind - 2 or
                            change["slot"] != named["slot"] or change["before_ms"] != previous["ms"] or
                            change["after_ms"] != pending["ms"]):
                        raise ValueError("transition differs from adjacent observations")
            samples.append(pending)
            pending = None
        elif line.startswith(ROW_PREFIXES):
            raise ValueError("malformed diagnostic row")
    if pending is not None:
        raise ValueError("truncated final sample")
    return {
        "schema": 1,
        "identity_verified": False,
        "proves_script_ready": False,
        "complete_samples": len(samples),
        "observed_samples": sum(row["status"] == 5 for row in samples),
        "sample_limit": sample_limit,
        "budget_exhausted": len(samples) == sample_limit,
        "named_samples": sum("named" in row for row in samples),
        "matched_named_samples": sum(row.get("named", {}).get("matched", 0) for row in samples),
        "candidate_terminal_transitions": sum(row.get("transition", {}).get("kind", 0) >= 3 for row in samples),
        "samples": samples,
    }


def audit_stream(source):
    """Scan bounded complete input; retain only bounded quest evidence in RAM.

    Unrelated telemetry can grow during a long session after quest capture ends.
    Known malformed row prefixes must survive filtering so audit still refuses
    them. Every source line is UTF-8 validated; the hash covers ALL scanned bytes.
    EOF/hash are a read-time record, not atomic-file or physical-world proof.
    """
    selected = []
    source_bytes = quest_bytes = 0
    digest = hashlib.sha256()
    while True:
        raw = source.readline(MAX_LINE_BYTES + 1)
        if not raw:
            break
        if len(raw) > MAX_LINE_BYTES:
            raise ValueError("private log line exceeds budget")
        source_bytes += len(raw)
        if source_bytes > MAX_SCAN_BYTES:
            raise ValueError("private source scan exceeds budget")
        digest.update(raw)
        line = raw.decode("utf-8-sig" if source_bytes == len(raw) else "utf-8")
        if line.startswith(ROW_PREFIXES):
            quest_bytes += len(raw)
            if quest_bytes > MAX_BYTES:
                raise ValueError("private quest evidence exceeds budget")
            selected.append(line)
    report = audit("".join(selected))
    report.update(source_bytes=source_bytes, quest_bytes=quest_bytes,
                  source_sha256=digest.hexdigest(), source_scan_complete=True)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--output", required=True, type=Path, help="Private report path; never upload raw candidates")
    args = parser.parse_args()
    try:
        with args.log.open("rb") as source:
            report = audit_stream(source)
    except (OSError, ValueError, UnicodeError) as error:
        parser.error(str(error))
    # Exclusive creation keeps an earlier report intact on accidental reuse.
    with args.output.open("x", encoding="utf-8") as destination:
        json.dump(report, destination, indent=2)
    print(json.dumps({key: value for key, value in report.items() if key != "samples"}))


if __name__ == "__main__":
    main()
