import importlib.util
import hashlib
import io
from pathlib import Path
import unittest
from unittest import mock

spec = importlib.util.spec_from_file_location("quest_event_audit", Path(__file__).parents[1] / "scripts/quest_event_audit.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def sample(n=1, ms=1000, status=5, children=2, thread=7):
    header = (f"quest_observation sample={n} ms={ms} event=3 thread={thread} status={status} "
              f"key=2 kind={12 if status == 5 else 0} state=0 children={children} identity_verified=0\n")
    return header + "".join(f"quest_child sample={n} slot={i} text_id=42 state={1 if i == 0 else 0} name0=1 name1=2\n"
                            for i in range(children)) + f"quest_sample_end sample={n} budget_end={int(n == 240)}\n"


class AuditTests(unittest.TestCase):
    def reject(self, text):
        with self.assertRaises(ValueError):
            module.audit(text)

    def test_stream_accepts_long_unrelated_telemetry_with_full_source_hash(self):
        data = (b"x" * 1023 + b"\n") * (module.MAX_BYTES // 1024 + 1) + sample().encode()
        with self.assertRaises(ValueError):
            module.audit(data.decode())  # Reproduces the old whole-input refusal.
        report = module.audit_stream(io.BytesIO(data))
        self.assertEqual(report["complete_samples"], 1)
        self.assertEqual(report["source_bytes"], len(data))
        self.assertEqual(report["quest_bytes"], len(sample().encode()))
        self.assertEqual(report["source_sha256"], hashlib.sha256(data).hexdigest())
        self.assertTrue(report["source_scan_complete"])

    def test_stream_source_and_selected_evidence_have_separate_limits(self):
        with mock.patch.object(module, "MAX_SCAN_BYTES", 64):
            with self.assertRaisesRegex(ValueError, "source scan"):
                module.audit_stream(io.BytesIO((b"noise\n") * 20))
        with mock.patch.object(module, "MAX_BYTES", 64):
            with self.assertRaisesRegex(ValueError, "quest evidence"):
                module.audit_stream(io.BytesIO(sample().encode()))

    def test_stream_refuses_overlong_lines_even_outside_quest_evidence(self):
        with self.assertRaisesRegex(ValueError, "line exceeds"):
            module.audit_stream(io.BytesIO(b"x" * (module.MAX_LINE_BYTES + 1)))
        data = b"x" * (module.MAX_LINE_BYTES - 1) + b"\n" + sample().encode()
        self.assertEqual(module.audit_stream(io.BytesIO(data))["complete_samples"], 1)

    def test_stream_preserves_malformed_rows_and_rejects_invalid_source_encoding(self):
        for text in (sample().replace("quest_child ", "quest_child\t"),
                     sample().replace("quest_sample_end", "quest_transition bad=1\nquest_sample_end")):
            with self.assertRaises(ValueError):
                module.audit_stream(io.BytesIO(text.encode()))
        with self.assertRaises(UnicodeError):
            module.audit_stream(io.BytesIO(b"unrelated \xff\n" + sample().encode()))

    def test_stream_bom_and_empty_input_do_not_invent_evidence(self):
        data = b"\xef\xbb\xbf" + sample().encode()
        report = module.audit_stream(io.BytesIO(data))
        self.assertEqual(report["source_sha256"], hashlib.sha256(data).hexdigest())
        self.assertEqual(report["complete_samples"], 1)
        self.assertEqual(module.audit_stream(io.BytesIO(b""))["complete_samples"], 0)

    def transition_sample(self, n=1, ms=1000, state=0, kind=1):
        text = sample(n, ms).replace("slot=1 text_id=42 state=0", f"slot=1 text_id=42 state={state}")
        named = f"quest_named sample={n} matched=1 slot=1 text_id=42 state={state} name0=1 name1=2\n"
        payload = f"before_ms={ms-500} after_ms={ms} slot=1 from_state=0 to_state={state}" if kind >= 3 else "before_ms=0 after_ms=0 slot=0 from_state=0 to_state=0"
        change = f"quest_transition sample={n} kind={kind} {payload}\n"
        return text.replace("quest_sample_end", named + change + "quest_sample_end")

    def test_candidate_completion_and_failure_follow_active(self):
        for state, kind in ((1, 3), (2, 4)):
            text = self.transition_sample() + self.transition_sample(2, 1500, state, kind)
            text += self.transition_sample(3, 2000, state, 2)
            self.assertEqual(module.audit(text)["candidate_terminal_transitions"], 1)

    def test_restored_terminal_is_only_baseline(self):
        self.assertEqual(module.audit(self.transition_sample(state=1))["candidate_terminal_transitions"], 0)
        self.reject(self.transition_sample(state=1, kind=3))

    def test_candidate_payload_and_continuity_must_match(self):
        good = self.transition_sample() + self.transition_sample(2, 1500, 1, 3)
        for broken in (good.replace("after_ms=1500", "after_ms=1501"),
                       good.replace("before_ms=1000", "before_ms=999"),
                       good.replace("from_state=0 to_state=1", "from_state=1 to_state=1"),
                       good.replace("kind=3 before_ms", "kind=4 before_ms"),
                       good.replace("kind=3 before_ms", "kind=2 before_ms"),
                       good.replace("sample=1 ms=1000 event=3", "sample=1 ms=1000 event=4"),
                       good.replace("sample=2 ms=1500", "sample=2 ms=2500"),
                       good.replace("sample=2 slot=0 text_id=42", "sample=2 slot=0 text_id=43")):
            self.reject(broken)

    def test_transition_group_orphans_duplicates_and_missing_rows(self):
        text = self.transition_sample()
        row = "quest_transition sample=1 kind=1 before_ms=0 after_ms=0 slot=0 from_state=0 to_state=0\n"
        for broken in (row + text, text.replace(row, row + row),
                       text + sample(2, 1500).replace("quest_sample_end", "quest_named sample=2 matched=0 slot=0 text_id=0 state=0 name0=0 name1=0\nquest_sample_end"),
                       text.replace(row, row.replace("kind=1", "kind=5")),
                       text.replace("quest_named sample=1 matched=1 slot=1 text_id=42 state=0 name0=1 name1=2\n", "")):
            self.reject(broken)

    def test_preserves_repeated_names_and_text(self):
        result = module.audit("unrelated evidence\n" + sample())
        self.assertEqual([x["state"] for x in result["samples"][0]["objectives"]], [1, 0])
        self.assertFalse(result["identity_verified"])

    def test_empty_does_not_claim_evidence(self):
        self.assertEqual(module.audit("")["complete_samples"], 0)

    def test_truncation_orphans_and_duplicates(self):
        for text in [sample().rsplit("quest_sample_end", 1)[0], sample().split("\n", 1)[1],
                     sample().replace("slot=1", "slot=0"), sample() + sample(),
                     sample().replace(" sample=1 ms", " sample=1 sample=1 ms")]:
            self.reject(text)

    def test_budget_and_unsigned_fields(self):
        for text in [sample(children=33), sample().replace("kind=12", "kind=256"),
                     sample().replace("text_id=42", "text_id=4294967296"),
                     sample().replace("ms=1000", "ms=18446744073709551616"),
                     sample().replace("state=1", "state=-1"), sample().replace("state=1", "state=١")]:
            self.reject(text)

    def test_failure_clears_candidates(self):
        self.assertEqual(module.audit(sample(status=0, children=0))["observed_samples"], 0)
        self.reject(sample(status=0))

    def test_thread_cadence_and_identity(self):
        for text in [sample() + sample(2, 1499), sample() + sample(2, 999),
                     sample() + sample(2, 1500, thread=8), sample(thread=0),
                     sample().replace("identity_verified=0", "identity_verified=1"),
                     sample().replace("event=3", "event=32")]:
            self.reject(text)

    def test_bounded_complete_run(self):
        text = "".join(sample(i, 500 * i) for i in range(1, 241))
        self.assertTrue(module.audit(text)["budget_exhausted"])
        self.reject(text + sample(241, 500 * 241))
        self.reject(text.replace("sample=240 budget_end=1", "sample=240 budget_end=0"))

    def test_explicit_small_and_maximum_budgets(self):
        for limit in (1, 2, 1200):
            rows = "".join(sample(i, 500 * i).replace(f"sample={i} budget_end={int(i == 240)}",
                                                    f"sample={i} budget_end={int(i == limit)}")
                           for i in range(1, limit + 1))
            text = f"quest_budget samples={limit} interval_ms=500\n" + rows
            report = module.audit(text)
            self.assertTrue(report["budget_exhausted"])
            self.assertEqual(report["sample_limit"], limit)
            self.reject(text + sample(limit + 1, 500 * (limit + 1)))

    def test_budget_configuration_is_early_unique_and_bounded(self):
        header = "quest_budget samples=2 interval_ms=500\n"
        for text in (header + header, sample() + header, header.replace("samples=2", "samples=0"),
                     header.replace("samples=2", "samples=1201"), header.replace("interval_ms=500", "interval_ms=1"),
                     header.replace("quest_budget ", "quest_budget\t"),
                     header + sample() + sample(2, 1500),
                     header.replace("samples=2", "samples=4294967296")):
            self.reject(text)

    def test_named_match_and_cleared_miss(self):
        matched = "quest_named sample=1 matched=1 slot=1 text_id=42 state=0 name0=1 name1=2\n"
        missed = "quest_named sample=1 matched=0 slot=0 text_id=0 state=0 name0=0 name1=0\n"
        for row in (matched, missed):
            result = module.audit(sample().replace("quest_sample_end", row + "quest_sample_end"))
            self.assertEqual(result["samples"][0]["named"]["matched"], int(row is matched))

    def test_named_rejects_inconsistent_or_orphan_results(self):
        row = "quest_named sample=1 matched=1 slot=1 text_id=42 state=0 name0=1 name1=2\n"
        for bad in (row.replace("slot=1", "slot=2"), row.replace("state=0", "state=1"),
                    row.replace("name0=1", "name0=9"), row.replace("matched=1", "matched=2"),
                    row.replace("matched=1", "matched=0"), row + row,
                    row.replace("sample=1", "sample=2"), row.replace("quest_named ", "quest_named\t")):
            self.reject(sample().replace("quest_sample_end", bad + "quest_sample_end"))
        self.reject(row + sample())
        self.reject(sample(status=0, children=0).replace("quest_sample_end", row + "quest_sample_end"))

    def test_named_refuses_older_duplicate_even_when_payload_matches(self):
        old = "quest_named sample=1 matched=1 slot=0 text_id=42 state=1 name0=1 name1=2\n"
        self.reject(sample().replace("quest_sample_end", old + "quest_sample_end"))

    def test_named_rows_are_all_or_none_for_one_configured_log(self):
        row = "quest_named sample=1 matched=0 slot=0 text_id=0 state=0 name0=0 name1=0\n"
        first = sample().replace("quest_sample_end", row + "quest_sample_end")
        self.reject(first + sample(2, 1500))
        second = sample(2, 1500).replace("quest_sample_end", row.replace("sample=1", "sample=2") + "quest_sample_end")
        self.reject(sample() + second)

    def test_extra_unknown_and_missing_fields(self):
        for text in [sample().replace("state=1", "state="), sample().replace("kind=12", "kind=12 extra=0"),
                     sample().replace("quest_child ", "quest_child\t"),
                     sample().replace("children=2", "children=1")]:
            self.reject(text)


if __name__ == "__main__":
    unittest.main()
