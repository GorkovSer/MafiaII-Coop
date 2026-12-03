"""Synthetic memory coherence/bounds checks; no loaded-input identity proof."""
from pathlib import Path
import struct
import sys
import unittest
import hashlib
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import save_stream_audit as stream


class StreamTests(unittest.TestCase):
    def setUp(self):
        self.words = {0x1ac0c44: 0x1000, 0x1ac0c48: 0x2000, 0x1ac0c50: 0x3000}
        self.blocks = {0x2000: struct.pack('<II', 0x190c70c, 0x1020),
                       0x3000: struct.pack('<II', 0x190c6b4, 0x1020)}
        self.shape()
        self.reads = []

    def shape(self, table=0x192dde0, data=0x4000, word=1, bit=3, capacity=4096):
        self.blocks[0x1020] = struct.pack('<5I', table, data, word, bit, capacity) + b'\0' * 12

    def read(self, address, size):
        self.reads.append((address, size))
        raw = self.blocks.get(address)
        return raw if raw is not None and len(raw) == size else None

    def audit(self, words=None, read=None, hash_prefix=False):
        return stream.inspect_save_stream(words or self.words.get, read or self.read, hash_prefix)

    def refusal(self, result, status):
        self.assertEqual(result['status'], status)
        for field in ('capacity_bits', 'cursor_bits', 'buffer_present',
                      'consumed_prefix_bytes', 'consumed_prefix_sha256'):
            self.assertIsNone(result[field])
        self.assertFalse(result['payload_extent_verified'])
        self.assertFalse(result['loaded_world_verified'])

    def test_capacity_is_distinct_from_cursor_and_no_payload_read(self):
        result = self.audit()
        self.assertEqual(result['capacity_bits'], 4096)
        self.assertEqual(result['cursor_bits'], 35)
        self.assertTrue(result['buffer_present'])
        self.assertFalse(result['payload_extent_verified'])
        self.assertFalse(result['loaded_world_verified'])
        self.assertEqual(len(self.reads), 6)
        self.assertEqual(sum(size for _, size in self.reads), 96)
        self.assertNotIn(0x4000, [address for address, _ in self.reads])

    def test_explicit_prefix_hashes_only_consumed_rounded_bytes(self):
        data = b'\x00\x80\xff\x01\x02'
        self.blocks[0x4000] = data
        result = self.audit(hash_prefix=True)
        self.assertEqual(result['status'], 'observed_prefix')
        self.assertEqual(result['consumed_prefix_bytes'], 5)
        self.assertEqual(result['consumed_prefix_sha256'], hashlib.sha256(data).hexdigest())
        self.assertEqual([size for address, size in self.reads if address == 0x4000], [5, 5])
        self.assertFalse(result['payload_extent_verified'])
        self.assertFalse(result['loaded_world_verified'])

    def test_prefix_refuses_short_changing_or_over_budget_input(self):
        self.blocks[0x4000] = b'1234'
        self.refusal(self.audit(hash_prefix=True), 'unavailable')
        self.blocks[0x4000] = b'12345'
        with mock.patch.object(stream, 'MAX_PREFIX_BYTES', 4):
            self.refusal(self.audit(hash_prefix=True), 'prefix_over_budget')
        count = 0
        def changed(address, size):
            nonlocal count
            raw = self.read(address, size)
            if address == 0x4000:
                count += 1
                if count > 1:
                    return b'12346'
            return raw
        self.refusal(self.audit(read=changed, hash_prefix=True), 'changed')
        self.shape(data=0xfffffffc)
        self.refusal(self.audit(hash_prefix=True), 'invalid_shape')

    def test_empty_cursor_never_hashes_an_empty_input_as_a_save(self):
        self.shape(word=0, bit=0)
        result = self.audit(hash_prefix=True)
        self.assertEqual(result['status'], 'observed_stream')
        self.assertIsNone(result['consumed_prefix_sha256'])
        self.assertNotIn(0x4000, [address for address, _ in self.reads])

    def test_initial_empty_and_at_capacity_remain_unverified(self):
        for params in (dict(data=0, word=0, bit=0, capacity=0),
                       dict(word=128, bit=0, capacity=4096)):
            self.shape(**params)
            result = self.audit()
            self.assertEqual(result['status'], 'observed_stream')
            self.assertFalse(result['payload_extent_verified'])
            self.assertFalse(result['loaded_world_verified'])

    def test_invalid_bit_cursor_overflow_and_capacity(self):
        for params in (dict(bit=32), dict(word=0xffffffff), dict(word=129),
                       dict(data=0), dict(data=0x4001),
                       dict(capacity=stream.MAX_CAPACITY_BITS+1)):
            self.shape(**params)
            with self.subTest(params=params):
                self.refusal(self.audit(), 'invalid_shape')
        self.shape(capacity=4096)
        with mock.patch.object(stream, 'MAX_CAPACITY_BITS', 4095):
            self.refusal(self.audit(), 'invalid_shape')

    def test_missing_and_invalid_roots(self):
        for address in self.words:
            for bad, status in ((None, 'unavailable'), (0, 'unavailable'),
                                (-4, 'invalid_roots'), (0x1001, 'invalid_roots'),
                                (0xfffffffc, 'invalid_roots')):
                words = dict(self.words)
                words[address] = bad
                with self.subTest(address=address, bad=bad):
                    self.refusal(self.audit(words=words.get), status)

    def test_aliased_or_overlapping_owners_refuse_before_object_reads(self):
        for address, value in ((0x1ac0c48, 0x1020), (0x1ac0c48, 0x103c),
                               (0x1ac0c48, 0x1000), (0x1ac0c48, 0x3000),
                               (0x1ac0c50, 0x2004)):
            words = dict(self.words)
            words[address] = value
            self.reads.clear()
            self.refusal(self.audit(words=words.get), 'invalid_roots')
            self.assertEqual(self.reads, [])

    def test_short_headers_unknown_bindings_and_unknown_stream(self):
        for address in tuple(self.blocks):
            original = self.blocks[address]
            self.blocks[address] = original[:-1]
            self.refusal(self.audit(), 'unavailable')
            self.blocks[address] = original
        for address, table in ((0x2000, 0x190c70c), (0x3000, 0x190c6b4)):
            original = self.blocks[address]
            for raw in (struct.pack('<II', 1, 0x1020), struct.pack('<II', table, 0x1040)):
                self.blocks[address] = raw
                self.refusal(self.audit(), 'unknown_binding')
            self.blocks[address] = original
        self.shape(table=1)
        self.refusal(self.audit(), 'unknown_stream')

    def test_every_root_change_is_rejected(self):
        for address in self.words:
            counts = {}
            def changed(at):
                counts[at] = counts.get(at, 0)+1
                return self.words[at] if at != address or counts[at] == 1 else self.words[at]+4
            with self.subTest(address=address):
                self.refusal(self.audit(words=changed), 'changed')

    def test_every_header_change_or_disappearance_is_rejected(self):
        for address in self.blocks:
            for disappear in (False, True):
                counts = {}
                def changed(at, size):
                    counts[at] = counts.get(at, 0)+1
                    raw = self.read(at, size)
                    if at == address and counts[at] > 1:
                        return None if disappear else raw[:-1] + bytes([raw[-1] ^ 1])
                    return raw
                with self.subTest(address=address, disappear=disappear):
                    self.refusal(self.audit(read=changed), 'changed')


if __name__ == '__main__':
    unittest.main()
