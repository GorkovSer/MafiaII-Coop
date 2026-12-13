"""Acceptance regressions only: no game, subprocess or socket is started."""
import importlib.util
from pathlib import Path
import subprocess
import unittest

REPO = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("mission_chaos", REPO / "scripts/test-mission-chaos.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

SUCCESS = ("PASS actual UDP: max_payload=596 objectives=32 revision=49 inbound_full=1 "
           "relay_path=1 exchange_bound_ms=15000 reconnected=1 stale_scope_refused=3 "
           "journal_preserved=1 atomic_batch=1 batch_rollback=1 offline_batch=1 retired_batch=1 fresh_baseline=1 superseded_resync=1 coalesced_burst=1 resolved_after_rejoin=1; synthetic scope only\n")
TRAFFIC = [{"dir": "c2s", "verdict": "fwd"}, {"dir": "s2c", "verdict": "fwd"}]
LOSS = TRAFFIC + [{"dir": "c2s", "verdict": "drop"}]


class AcceptanceTests(unittest.TestCase):
    def evaluate(self, packets, profile="bad_wifi", stdout=SUCCESS, fixture_exit=0,
                 relay_exit=0, forced_cleanup=False):
        report = module.evaluate_result(profile, 1003,
            subprocess.CompletedProcess([], fixture_exit, stdout=stdout),
            relay_exit, forced_cleanup, packets)
        self.assertFalse(report["gameplay_acceptance"])
        return report

    def test_bad_wifi_requires_loss(self):
        report = self.evaluate(TRAFFIC)
        self.assertFalse(report["recovery_pass"])
        self.assertTrue(report["fixture_pass"])
        self.assertEqual(report["status"], "inconclusive")
        self.assertEqual(report["reason"], "loss_not_observed")

    def test_empty_packet_evidence_refuses_both_profiles(self):
        for profile in ("lan", "bad_wifi"):
            with self.subTest(profile=profile):
                self.assertFalse(self.evaluate([], profile)["recovery_pass"])

    def test_control_records_are_not_traffic(self):
        self.assertFalse(self.evaluate([{"event": "start"}, {"event": "stop"}], "lan")["recovery_pass"])

    def test_one_way_and_drop_only_logs_refuse(self):
        for packets in ([LOSS[0], LOSS[2]], [{"dir": "c2s", "verdict": "drop"},
                                              {"dir": "s2c", "verdict": "drop"}]):
            self.assertFalse(self.evaluate(packets)["recovery_pass"])

    def test_lan_accepts_zero_loss(self):
        report = self.evaluate(TRAFFIC, "lan")
        self.assertTrue(report["recovery_pass"])
        self.assertEqual(report["dropped"], 0)

    def test_bad_wifi_accepts_observed_loss(self):
        report = self.evaluate(LOSS)
        self.assertTrue(report["recovery_pass"])
        self.assertEqual(report["packets_seen"], 3)
        self.assertEqual(report["dropped"], 1)

    def test_exit_and_cleanup_failures(self):
        for options in ({"fixture_exit": 1}, {"relay_exit": 1}, {"forced_cleanup": True}):
            with self.subTest(options=options):
                self.assertFalse(self.evaluate(LOSS, **options)["recovery_pass"])

    def test_missing_or_changed_scenario_markers_refuse(self):
        for old, new in (("max_payload=596", "max_payload=59"), ("objectives=32", "objectives=3"),
                         ("revision=49", "revision=4"), ("inbound_full=1", "inbound_full=0"),
                         ("relay_path=1", "relay_path=0"), ("exchange_bound_ms=15000", "exchange_bound_ms=5000"),
                         ("reconnected=1", "reconnected=0"), ("stale_scope_refused=3", "stale_scope_refused=2"),
                         ("journal_preserved=1", "journal_preserved=0"),
                         ("atomic_batch=1", "atomic_batch=0"), ("batch_rollback=1", "batch_rollback=0"),
                         ("offline_batch=1", "offline_batch=0"), ("retired_batch=1", "retired_batch=0"),
                         ("fresh_baseline=1", "fresh_baseline=0"), ("superseded_resync=1", "superseded_resync=0"),
                         ("coalesced_burst=1", "coalesced_burst=0"),
                         ("resolved_after_rejoin=1", "resolved_after_rejoin=0")):
            with self.subTest(marker=old):
                self.assertFalse(self.evaluate(LOSS, stdout=SUCCESS.replace(old, new))["recovery_pass"])

    def test_numeric_prefixes_and_duplicate_reports_refuse(self):
        for output in (SUCCESS.replace("reconnected=1", "reconnected=10"),
                       SUCCESS.replace("journal_preserved=1", "journal_preserved=10"), SUCCESS + SUCCESS):
            self.assertFalse(self.evaluate(LOSS, stdout=output)["recovery_pass"])

    def test_malformed_packet_evidence_refuses(self):
        for row in (None, [], {"verdict": "fwd"}, {"dir": "c2s", "verdict": "unknown"},
                    {"dir": "other", "verdict": "drop"}):
            with self.subTest(row=row):
                report = self.evaluate(LOSS + [row])
                self.assertFalse(report["recovery_pass"])
                self.assertEqual(report["status"], "failed")

    def test_unsupported_profile_refuses(self):
        with self.assertRaises(ValueError):
            self.evaluate(LOSS, "unknown")


if __name__ == "__main__":
    unittest.main()
