"""Validate complete private quest event samples; never derive mission authority."""
import argparse
import json
from pathlib import Path

MAX_BYTES = 8 * 1024 * 1024
HEADER = {"sample", "ms", "event", "thread", "status", "key", "kind", "state", "children", "identity_verified"}
CHILD = {"sample", "slot", "text_id", "state", "name0", "name1"}
END = {"sample", "budget_end"}
NAMED = {"sample", "matched", "slot", "text_id", "state", "name0", "name1"}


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
        if value > (2**64 - 1 if key == "ms" else 2**32 - 1):
            raise ValueError("diagnostic integer overflow")
    return result


def audit(text):
    if len(text.encode("utf-8")) > MAX_BYTES:
        raise ValueError("private log exceeds budget")
    samples = []
    pending = None
    owner = None
    named_mode = None
    for line in text.splitlines():
        if line.startswith("quest_observation "):
            row = fields(line, HEADER)
            if pending is not None or row["sample"] != len(samples) + 1 or row["sample"] > 240:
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
        elif line.startswith("quest_sample_end "):
            row = fields(line, END)
            if pending is None or row["sample"] != pending["sample"] or row["budget_end"] != int(row["sample"] == 240):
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
            samples.append(pending)
            pending = None
        elif line.startswith(("quest_observation", "quest_child", "quest_named", "quest_sample_end")):
            raise ValueError("malformed diagnostic row")
    if pending is not None:
        raise ValueError("truncated final sample")
    return {
        "schema": 1,
        "identity_verified": False,
        "proves_script_ready": False,
        "complete_samples": len(samples),
        "observed_samples": sum(row["status"] == 5 for row in samples),
        "budget_exhausted": len(samples) == 240,
        "named_samples": sum("named" in row for row in samples),
        "matched_named_samples": sum(row.get("named", {}).get("matched", 0) for row in samples),
        "samples": samples,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--output", required=True, type=Path, help="Private report path; never upload raw candidates")
    args = parser.parse_args()
    with args.log.open("rb") as source:
        data = source.read(MAX_BYTES + 1)
    if len(data) > MAX_BYTES:
        parser.error("private log exceeds budget")
    try:
        report = audit(data.decode("utf-8-sig"))
    except (ValueError, UnicodeError) as error:
        parser.error(str(error))
    # Exclusive creation keeps an earlier report intact on accidental reuse.
    with args.output.open("x", encoding="utf-8") as destination:
        json.dump(report, destination, indent=2)
    print(json.dumps({key: value for key, value in report.items() if key != "samples"}))


if __name__ == "__main__":
    main()
