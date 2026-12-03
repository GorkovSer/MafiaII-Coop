"""Bounded offline GSAV envelope evidence; never loaded-checkpoint authority."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

# Diagnostic budget, not an engine capacity or a limit on supported campaigns.
MAX_BYTES = 16 * 1024 * 1024
MIN_PREFIX = 44  # magic/version, opaque32-byte name, candidate ID


def signed_djb2(data):
    """Pinned 0x1871fe0: seed5381, multiply33, SIGN-extended byte, wrap32."""
    value = 5381
    for byte in data:
        value = (value * 33 + (byte if byte < 128 else byte - 256)) & 0xffffffff
    return value


def audit(data):
    if len(data) > MAX_BYTES:
        raise ValueError('save envelope exceeds diagnostic budget')
    if len(data) < MIN_PREFIX + 8:
        raise ValueError('truncated save envelope prefix/footer')
    if data[:4] != b'GSAV':
        raise ValueError('not a GSAV envelope')
    version = struct.unpack_from('<I', data, 4)[0]
    if version not in (24, 25):
        raise ValueError('unsupported GSAV version')
    if struct.unpack_from('<I', data, len(data) - 4)[0] != 4:
        raise ValueError('unsupported checksum extent')
    payload = memoryview(data)[:-8]
    checksum = struct.unpack_from('<I', data, len(data) - 8)[0]
    if signed_djb2(payload) != checksum:
        raise ValueError('GSAV envelope checksum mismatch')
    return dict(schema=1, bytes=len(data), payload_bytes=len(payload), version=version,
                candidate_save_id=struct.unpack_from('<I', data, 40)[0],
                checksum='signed-byte DJB2-32', envelope_verified=True,
                full_format_verified=False, loaded_world_verified=False,
                file_sha256=hashlib.sha256(data).hexdigest(),
                payload_sha256=hashlib.sha256(payload).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('save', type=Path)
    parser.add_argument('--output', required=True, type=Path,
                        help='New private report file; do not publish saves/reports')
    args = parser.parse_args()
    try:
        with args.save.open('rb') as source:
            report = audit(source.read(MAX_BYTES + 1))
        # Exclusive creation preserves earlier reports, including the source.
        with args.output.open('x', encoding='utf-8') as output:
            json.dump(report, output, indent=2)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(json.dumps({key: report[key] for key in (
        'schema', 'bytes', 'payload_bytes', 'version', 'envelope_verified',
        'full_format_verified', 'loaded_world_verified')}))


if __name__ == '__main__':
    main()
