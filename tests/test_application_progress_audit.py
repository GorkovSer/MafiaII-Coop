"""Synthetic cache coherence; matching values never establish world readiness."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from application_progress_audit import ROOT, TABLE, SAVE_TABLE, inspect_application_progress


def words(*values):
    return struct.pack('<' + 'I' * len(values), *values)


def fixture():
    return {ROOT: words(0x1000), 0x1000: words(TABLE), 0x1094: words(SAVE_TABLE),
            0x10b8: words(2, 1)}


def inspect(memory, transform=None):
    calls = []
    def read(address, size):
        calls.append((address, size))
        raw = memory.get(address)
        return transform(address, size, raw, calls) if transform else raw
    return inspect_application_progress(read), calls


class CacheTests(unittest.TestCase):
    def refuse(self, result):
        self.assertIsNone(result['mission_number'])
        self.assertIsNone(result['mission_part'])
        for field in ('loaded_world_verified', 'checkpoint_verified',
                      'attempt_verified', 'restore_execution_verified'):
            self.assertFalse(result[field])

    def test_observed_cache_is_never_restore_or_world_proof(self):
        result, calls = inspect(fixture())
        self.assertEqual(result['status'], 'observed_cache')
        self.assertEqual((result['mission_number'], result['mission_part']), (2, 1))
        self.assertEqual(len(calls), 8)
        self.assertEqual(sum(size for _, size in calls), 40)
        for field in ('loaded_world_verified', 'checkpoint_verified',
                      'attempt_verified', 'restore_execution_verified'):
            self.assertFalse(result[field])

    def test_native_uninitialized_sentinel_is_distinct_from_progress(self):
        memory = fixture(); memory[0x10b8] = words(0xffffffff, 0xffffffff)
        result, _ = inspect(memory)
        self.assertEqual(result['status'], 'uninitialized_cache')
        self.refuse(result)

    def test_invalid_owner_refused_before_object_reads(self):
        for pointer in (0, 1, 0xffffff44, 0xfffffffc):
            result, calls = inspect({ROOT: words(pointer)})
            self.assertEqual(result['status'], 'invalid_owner')
            self.assertEqual(calls, [(ROOT, 4)])
            self.refuse(result)

    def test_both_constructor_tables_required_before_payload(self):
        for address in (0x1000, 0x1094):
            memory = fixture(); memory[address] = words(1)
            result, calls = inspect(memory)
            self.assertEqual(result['status'], 'unknown_owner')
            self.assertNotIn((0x10b8, 8), calls)
            self.refuse(result)

    def test_signed_sentinel_partial_and_large_values_remain_unclassified(self):
        for pair in ((0xffffffff, 1), (1, 0xffffffff), (0x80000000, 2),
                     (65536, 0), (0, 65536)):
            memory = fixture(); memory[0x10b8] = words(*pair)
            result, _ = inspect(memory)
            self.assertEqual(result['status'], 'unclassified_cache')
            self.refuse(result)
        for pair in ((0, 0), (65535, 65535)):
            memory = fixture(); memory[0x10b8] = words(*pair)
            self.assertEqual(inspect(memory)[0]['status'], 'observed_cache')

    def test_every_short_and_missing_read_discards_values(self):
        _, calls = inspect(fixture())
        for index in range(len(calls)):
            for missing in (False, True):
                def short(address, size, raw, observed):
                    return (None if missing else raw[:-1]) if len(observed)-1 == index else raw
                self.refuse(inspect(fixture(), short)[0])

    def test_every_closing_mutation_discards_values(self):
        for target in fixture():
            def changed(address, size, raw, calls):
                if address == target and sum(at == target for at, _ in calls) > 1:
                    return bytes([raw[0] ^ 1]) + raw[1:]
                return raw
            result, _ = inspect(fixture(), changed)
            self.assertEqual(result['status'], 'changed')
            self.refuse(result)

    def test_failure_does_not_reuse_previous_success(self):
        memory = fixture()
        self.assertEqual(inspect(memory)[0]['mission_number'], 2)
        del memory[0x10b8]
        self.refuse(inspect(memory)[0])


if __name__ == '__main__':
    unittest.main()
