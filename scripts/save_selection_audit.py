"""Bounded passive main-story Continue selection; never loaded-world evidence."""
import struct

ROOT = 0x1ac0c50
MAX_RECORDS = 256


def inspect_continue_selection(read):
    """Mirror pinned 0x11c3690(category=1), without invoking the engine.

    Caller pins the image and process lifetime. Closing rereads reject visible
    mutation, not ABA, atomicity or freed/reused engine objects. All values are
    private diagnostics, not authority. Never cache a result across observations.
    """
    result = dict(status='unavailable', entries=None, ids=[], selected_save_id=None,
                  selected_rank_word=None, loaded_world_verified=False,
                  checkpoint_verified=False, attempt_verified=False)

    def exact(address, size):
        raw = read(address, size)
        return raw if raw is not None and len(raw) == size else None

    root = exact(ROOT, 4)
    if root is None:
        return result
    manager, = struct.unpack('<I', root)
    if manager == 0 or manager & 3 or manager > 0xffffffff - 0x13:
        result['status'] = 'invalid_manager'
        return result
    header = exact(manager + 0x0c, 8)
    if header is None:
        return result
    begin, end = struct.unpack('<II', header)
    if begin & 3 or end & 3 or end < begin or (end > begin and begin == 0):
        result['status'] = 'invalid_vector'
        return result
    count = (end - begin) // 4
    if count > MAX_RECORDS:
        result['status'] = 'over_budget'
        return result
    vector = exact(begin, count * 4) if count else b''
    if vector is None:
        return result
    records = {}
    ids, best_id, best_rank = [], None, 0
    for (pointer,) in struct.iter_unpack('<I', vector):
        if pointer == 0 or pointer & 3 or pointer > 0xffffffff - 15:
            result['status'] = 'invalid_record'
            return result
        if pointer not in records:
            raw = exact(pointer + 8, 8)
            if raw is None:
                return result
            records[pointer] = raw
        save_id, rank = struct.unpack('<II', records[pointer])
        ids.append(save_id)
        # Native unsigned comparisons: category1 accepts ID1 or100..1999.
        # Strictly greater rank means first in vector wins a tie; zero never wins.
        if (save_id == 1 or 100 <= save_id <= 1999) and rank > best_rank:
            best_id, best_rank = save_id, rank
    if (any(exact(pointer + 8, 8) != raw for pointer, raw in records.items()) or
            (count and exact(begin, count * 4) != vector) or
            exact(manager + 0x0c, 8) != header or exact(ROOT, 4) != root):
        result['status'] = 'changed'
        return result
    result.update(status='observed_selection' if best_id is not None else 'no_selection',
                  entries=count, ids=ids, selected_save_id=best_id,
                  selected_rank_word=best_rank if best_id is not None else None)
    return result
