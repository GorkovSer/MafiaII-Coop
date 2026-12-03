"""Independent synthetic envelopes only; no game data or loaded-world claims."""
from pathlib import Path
import hashlib
import json
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import audit_save_envelope as envelope


def seal(payload):
    # Independent signed-byte accumulation over mathematical integers.
    value = 5381
    for byte in struct.unpack(f'{len(payload)}b', payload):
        value = (33 * value + byte) % (1 << 32)
    return payload + struct.pack('<II', value, 4)


def fixture(version=24, candidate=1):
    return seal(b'GSAV' + struct.pack('<I', version) + b'\0' * 32 +
                struct.pack('<I', candidate) + bytes(range(256)))


class EnvelopeTests(unittest.TestCase):
    def test_signed_vectors_and_wrapping(self):
        self.assertEqual(envelope.signed_djb2(b''), 5381)
        self.assertEqual(envelope.signed_djb2(b'\x80'), 177445)
        self.assertEqual(envelope.signed_djb2(b'\xff'), 177572)
        data = fixture()
        self.assertEqual(envelope.signed_djb2(data[:-8]), struct.unpack_from('<I', data, len(data)-8)[0])

    def test_supported_versions_and_exact_payload_fingerprints(self):
        for version in (24, 25):
            data = fixture(version, 200)
            result = envelope.audit(data)
            self.assertEqual(result['version'], version)
            self.assertEqual(result['candidate_save_id'], 200)
            self.assertEqual(result['file_sha256'], hashlib.sha256(data).hexdigest())
            self.assertEqual(result['payload_sha256'], hashlib.sha256(data[:-8]).hexdigest())
            self.assertTrue(result['envelope_verified'])
            self.assertFalse(result['full_format_verified'])
            self.assertFalse(result['loaded_world_verified'])

    def test_short_wrong_magic_version_and_footer(self):
        for data in (b'', b'GSAV', fixture()[:51], b'X' + fixture()[1:],
                     fixture(23), fixture(26), fixture()[:-4] + struct.pack('<I', 0),
                     fixture()[:-4] + struct.pack('<I', 8), fixture() + b'x'):
            with self.subTest(size=len(data)), self.assertRaises(ValueError):
                envelope.audit(data)

    def test_tampered_payload_and_checksum_are_refused(self):
        data = fixture()
        for index in (8, 40, 44, len(data)-9, len(data)-8, len(data)-5):
            damaged = bytearray(data)
            damaged[index] ^= 1
            with self.subTest(index=index), self.assertRaises(ValueError):
                envelope.audit(damaged)

    def test_recomputed_checksum_is_not_authentication_or_inner_format(self):
        payload = bytearray(fixture()[:-8])
        payload[44:] = b'x' * (len(payload)-44)
        result = envelope.audit(seal(payload))
        self.assertTrue(result['envelope_verified'])
        self.assertFalse(result['full_format_verified'])
        self.assertFalse(result['loaded_world_verified'])
        self.assertNotEqual(result['payload_sha256'], envelope.audit(fixture())['payload_sha256'])

    def test_diagnostic_size_limit_including_exact_boundary(self):
        data = fixture()
        with mock.patch.object(envelope, 'MAX_BYTES', len(data)):
            self.assertTrue(envelope.audit(data)['envelope_verified'])
        with mock.patch.object(envelope, 'MAX_BYTES', len(data)-1):
            with self.assertRaises(ValueError):
                envelope.audit(data)

    def test_cli_keeps_candidates_private_and_never_overwrites(self):
        script = Path(envelope.__file__)
        with tempfile.TemporaryDirectory() as directory:
            source, output = Path(directory)/'save.dat', Path(directory)/'report.json'
            source.write_bytes(fixture(candidate=0xffffffff))
            def run(target=output):
                return subprocess.run([sys.executable, '-B', str(script), str(source), '--output', str(target)],
                    capture_output=True, text=True, timeout=10)
            first = run()
            self.assertEqual(first.returncode, 0, first.stderr)
            public = json.loads(first.stdout)
            self.assertNotIn('candidate_save_id', public)
            self.assertNotIn('payload_sha256', public)
            report = output.read_bytes()
            self.assertEqual(json.loads(report)['candidate_save_id'], 0xffffffff)
            self.assertNotEqual(run().returncode, 0)
            self.assertEqual(output.read_bytes(), report)
            original = source.read_bytes()
            self.assertNotEqual(run(source).returncode, 0)
            self.assertEqual(source.read_bytes(), original)
            source.write_bytes(b'GSAV')
            absent = Path(directory)/'absent.json'
            self.assertNotEqual(run(absent).returncode, 0)
            self.assertFalse(absent.exists())


if __name__ == '__main__':
    unittest.main()
