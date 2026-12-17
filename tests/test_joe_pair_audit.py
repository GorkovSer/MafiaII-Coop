"""No game files, real process IDs, clocks, saves or captured observations."""
import io
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
try:
    from joe_pair_audit import Episode, ORDER, compare, timeline
finally:
    sys.path.pop(0)
from test_joe_attempt_audit import frame, with_context


def net(name, tick, thread=78):
    return f"network={name} thread={thread} sent=0 received=0 ms={tick} utc_ms=1\n"


def event(name):
    return f"observer={name} value=1 thread=91122 detail=0\n"


def trace(role):
    return (net("listening" if role == "host" else "connecting", 299990, 77)
            + net("worker_started", 299991)
            + net("ready_" + role, 300000) + net("remote_active", 300001)
            + "".join(map(event, ORDER)) + with_context(frame(1) + frame(2) + frame(3))
            + event("game_done") + net("stopped", 303000))


def parse(text, role="guest"):
    return timeline(io.BytesIO(text.encode()), role)


class JoePairTests(unittest.TestCase):
    def setUp(self):
        self.host = parse(trace("host"), "host")
        self.text = trace("guest")

    def test_consistent_logs_are_not_shared_authority(self):
        result = compare(self.host, parse(self.text))
        self.assertEqual(result["paired"], 1)
        self.assertEqual(result["both_active"], 1)
        self.assertEqual(result["differing"], 0)
        self.assertEqual(result["first_guest_delay_ms"], 1050)
        for key in ("world", "host_attempt", "goal_instance", "engine_apply"):
            self.assertIs(result[key + "_verified"], False)
        for private in ("91122", "301000", "guid", "slot", "xyz"):
            self.assertNotIn(private, str(result))
        closed = self.text.replace(event("game_done"), net("host_closed", 302000) + event("game_done"))
        self.assertTrue(compare(self.host, parse(closed))["host_closed_notice"])

    def test_reject_role_owner_lifecycle_clock_truncation(self):
        for text in (trace("host"), self.text[:-1], self.text.replace(event("game_done"), ""),
                     self.text.replace("thread=78", "thread=77", 1),
                     self.text.replace("thread=91122", "thread=123", 1),
                     self.text.replace("ms=300001", "ms=299999"),
                     self.text.replace("ms=301000 event=3 thread=", "ms=300999 event=3 thread="),
                     self.text + net("stopped", 303001),
                     self.text.replace(event("game_init"), 2 * event("game_init")),
                     self.text.replace("epoch=1", "epoch=2"),
                     self.text.replace("load_starts=1", "load_starts=2"),
                     self.text.replace("network=worker_started", "network=unknown")):
            with self.subTest(text=text[:52]), self.assertRaises(ValueError):
                parse(text)

    def test_benign_worker_events_leave_the_incumbent_pair_unchanged(self):
        host = trace("host")
        boundary = "quest_observation sample=2"
        extra = net("foreign_peer_refused", 300551) + net("reject_busy", 300552)
        host = host.replace(boundary, extra + boundary)
        opening = net("ready_guest", 300000)
        guest = self.text.replace(opening, net("pre_ready_state_ignored", 299999) + opening)
        expected = compare(self.host, parse(self.text))
        self.assertEqual(compare(parse(host, "host"), parse(guest)), expected)

    def test_dropped_pre_welcome_state_is_not_readiness(self):
        ready = net("ready_guest", 300000)
        ignored = net("pre_ready_state_ignored", 300000)
        # A timed-out connection may try again; only the actual WELCOME counts.
        retry = (net("timeout", 299995) + net("retry_wait", 299996)
                 + net("retry_connecting", 299997) + ignored + ready)
        self.assertEqual(compare(self.host, parse(self.text.replace(ready, retry)))["paired"], 1)
        for bad in (self.text.replace(ready, ignored),
                    self.text.replace(ready, net("retry_wait", 299996) + ignored + ready),
                    self.text.replace(ready, ready + ignored),
                    self.text.replace(ready, ignored.replace("thread=78", "thread=77") + ready)):
            with self.subTest(bad=bad[:70]), self.assertRaises(ValueError):
                parse(bad)

    def test_third_peer_or_refusal_cannot_admit_or_resurrect_a_pair(self):
        host = trace("host")
        ready = net("ready_host", 300000)
        for name in ("foreign_peer_refused", "reject_busy"):
            noise = net(name, 300000)
            for role, bad in (("host", host.replace(ready, noise)),
                              ("host", host.replace(ready, noise + ready)),
                              ("guest", self.text.replace(net("ready_guest", 300000),
                                                         net("ready_guest", 300000) + noise)),
                              ("host", host.replace(net("remote_active", 300001),
                                                    net("disconnected", 300000) + noise)),
                              ("host", host.replace(ready, ready + net("reject_wire", 300000)))):
                with self.subTest(role=role, name=name), self.assertRaises(ValueError):
                    parse(bad, role)

    def test_never_bridge_context_loss_pause_peer_or_old_slot(self):
        mark = "quest_observation sample=2"
        for text in (self.text.replace("guid=12", "guid=9", 1),
                     self.text.replace("player_control", "unobserved", 1),
                     self.text.replace("mission_part=1", "mission_part=3", 1),
                     self.text.replace("ms=300550", "ms=301000", 1),
                     self.text.replace("model_valid=1", "model_valid=0", 1),
                     self.text.replace("native_lock_query=0", "native_lock_query=1", 1),
                     self.text.replace("2772643563", "2772643564", 1),
                     self.text.replace(mark, event("game_paused") + event("game_unpaused") + mark),
                     self.text.replace(mark, event("game_paused") + mark),
                     self.text.replace(mark, net("remote_inactive", 300570)
                                       + net("remote_active", 300580) + mark),
                     self.text.replace(mark, net("disconnected", 300570)
                                       + net("ready_guest", 300580) + net("remote_active", 300590) + mark)):
            with self.subTest(text=text[:52]), self.assertRaises(ValueError):
                compare(self.host, parse(text))

    def test_stale_and_interrupted_frames_do_not_form_pairs(self):
        for second in ((1501, 1551, 1, 1, 7), (1000, 1500, 1, 1, 7), (999, 998, 1, 1, 7),
                       (1000, 1020, 2, 1, 7), (1000, 1020, 1, 2, 7), (1000, 1020, 1, 1, 8)):
            e = Episode(1, active=True)
            e.feed(500, 550, 1, 1, 7, 0, False)
            e.feed(*second, 0, True)
            self.assertEqual(e.rows, [])
        e = Episode(1, active=True)
        e.feed(500, 550, 1, 1, 7, 0, False)
        e.interrupt()
        e.feed(1000, 1050, 1, 1, 7, 0, True)
        self.assertEqual(e.rows, [])

    def test_unique_handshake_and_one_to_one_frames(self):
        guest = parse(self.text)
        for host in (self.host * 2, [Episode(298999, rows=self.host[0].rows)],
                     [Episode(300000, rows=[(301251, 301261, 0)])]):
            with self.assertRaises(ValueError):
                compare(host, guest)
        one = Episode(300000, rows=[(300750, 300800, 1), (301250, 301310, 0)])
        report = compare([Episode(290000), one], guest)
        self.assertEqual((report["connection"], report["paired"], report["differing"]), (2, 1, 1))
        self.assertEqual(report["both_active"], 0)


if __name__ == "__main__":
    unittest.main()
