import io
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
try:
    from joe_attempt_audit import audit
finally:
    sys.path.pop(0)
from test_joe_replay_frames import frame


def phase(number):
    return (f"attempt_trace local=1 phase={number} mode=2 "
            "world_verified=0 checkpoint_verified=0\n")


START = ("save_load_hook enabled=1 limit=8\nrestore_hook enabled=1 limit=8 point=chain\n" +
         phase(1) +
         "restore_request sequence=1 entered_ms=200 returned_ms=202 thread=91122 id=17 mode=2 "
         "operation_present=1 owner_match=1 world_verified=0 checkpoint_verified=0\n"
         "save_load_call sequence=1 ms=203 thread=91122 id=17 result=0 owner_match=1 "
         "world_verified=0 checkpoint_verified=0\n" +
         phase(2) + phase(3) + phase(4) +
         "observer=load_started value=1 thread=91122 detail=0\n" + phase(5) +
         "observer=load_finished value=1 thread=91122 detail=0\n" + phase(6) +
         "restore_call sequence=2 entered_ms=204 returned_ms=213 thread=91122 id=17 "
         "result=1 owner_match=1 world_verified=0 checkpoint_verified=0\n" + phase(7))
STOP = ("save_load_stop requested=1\nsave_load_hook restored=1 captured=1\n"
        "restore_stop requested=1\nrestore_hook restored=1 captured=2\n")


def run(text):
    return audit(io.BytesIO(text.encode()))


class AttemptTests(unittest.TestCase):
    def setUp(self):
        self.frames = frame(1) + frame(2) + frame(3)
        self.log = START + self.frames + phase(8) + STOP

    def test_one_local_completion_no_authority(self):
        noise = ("y" * 1200 + "\n") * 1000
        for text in (noise + self.log, START + frame(1) + frame(2) + phase(8) + frame(3) + STOP):
            report, rows = run(text)
            self.assertEqual(len(rows.splitlines()), 3)
            self.assertTrue(report["same_window_candidate"])
            self.assertEqual(report["loads"], [{"mode": 2, "active": True, "done": True, "failed": False}])
            for name in ("world_verified", "host_attempt_verified", "engine_apply_verified"):
                self.assertFalse(report[name])
            self.assertNotIn("91122", str(report))

    def test_active_only_does_not_supply_completion_frames(self):
        report, rows = run(START + frame(1) + frame(2) + STOP)
        self.assertIsNone(rows)
        self.assertFalse(report["same_window_candidate"])

    def test_mixed_or_incomplete_lifetimes_refuse(self):
        pause = "observer=game_paused value=1 thread=91122 detail=0\n"
        for bad in (self.frames, START + self.frames + STOP, START + phase(8) + self.frames + STOP,
                    START + frame(1) + pause + frame(2) + frame(3) + phase(8) + STOP,
                    START + frame(1) + phase(6) + phase(7) + frame(2) + frame(3) + phase(8) + STOP,
                    self.log.replace("ms=203", "ms=205"),
                    self.log.replace("id=17 mode=2", "id=18 mode=2"),
                    self.log.replace("id=17 mode=2", "id=17 mode=1"),
                    self.log.replace("operation_present=1", "operation_present=0"),
                    self.log.replace("thread=91122 id=17 result=1", "thread=1 id=17 result=1"),
                    self.log.replace("returned_ms=213", "returned_ms=302000"),
                    self.log.replace("save_load_call", "truncated"), self.log + "restore_unknown\n",
                    self.log.replace("result=1 owner_match", "result=0 owner_match"),
                    self.log + "z" * 4097, self.log.replace("captured=2", "captured=1")):
            with self.subTest(text=bad[:130]), self.assertRaises(ValueError):
                run(bad)


if __name__ == "__main__":
    unittest.main()
