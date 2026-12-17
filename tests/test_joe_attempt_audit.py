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


def follow_frame(n, garage=False, baseline=False):
    text = (frame(3).replace("sample=3 ", f"sample={n} ")
            .replace("ms=301500 event=", f"ms={300000+n*500} event="))
    text = text.replace("kind=3 before_ms=301000 after_ms=301500 slot=5 from_state=0 to_state=1",
                        f"kind={1 if baseline else 2} before_ms=0 after_ms=0 slot=0 from_state=0 to_state=0")
    if garage:
        text = text.replace("children=6 ", "children=7 ").replace(
            "quest_sample_end ",
            f"quest_child sample={n} slot=6 text_id=251010034 state=0 name0=2772643565 name1=322606687\n"
            "quest_sample_end ")
    return text


def with_context(text):
    rows = []
    garage = False
    for row in text.splitlines():
        rows.append(row)
        if row.startswith("quest_observation "):
            garage = "children=7 " in row
        if row.startswith("quest_sample_end "):
            index = int(row.split()[1].split("=")[1])
            tick = 300000 + index * 500
            lock = int(index >= 3 and not garage)
            xyz = "0.00000,0.00000,0.00000"
            rows.append(f"script_progress ms={tick} event=3 epoch=1 load_starts=1 load_phase=2 initialized=1 "
                        "loaded=1 paused=0 status=5 world_verified=0 checkpoint_verified=0 mission_number=2 mission_part=1")
            rows.append(f"player_control status=3 mode={10*lock} native_lock_query={lock} ownership_verified=0")
            rows.append(f"player_sample ms={tick+50} epoch=1 guid=12 xyz={xyz} model_valid=1 model={xyz} "
                        "heading_valid=1 heading=0.000000")
    return "\n".join(rows) + "\n"


def route(text):
    return audit(io.BytesIO(with_context(text).encode()), followup=True)


class FollowupTests(unittest.TestCase):
    def setUp(self):
        self.begin = START + frame(1) + frame(2) + phase(8) + frame(3)
        self.cut = follow_frame(4)
        self.garage = follow_frame(5, True, True) + follow_frame(6, True)

    def test_delayed_activation_only_after_complete_coverage(self):
        report, rows = route(self.begin + self.cut + self.garage + STOP)
        self.assertTrue(report["restore_covered_garage"])
        self.assertEqual(report["garage_delay_ms"], 1000)
        self.assertEqual([len(s.split()) for s in rows.splitlines()], [1, 35, 35, 35, 35, 40, 40])
        self.assertNotIn("91122", rows)
        report, rows = route(self.begin + self.cut + STOP + self.garage)
        self.assertTrue(report["garage_active_candidate"])
        self.assertFalse(report["restore_covered_garage"])
        self.assertIsNone(rows)
        self.assertFalse(report["world_verified"])

    def test_context_required_on_every_sample(self):
        trace = with_context(self.begin + self.cut + self.garage + STOP)
        for bad in (trace.replace("mission_part=1", "mission_part=2", 1),
                    trace.replace("guid=12", "guid=15", 1),
                    trace.replace("epoch=1", "epoch=2", 2),
                    trace.replace("model_valid=1", "model_valid=0", 1),
                    trace.replace("load_starts=1", "load_starts=2", 1),
                    trace.replace("mode=10 native_lock_query=1", "mode=0 native_lock_query=0"),
                    trace.replace("mode=0 native_lock_query=0", "mode=10 native_lock_query=1"),
                    trace.replace("player_control", "missing", 1),
                    trace.replace("ms=301550", "ms=301450")):
            with self.subTest(bad=bad[:50]), self.assertRaises(ValueError):
                audit(io.BytesIO(bad.encode()), followup=True)

    def test_no_cross_attempt_or_unstable_append(self):
        for bad in (self.garage.replace("251010034", "251010032"),
                    self.garage.replace("name0=2772643565", "name0=2772643566"),
                    self.garage.replace("slot=6 text_id=251010034 state=0", "slot=6 text_id=251010034 state=1"),
                    self.garage.replace("thread=91122", "thread=1"), follow_frame(5, True, True),
                    self.garage.replace("ms=303000 ", "ms=304000 "),
                    "observer=game_paused value=1 thread=91122 detail=0\n" + self.garage,
                    "observer=mission_close value=1 thread=91122 detail=0\n" + self.garage,
                    follow_frame(5, True, True) + follow_frame(6)):
            with self.subTest(bad=bad[:100]), self.assertRaises(ValueError):
                route(self.begin + self.cut + bad + STOP)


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
