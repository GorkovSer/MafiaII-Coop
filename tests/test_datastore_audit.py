"""Synthetic memory only; no Mafia API or checkpoint identity acceptance."""
from pathlib import Path
import struct
import sys
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from datastore_audit import inspect_datastore, GLOBAL, CALLBACK_TABLE


class Memory:
    def __init__(self, names=('missionNumber', 'goalCounter'), numbers=(2., 7.)):
        self.manager = 0x10000
        self.pool = b''
        self.records = b''
        for name, value in zip(names, numbers):
            self.records += struct.pack('<IfHH', len(self.pool), value, 2, 1)
            self.pool += name.encode('ascii') + b'\0'
        self.words = {GLOBAL: self.manager, self.manager+0x25c0: CALLBACK_TABLE,
                      self.manager+0x4b4: len(names), self.manager+0x24b8: len(self.pool)}
        self.reads = 0
        self.mutate = None

    def u32(self, at):
        return self.words.get(at)

    def read(self, at, size):
        self.reads += 1
        if self.mutate:
            self.mutate(self, self.reads)
        values = {self.manager+4: self.records, self.manager+0x4b8: self.pool}
        raw = values.get(at)
        return raw if raw is not None and len(raw) == size else None

    def inspect(self):
        return inspect_datastore(self.u32, self.read)


class DataStoreTests(unittest.TestCase):
    def test_named_numbers_are_candidates_only(self):
        result = Memory().inspect()
        self.assertEqual(result['status'], 'observed_variable_candidates')
        self.assertEqual([x['name'] for x in result['variables']], ['missionNumber', 'goalCounter'])
        self.assertEqual([x['number_candidate'] for x in result['variables']], [2., 7.])
        self.assertFalse(result['identity_verified'])
        self.assertFalse(result['checkpoint_mapping_verified'])

    def test_duplicate_names_and_order_survive(self):
        result = Memory(('counter', 'counter')).inspect()
        self.assertEqual([x['index'] for x in result['variables']], [0, 1])
        self.assertEqual(len(result['variables']), 2)

    def test_missing_or_unknown_manager_never_reads_table(self):
        for value, status in ((None, 'unavailable'), (1, 'invalid_manager'),
                              (0xfffffffc, 'invalid_manager')):
            memory = Memory()
            memory.words[GLOBAL] = value
            result = memory.inspect()
            self.assertEqual(result['status'], status)
            self.assertEqual(memory.reads, 0)
        memory = Memory()
        memory.words[memory.manager+0x25c0] = 1
        self.assertEqual(memory.inspect()['status'], 'unknown_callback')
        self.assertEqual(memory.reads, 0)

    def test_bounds_reject_before_table_read(self):
        for offset, value in ((0x4b4, 101), (0x24b8, 8193)):
            memory = Memory()
            memory.words[memory.manager+offset] = value
            self.assertEqual(memory.inspect()['status'], 'invalid_bounds')
            self.assertEqual(memory.reads, 0)

    def test_truncated_table_has_no_partial_variables(self):
        memory = Memory()
        memory.records = memory.records[:-1]
        result = memory.inspect()
        self.assertEqual(result['status'], 'unavailable')
        self.assertEqual(result['variables'], [])

    def test_invalid_offset_and_termination_are_closed(self):
        memory = Memory()
        memory.records = struct.pack('<I', 8192) + memory.records[4:]
        self.assertEqual(memory.inspect()['status'], 'invalid_name_offset')
        memory = Memory()
        memory.pool = b'x' * len(memory.pool)
        result = memory.inspect()
        self.assertEqual(result['status'], 'invalid_name')
        self.assertEqual(result['variables'], [])

    def test_name_budget_and_encoding(self):
        self.assertEqual(Memory(('x'*128,), (1.,)).inspect()['status'], 'observed_variable_candidates')
        self.assertEqual(Memory(('x'*129,), (1.,)).inspect()['status'], 'invalid_name')
        memory = Memory()
        memory.pool = b'\xff' + memory.pool[1:]
        self.assertEqual(memory.inspect()['status'], 'unsupported_name_encoding')

    def test_nonfinite_number_and_unknown_kind(self):
        memory = Memory(numbers=(float('nan'), 1.))
        self.assertEqual(memory.inspect()['status'], 'invalid_number')
        memory = Memory()
        memory.records = memory.records[:8] + struct.pack('<H', 5) + memory.records[10:]
        result = memory.inspect()
        self.assertEqual(result['status'], 'observed_variable_candidates')
        self.assertNotIn('number_candidate', result['variables'][0])

    def test_empty_table_does_not_read_zero_bytes(self):
        memory = Memory((), ())
        result = memory.inspect()
        self.assertEqual(result['variables'], [])
        self.assertEqual(result['status'], 'observed_variable_candidates')
        self.assertEqual(memory.reads, 0)

    def test_reread_detects_table_pool_and_owner_changes(self):
        for target in ('records', 'pool', 'owner', 'count', 'callback', 'length'):
            memory = Memory()
            def mutate(m, index):
                if index != 3:
                    return
                if target == 'records':
                    m.records = m.records[:4] + struct.pack('<f', 99.) + m.records[8:]
                elif target == 'pool':
                    m.pool = b'X' + m.pool[1:]
                else:
                    offset = {'owner': None, 'count': 0x4b4, 'callback': 0x25c0, 'length': 0x24b8}[target]
                    at = GLOBAL if offset is None else m.manager+offset
                    m.words[at] += 4
            memory.mutate = mutate
            result = memory.inspect()
            # A change after initial metadata checks must be detected even if
            # it occurs during the final table read.
            self.assertEqual(result['status'], 'changed', target)
            self.assertEqual(result['variables'], [])


if __name__ == '__main__':
    unittest.main()
