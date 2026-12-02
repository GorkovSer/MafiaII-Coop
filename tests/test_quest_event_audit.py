import importlib.util
from pathlib import Path
import unittest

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
