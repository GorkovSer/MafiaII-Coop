"""Passive Application progress cache; both save writer and INIT reader set it."""
import struct

ROOT = 0x1ab2838
TABLE = 0x18f7d50
SAVE_TABLE = 0x18f4f54


def inspect_application_progress(read):
    """Reject partial observations. No engine references/atomicity/ABA promise.

    Image/process pinning belongs to the caller. Even observed matching values
    cannot confirm restoration: the native save writer updates this cache too.
    """
    result = dict(status='unavailable', mission_number=None, mission_part=None,
                  loaded_world_verified=False, checkpoint_verified=False,
                  attempt_verified=False, restore_execution_verified=False)

    def take(address, size):
        raw = read(address, size)
        return raw if raw is not None and len(raw) == size else None

    root = take(ROOT, 4)
    if root is None:
        return result
    owner, = struct.unpack('<I', root)
    if not owner or owner & 3 or owner > 0xffffffff - 0xbf:
        result['status'] = 'invalid_owner'
        return result
    table = take(owner, 4)
    callback = take(owner + 0x94, 4)
    if table is None or callback is None:
        return result
    if table != struct.pack('<I', TABLE) or callback != struct.pack('<I', SAVE_TABLE):
        result['status'] = 'unknown_owner'
        return result
    raw = take(owner + 0xb8, 8)
    if raw is None:
        return result
    if (take(owner + 0xb8, 8) != raw or take(owner + 0x94, 4) != callback or
            take(owner, 4) != table or take(ROOT, 4) != root):
        result['status'] = 'changed'
        return result
    number, part = struct.unpack('<ii', raw)
    if (number, part) == (-1, -1):
        result['status'] = 'uninitialized_cache'
        return result
    if not 0 <= number <= 65535 or not 0 <= part <= 65535:
        result['status'] = 'unclassified_cache'
        return result
    result.update(status='observed_cache', mission_number=number, mission_part=part)
    return result
