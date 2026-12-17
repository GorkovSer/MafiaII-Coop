"""Emit three audited owner snapshots for the isolated --joe-frames UDP fixture.

No timestamp, thread, file identity, player identifier or mission authority is
exported. Only intra-group time differences and the complete six-child records
are retained. stdout is for the local fixture, not a network sender.
"""
from pathlib import Path
import argparse

from quest_event_audit import audit_stream


def extract(source):
    return extract_samples(audit_stream(source)["samples"])


def name_words(text_id):
    # Pinned ten-digit names have a leading zero and take the FNV-1 path.
    value = 0xcbf29ce484222325
    for byte in f"{text_id:010d}".encode("ascii"):
        value = ((value * 0x100000001b3) & 0xffffffffffffffff) ^ byte
    return value & 0xffffffff, value >> 32


def extract_samples(samples):
    terminals = [i for i, row in enumerate(samples)
                 if row.get("transition", {}).get("kind", 0) >= 3]
    if len(terminals) != 1 or terminals[0] < 2:
        raise ValueError("expected exactly one terminal with an active predecessor")
    hit = terminals[0]
    frames = samples[hit - 2:hit + 1]
    ids = [251010001, 251010037, 251010002, 251010003, 251010032, 251010003]
    result = []
    for i, row in enumerate(frames):
        named = row["named"]
        children = row["objectives"]
        if (row["event"] != 3 or row["status"] != 5 or row["key"] != 2 or
                row["kind"] != 12 or row["state"] or row["children"] != 6 or
                not named["matched"] or named["slot"] != 5 or
                row["transition"]["kind"] not in ((1, 2), (2,), (3,))[i] or
                [c["text_id"] for c in children] != ids or
                any((c["name0"], c["name1"]) != name_words(c["text_id"]) for c in children) or
                [c["state"] for c in children] != [1] * 5 + [int(i == 2)]):
            raise ValueError("not the stable Joe control scene and selected transition")
        words = [100 + row["ms"] - frames[0]["ms"], row["key"], row["kind"],
                 row["state"], row["children"]]
        for child in children:
            words.extend(child[key] for key in ("slot", "text_id", "state", "name0", "name1"))
        result.append(" ".join(map(str, words)))
    return "\n".join(result)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("private_log", type=Path)
    args = parser.parse_args()
    with args.private_log.open("rb") as private_log:
        print(extract(private_log))
