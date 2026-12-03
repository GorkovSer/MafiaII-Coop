"""Synthetic graphs only; no real quest or lifetime identity acceptance."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'scripts'))
from save_record_audit import inspect_data_records, MAX_RECORDS


def words(*values):
    return struct.pack('<'+'I'*len(values), *values)


def fixture():
    return {0x1034: words(0, 0x2000, 2),
            0x2000: words(0x2100, 0x2100, 0x2120, 0, 0)+b'\0\1\0\0',
            0x2100: words(0x2000, 0x2000, 0x2120, 17, 0x3000)+b'\0'*4,
            0x2120: words(0x2000, 0x2100, 0x2000, 18, 0x3100)+b'\0'*4,
            0x301c: words(1, 6), 0x3008: words(0xdeadbee0),
            0x311c: words(2, 3), 0x3108: words(5, 6),
            0x3044: words(0), 0x3144: words(0x2000)}


def inspect(memory):
    calls = []
    def take(at, size):
        calls.append((at, size))
        value = memory.get(at)
        if value is None or len(value) != size:
            raise ValueError('unavailable')
        return value
    return inspect_data_records(take, 0x1000), calls


class RecordTests(unittest.TestCase):
    def test_type6_link_is_not_dereferenced_or_promoted(self):
        result, calls = inspect(fixture())
        self.assertEqual(result['count'], 2)
        self.assertEqual(result['records'][0]['objective_candidate'], 0xdeadbee0)
        self.assertNotIn((0xdeadbee0, 4), calls)
        self.assertNotIn('objective_candidate', result['records'][1])
        self.assertFalse(result['records'][0]['writer_excludes_record_candidate'])
        self.assertTrue(result['records'][1]['writer_excludes_record_candidate'])
        self.assertIn((0x3108, 8), calls)
        for key in ('traversal_is_serialized_order', 'key_semantics_verified',
                    'objective_identity_verified', 'loaded_world_verified'):
            self.assertFalse(result[key])
        memory = fixture();memory[0x3008] = words(0)
        self.assertEqual(inspect(memory)[0]['records'][0]['objective_candidate'], 0)

    def test_unknown_types_remain_opaque(self):
        memory = fixture();memory[0x301c] = words(0xffffffff, 0xffffffff)
        del memory[0x3008]
        result, calls = inspect(memory)
        self.assertEqual(result['records'][0]['type_candidate'], 0xffffffff)
        self.assertNotIn((0x3008, 4), calls)

    def test_supported_scalar_payloads_keep_raw_words_and_bytes(self):
        cases = [(2, 0x3008, b'\xff\x80\x12\x34',
                  {'flag8_candidate': 255, 'flag9_candidate': 128}),
                 (7, 0x3008, b'\x81\x12\x34\x56', {'flag8_candidate': 129}),
                 (3, 0x3008, words(0xffffffff, 0x80000000),
                  {'words8_candidate': [0xffffffff, 0x80000000]}),
                 (5, 0x3010, words(0x7fc00000)+b'\x80\xaa\xbb\xcc',
                  {'word10_candidate': 0x7fc00000, 'flag14_candidate': 128})]
        for type_, at, payload, expected in cases:
            memory = fixture();memory[0x301c] = words(1, type_);memory[at] = payload
            row = inspect(memory)[0]['records'][0]
            for key, value in expected.items():self.assertEqual(row[key], value)
            short = dict(memory);short[at] = payload[:-1]
            with self.assertRaisesRegex(ValueError, 'unavailable'):inspect(short)

    def test_tree_count_parent_cycle_or_duplicate_record_refused(self):
        cases = [(0x1034, words(0, 0x2000, 3)),
                 (0x1034, words(0, 0x2000, 1)),
                 (0x2120, words(0x2000, 0, 0x2000, 18, 0x3100)+b'\0'*4),
                 (0x2120, words(0x2100, 0x2100, 0x2000, 18, 0x3100)+b'\0'*4),
                 (0x2120, words(0x2000, 0x2100, 0x2000, 18, 0x3000)+b'\0'*4),
                 (0x2000, fixture()[0x2000][:21]+b'\0\0\0')]
        for at, value in cases:
            memory = fixture();memory[at] = value
            with self.assertRaisesRegex(ValueError, 'invalid_data_record_tree'):
                inspect(memory)

    def test_opaque_node_words_are_not_required_unique_or_exposed_as_keys(self):
        memory = fixture()
        for at in (0x2100, 0x2120):
            body = bytearray(memory[at]);struct.pack_into('<I', body, 12, 0)
            memory[at] = bytes(body)
        result, _ = inspect(memory)
        self.assertEqual(result['count'], 2)
        self.assertTrue(all('key_candidate' not in row for row in result['records']))

    def test_budget_precedes_tree_access(self):
        memory = {0x1034: words(0, 0, MAX_RECORDS+1)}
        with self.assertRaisesRegex(ValueError, 'data_records_budget'):
            inspect(memory)

    def test_invalid_entry_is_rejected_before_field_access(self):
        for pointer in (0, 1, 0xfffffff0):
            memory = fixture()
            memory[0x2100] = words(0x2000, 0x2000, 0x2120, 17, pointer)+b'\0'*4
            with self.assertRaisesRegex(ValueError, 'invalid_data_record_address'):
                inspect(memory)

    def test_every_short_read_propagates_failure(self):
        _, calls = inspect(fixture())
        for at, _ in calls:
            memory = fixture();memory[at] = memory[at][:-1]
            with self.assertRaisesRegex(ValueError, 'unavailable'):
                inspect(memory)

    def test_empty_tree_requires_consistent_sentinel(self):
        memory = {0x1034: words(0, 0x2000, 0),
                  0x2000: words(0x2000, 0x2000, 0x2000, 0, 0)+b'\0\1\0\0'}
        self.assertEqual(inspect(memory)[0]['records'], [])
        memory[0x2000] = fixture()[0x2000]
        with self.assertRaisesRegex(ValueError, 'invalid_data_record_tree'):
            inspect(memory)


if __name__ == '__main__':
    unittest.main()
