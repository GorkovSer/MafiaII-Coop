"""Synthetic torn/unavailable memory checks, not loaded-world acceptance."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from story_audit import inspect_load_chain


class LoadChainTests(unittest.TestCase):
    def setUp(self):
        self.interface, self.main = 0x1cc395c, 0x1cc3958
        self.words = {self.interface: 0x1974668,
                      self.main + 0x10: 0x3000, self.main + 0x14: 0x3000}
        self.bodies = {}
        self.reads = []
        self.body(0x3000, 0x197343c, 12)

    def body(self, address, table, size, state=None):
        raw = bytearray(size)
        struct.pack_into('<I', raw, 0, table)
        if size >= 12:
            struct.pack_into('<I', raw, 8, 0xffffffff)  # opaque, never an ID
        if state is not None:
            struct.pack_into('<I', raw, 0x14, state)
        self.bodies[address] = bytes(raw)

    def read(self, address, size):
        self.reads.append((address, size))
        raw = self.bodies.get(address)
        return raw[:size] if raw is not None and len(raw) >= size else None

    def audit(self, words=None, read=None):
        return inspect_load_chain(words or self.words.get, read or self.read)

    def refused(self, result, status):
        self.assertEqual(result['status'], status)
        self.assertIsNone(result['current'])
        self.assertIsNone(result['pending'])
        self.assertFalse(result['loaded_world_verified'])

    def test_classifies_only_audited_layouts_without_exposing_payload(self):
        for table, size, kind, state in (
                (0x197343c, 12, 'load_request', None),
                (0x1973464, 12, 'followup_select', None),
                (0x1973444, 16, 'save_writer', None),
                (0x1974084, 32, 'service_wait_a', 0),
                (0x19740bc, 24, 'service_wait_b', 2),
                (0x197345c, 4, 'cleanup', None)):
            with self.subTest(kind=kind):
                self.body(0x3000, table, size, state)
                result = self.audit()
                self.assertEqual(result, dict(status='observed_chain', loaded_world_verified=False,
                    current=dict(kind=kind, local_state=state), pending=dict(kind=kind, local_state=state)))

    def test_different_current_and_pending_are_both_captured(self):
        self.words[self.main + 0x14] = 0x4000
        self.body(0x4000, 0x19740bc, 24, 2)
        result = self.audit()
        self.assertEqual(result['current']['kind'], 'load_request')
        self.assertEqual(result['pending']['kind'], 'service_wait_b')
        self.assertLessEqual(len(self.reads), 6)
        self.assertFalse(result['loaded_world_verified'])

    def test_same_pointer_is_captured_once(self):
        self.audit()
        self.assertEqual(self.reads, [(0x3000, 4), (0x3000, 12), (0x3000, 12)])

    def test_no_operation_and_each_local_state_never_establish_readiness(self):
        self.words[self.main + 0x10] = self.words[self.main + 0x14] = 0
        self.refused(self.audit(), 'no_operation')
        self.assertEqual(self.reads, [])
        self.words[self.main + 0x10] = self.words[self.main + 0x14] = 0x3000
        for state in range(4):
            self.body(0x3000, 0x19740bc, 24, state)
            result = self.audit()
            self.assertEqual(result['pending']['local_state'], state)
            self.assertFalse(result['loaded_world_verified'])
        self.body(0x3000, 0x19740bc, 24, 4)
        self.refused(self.audit(), 'unknown_local_state')

    def test_unknown_interface_missing_header_and_invalid_pointer(self):
        for address in self.words:
            words = dict(self.words)
            del words[address]
            self.refused(self.audit(words.get), 'unavailable')
        self.words[self.interface] = 1
        self.refused(self.audit(), 'unknown_interface')
        self.words[self.interface] = 0x1974668
        for pointer in (-4, 0x3001, 0xffffffe4, 0xfffffffc, 0x100000000):
            self.words[self.main + 0x14] = pointer
            self.refused(self.audit(), 'invalid_operation')

    def test_unknown_pending_does_not_leak_current_or_read_its_body(self):
        self.words[self.main + 0x14] = 0x4000
        self.bodies[0x4000] = struct.pack('<I', 1) + b'x' * 28
        self.refused(self.audit(), 'unknown_operation')
        self.assertEqual([size for address, size in self.reads if address == 0x4000], [4])

    def test_short_table_or_body_and_disappearing_body(self):
        for raw in (b'', b'xx', struct.pack('<I', 0x197343c), b''):
            self.bodies[0x3000] = raw
            self.refused(self.audit(), 'unavailable')
        self.body(0x3000, 0x197343c, 12)
        calls = 0
        def disappear(address, size):
            nonlocal calls
            calls += 1
            return self.read(address, size) if calls < 3 else None
        self.refused(self.audit(read=disappear), 'changed')

    def test_table_change_between_probe_and_body(self):
        def mutate(address, size):
            raw = self.read(address, size)
            if size == 4:
                self.body(0x3000, 0x1973464, 12)
            return raw
        self.refused(self.audit(read=mutate), 'changed')

    def test_mutation_of_every_owner_field_including_no_operation(self):
        for empty in (False, True):
            for address in tuple(self.words):
                with self.subTest(empty=empty, address=address):
                    words = dict(self.words)
                    if empty:
                        words[self.main + 0x10] = words[self.main + 0x14] = 0
                    counts = {}
                    def changed(at):
                        counts[at] = counts.get(at, 0) + 1
                        return words[at] if at != address or counts[at] == 1 else words[at] ^ 4
                    self.refused(self.audit(words=changed), 'changed')

    def test_body_change_at_final_reread(self):
        def mutate(address, size):
            raw = self.read(address, size)
            if len(self.reads) == 2:
                self.bodies[address] = raw[:-1] + bytes([raw[-1] ^ 1])
            return raw
        self.refused(self.audit(read=mutate), 'changed')


if __name__ == '__main__':
    unittest.main()
