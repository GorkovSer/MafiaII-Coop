"""Synthetic selection/coherence cases; not loaded-world acceptance."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from save_selection_audit import ROOT, MAX_RECORDS, inspect_continue_selection


def words(*values):
    return struct.pack('<' + 'I' * len(values), *values)


def fixture(rows=((1, 2), (100, 3), (2000, 10))):
    pointers = [0x3000 + index * 16 for index in range(len(rows))]
    memory = {ROOT: words(0x1000), 0x100c: words(0x2000, 0x2000 + len(rows)*4),
              0x2000: words(*pointers)}
    memory.update({pointer + 8: words(*row) for pointer, row in zip(pointers, rows)})
    return memory


def inspect(memory, transform=None):
    calls = []
    def read(address, size):
        calls.append((address, size))
        raw = memory.get(address)
        return transform(address, size, raw, calls) if transform else raw
    return inspect_continue_selection(read), calls


class SelectionTests(unittest.TestCase):
    def assert_refused(self, result):
        self.assertIsNone(result['selected_save_id'])
        self.assertIsNone(result['selected_rank_word'])
        self.assertIsNone(result['entries'])
        self.assertEqual(result['ids'], [])
        for key in ('loaded_world_verified', 'checkpoint_verified', 'attempt_verified'):
            self.assertFalse(result[key])

    def test_native_category_boundaries(self):
        for save_id in (0, 1, 2, 32, 99, 100, 1999, 2000, 0x80000000, 0xffffffff):
            result, _ = inspect(fixture(((save_id, 7),)))
            allowed = save_id == 1 or 100 <= save_id <= 1999
            self.assertEqual(result['selected_save_id'], save_id if allowed else None)
            self.assertFalse(result['loaded_world_verified'])

    def test_rank_is_unsigned_strict_and_tie_keeps_first(self):
        cases = [(((1, 0), (100, 0)), None, None),
                 (((1, 5), (100, 5)), 1, 5),
                 (((100, 5), (1, 5)), 100, 5),
                 (((1, 0x7fffffff), (100, 0x80000000)), 100, 0x80000000),
                 (((1, 0xffffffff), (100, 10)), 1, 0xffffffff)]
        for rows, expected, rank in cases:
            result, _ = inspect(fixture(rows))
            self.assertEqual(result['selected_save_id'], expected)
            self.assertEqual(result['selected_rank_word'], rank)

    def test_catalogue_membership_does_not_mean_selected_or_loaded(self):
        result, _ = inspect(fixture())
        self.assertEqual(result['ids'], [1, 100, 2000])
        self.assertEqual(result['selected_save_id'], 100)
        self.assertFalse(result['checkpoint_verified'])
        self.assertFalse(result['attempt_verified'])

    def test_empty_vector_closes_owner_bracket_without_null_read(self):
        for pointer in (0, 0x2000):
            result, calls = inspect({ROOT: words(0x1000), 0x100c: words(pointer, pointer)})
            self.assertEqual(result['status'], 'no_selection')
            self.assertEqual(result['entries'], 0)
            self.assertEqual(calls, [(ROOT, 4), (0x100c, 8), (0x100c, 8), (ROOT, 4)])

    def test_maximum_budget_and_duplicate_record_pointer(self):
        rows = tuple((100, 3) for _ in range(MAX_RECORDS))
        result, calls = inspect(fixture(rows))
        self.assertEqual(result['entries'], MAX_RECORDS)
        self.assertLessEqual(len(calls), 2 * MAX_RECORDS + 6)
        self.assertLessEqual(sum(size for _, size in calls), 6200)
        memory = fixture(((1, 3), (100, 4)))
        memory[0x2000] = words(0x3000, 0x3000)
        result, calls = inspect(memory)
        self.assertEqual(result['ids'], [1, 1])
        self.assertEqual(calls.count((0x3008, 8)), 2)

    def test_invalid_roots_vectors_and_budget_do_not_touch_records(self):
        cases = [(ROOT, words(0)), (ROOT, words(1)), (ROOT, words(0xfffffff0)),
                 (0x100c, words(0, 4)), (0x100c, words(0x2001, 0x2005)),
                 (0x100c, words(0x2004, 0x2000)),
                 (0x100c, words(0x2000, 0x2000 + 4*(MAX_RECORDS+1)))]
        for address, raw in cases:
            memory = fixture(); memory[address] = raw
            result, calls = inspect(memory)
            self.assert_refused(result)
            self.assertFalse(any(at >= 0x3000 and at < 0x4000 for at, _ in calls))

    def test_invalid_record_pointer_refuses_whole_observation(self):
        for pointer in (0, 1, 0xfffffffc, 0xfffffff4):
            memory = fixture(); memory[0x2000] = words(0x3000, pointer, 0x3020)
            result, _ = inspect(memory)
            self.assertEqual(result['status'], 'invalid_record')
            self.assert_refused(result)

    def test_every_short_or_missing_read_clears_partial_selection(self):
        _, calls = inspect(fixture())
        for target in range(len(calls)):
            for missing in (False, True):
                def short(address, size, raw, observed):
                    return (None if missing else raw[:-1]) if len(observed)-1 == target else raw
                result, _ = inspect(fixture(), short)
                self.assert_refused(result)

    def test_closing_mutations_in_root_header_vector_and_every_record(self):
        memory = fixture()
        for target in memory:
            def changed(address, size, raw, calls):
                if address == target and sum(at == target for at, _ in calls) > 1:
                    return bytes([raw[0] ^ 1]) + raw[1:]
                return raw
            result, _ = inspect(memory, changed)
            self.assertEqual(result['status'], 'changed')
            self.assert_refused(result)

    def test_refusal_is_not_cached_after_an_earlier_success(self):
        memory = fixture()
        self.assertEqual(inspect(memory)[0]['selected_save_id'], 100)
        del memory[0x3018]
        self.assert_refused(inspect(memory)[0])


if __name__ == '__main__':
    unittest.main()
