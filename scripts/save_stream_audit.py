"""Passive shared SAVE stream shape; capacity/cursor never prove payload extent."""
import struct
import hashlib

MAX_CAPACITY_BITS = 16 * 1024 * 1024 * 8  # diagnostic budget only
MAX_PREFIX_BYTES = 2 * 1024 * 1024  # explicit one-shot read budget


def inspect_save_stream(read_u32, read_bytes, hash_consumed_prefix=False):
    """Caller pins image/process. No game calls or owned references.

    Three globals and aliased object headers are bracketed by rereads. This
    rejects visible mutation but does not exclude ABA or establish atomicity.
    Capacity is rounded allocation space; cursor is only a consumed-bit offset.
    Optional one-shot hashing reads ceil(cursor/8), including any unconsumed bits
    in its final byte, twice. It never reads/hashes the allocation's unused tail.
    """
    result = dict(status='unavailable', capacity_bits=None, cursor_bits=None,
                  buffer_present=None, payload_extent_verified=False,
                  loaded_world_verified=False, consumed_prefix_bytes=None,
                  consumed_prefix_sha256=None)
    globals_ = (0x1ac0c44, 0x1ac0c48, 0x1ac0c50)
    roots = tuple(read_u32(address) for address in globals_)
    if any(value is None or value == 0 for value in roots):
        return result
    owner, service, backend = roots
    if (owner & 3 or not 0 < owner <= 0xffffffff - 0x3f or
            any(pointer & 3 or not 0 < pointer <= 0xffffffff - 7 for pointer in (service, backend))):
        result['status'] = 'invalid_roots'
        return result
    ranges = ((owner, owner + 64), (service, service + 8), (backend, backend + 8))
    if any(a < d and c < b for index, (a, b) in enumerate(ranges)
           for c, d in ranges[index+1:]):
        result['status'] = 'invalid_roots'
        return result
    stream = owner + 0x20
    headers = {}
    for address, size in ((service, 8), (backend, 8), (stream, 32)):
        raw = read_bytes(address, size)
        if raw is None or len(raw) != size:
            return result
        headers[address] = raw
    if (struct.unpack('<II', headers[service]) != (0x190c70c, stream) or
            struct.unpack('<II', headers[backend]) != (0x190c6b4, stream)):
        result['status'] = 'unknown_binding'
        return result
    table, data, word, bit, capacity = struct.unpack_from('<5I', headers[stream])
    if table != 0x192dde0:
        result['status'] = 'unknown_stream'
        return result
    # Native cursor is (word << 5) + bit. Refuse overflow rather than wrap.
    cursor = word * 32 + bit
    if (bit > 31 or cursor > 0xffffffff or cursor > capacity or
            capacity > MAX_CAPACITY_BITS or
            (capacity and not data) or (data and data & 3)):
        result['status'] = 'invalid_shape'
        return result
    prefix = None
    if hash_consumed_prefix and cursor:
        size = (cursor + 7) // 8
        if size > MAX_PREFIX_BYTES:
            result['status'] = 'prefix_over_budget'
            return result
        if data > 0xffffffff - (size - 1):
            result['status'] = 'invalid_shape'
            return result
        prefix = read_bytes(data, size)
        if prefix is None or len(prefix) != size:
            return result
        if read_bytes(data, size) != prefix:
            result['status'] = 'changed'
            return result
    if (any(read_bytes(address, len(raw)) != raw for address, raw in headers.items()) or
            tuple(read_u32(address) for address in globals_) != roots):
        result['status'] = 'changed'
        return result
    result.update(status='observed_stream', capacity_bits=capacity,
                  cursor_bits=cursor, buffer_present=bool(data))
    if prefix is not None:
        result.update(status='observed_prefix', consumed_prefix_bytes=len(prefix),
                      consumed_prefix_sha256=hashlib.sha256(prefix).hexdigest())
    return result
