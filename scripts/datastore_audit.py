"""Bounded read-only named-variable candidates, never checkpoint authorization."""
import math
import struct

GLOBAL = 0x1abfe24
CALLBACK_OFFSET = 0x25c0
CALLBACK_TABLE = 0x190aa10
POOL_OFFSET = 0x4b8
POOL_LENGTH_OFFSET = 0x24b8
MAX_POOL = 8192
MAX_NAME = 128


def inspect_datastore(read_u32, read_bytes):
    result = dict(status='unavailable', identity_verified=False,
                  checkpoint_mapping_verified=False, variables=[])
    manager = read_u32(GLOBAL)
    if not manager:
        return result
    if manager & 3 or manager > 0xffffffff - CALLBACK_OFFSET - 4:
        result['status'] = 'invalid_manager'
        return result
    callback = read_u32(manager + CALLBACK_OFFSET)
    if callback != CALLBACK_TABLE:
        result['status'] = 'unknown_callback'
        return result
    count = read_u32(manager + 0x4b4)
    length = read_u32(manager + POOL_LENGTH_OFFSET)
    if count is None or length is None:
        return result
    if not 0 <= count <= 100 or not 0 <= length <= MAX_POOL:
        result['status'] = 'invalid_bounds'
        return result

    def read_exact(address, size):
        if not size:
            return b''
        raw = read_bytes(address, size)
        return raw if raw is not None and len(raw) == size else None

    records = read_exact(manager + 4, count * 12)
    pool = read_exact(manager + POOL_OFFSET, length)
    if records is None or pool is None:
        return result
    variables = []
    for index in range(count):
        offset, bits, kind, extra = struct.unpack_from('<IIHH', records, index * 12)
        if offset >= length:
            result['status'] = 'invalid_name_offset'
            return result
        end = pool.find(b'\0', offset, min(length, offset + MAX_NAME + 1))
        if end < 0 or end == offset:
            result['status'] = 'invalid_name'
            return result
        name = pool[offset:end]
        if any(value < 32 or value > 126 for value in name):
            result['status'] = 'unsupported_name_encoding'
            return result
        variable = dict(index=index, name=name.decode('ascii'), kind=kind,
                        auxiliary_field=extra)
        # Native GetNumber's kind2 contract is independently audited. Avoid
        # guessing semantics for the other serialized kinds or pointer values.
        if kind == 2:
            number = struct.unpack('<f', struct.pack('<I', bits))[0]
            if not math.isfinite(number):
                result['status'] = 'invalid_number'
                return result
            variable['number_candidate'] = number
        variables.append(variable)
    if (read_exact(manager + 4, count * 12) != records or
            read_exact(manager + POOL_OFFSET, length) != pool or
            read_u32(GLOBAL) != manager or
            read_u32(manager + CALLBACK_OFFSET) != callback or
            read_u32(manager + 0x4b4) != count or
            read_u32(manager + POOL_LENGTH_OFFSET) != length):
        result['status'] = 'changed'
        return result
    # Preserve duplicates and source order; do not invent a canonical map.
    result.update(status='observed_variable_candidates', variables=variables)
    return result
