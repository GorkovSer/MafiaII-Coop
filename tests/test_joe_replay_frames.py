"""Synthetic snapshots using pinned FNV-1 goal identifiers. No private log."""
import io
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
try:
    from joe_replay_frames import extract
finally:
    sys.path.pop(0)


def frame(n):
    ids = (251010001, 251010037, 251010002, 251010003, 251010032, 251010003)
    words = ((2772642289, 322605919), (2772643566, 322606687),
             (2772642290, 322605919), (2772642291, 322605919),
             (2772643563, 322606687), (2772642291, 322605919))
    ms = 300000 + n * 500
    done = int(n == 3)
    before, after, slot = (ms - 500, ms, 5) if done else (0, 0, 0)
    rows = [
        f"quest_observation sample={n} ms={ms} event=3 thread=91122 status=5 key=2 kind=12 state=0 children=6 identity_verified=0",
        f"quest_named sample={n} matched=1 slot=5 text_id=251010003 state={done} name0={words[5][0]} name1={words[5][1]}",
        f"quest_transition sample={n} kind={n} before_ms={before} after_ms={after} slot={slot} from_state=0 to_state={done}",
    ]
    rows += [f"quest_child sample={n} slot={i} text_id={value} state={1 if i < 5 else done} name0={words[i][0]} name1={words[i][1]}"
             for i, value in enumerate(ids)]
    rows.append(f"quest_sample_end sample={n} budget_end=0")
    return "\n".join(rows) + "\n"


class JoeFrameTests(unittest.TestCase):
    def setUp(self):
        self.trace = frame(1) + frame(2) + frame(3)

    def test_emit_only_normalized_snapshots(self):
        body = extract(io.BytesIO(("unrelated telemetry\n" + self.trace).encode()))
        rows = [row.split() for row in body.splitlines()]
        self.assertEqual([len(row) for row in rows], [35, 35, 35])
        self.assertEqual([row[0] for row in rows], ["100", "600", "1100"])
        self.assertEqual([row[-3] for row in rows], ["0", "0", "1"])
        self.assertNotIn("91122", body)
        self.assertNotIn("300500", body)
        self.assertNotIn("telemetry", body)

    def test_no_partial_or_ambiguous_replay(self):
        for text in (frame(1) + frame(2), self.trace + "quest_observation invalid\n",
                     self.trace.replace("key=2", "key=1"),
                     self.trace.replace("251010032", "251010037"),
                     self.trace.replace("2772643563", "2772643564"),
                     self.trace.replace("slot=3 text_id=251010003 state=1", "slot=3 text_id=251010003 state=0"),
                     self.trace.replace("sample=2 kind=2", "sample=2 kind=1"),
                     self.trace.replace("identity_verified=0", "identity_verified=1", 1)):
            with self.subTest(text=text[-50:]), self.assertRaises(ValueError):
                extract(io.BytesIO(text.encode()))


if __name__ == "__main__":
    unittest.main()
