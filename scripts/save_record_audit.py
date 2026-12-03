"""Bounded DATA26 record candidates; no game calls or mission authorization."""
import struct

MAX_RECORDS = 64


def inspect_data_records(take, owner):
    """Use the enclosing catalogue's budgeted snapshot/closing-reread reader.

    Caller has pinned the full EXE and verified the DATA26 owner binding.
    Errors abort the enclosing catalogue, never return partial record evidence.
    This graph walk is not serialized order, durable identity or a lifetime ref.
    """
    header = take(owner+0x34, 12)
    head, count = struct.unpack_from('<II', header, 4)
    if count > MAX_RECORDS:
        raise ValueError('data_records_budget')
    sentinel = take(head, 24)
    if sentinel[21] != 1:
        raise ValueError('invalid_data_record_tree:sentinel')
    root = struct.unpack_from('<I', sentinel, 4)[0]
    if not count:
        if struct.unpack_from('<III', sentinel) != (head, head, head):
            raise ValueError('invalid_data_record_tree:empty')
    pending = [(root, head)] if root != head else []
    seen, entries, records = set(), set(), []
    while pending:
        node, parent = pending.pop()
        if node in seen or len(seen) >= count:
            raise ValueError('invalid_data_record_tree:cycle_or_count')
        seen.add(node)
        body = take(node, 24)
        left, actual_parent, right, _opaque, entry = struct.unpack_from('<5I', body)
        if body[21] or actual_parent != parent:
            raise ValueError('invalid_data_record_tree:parent_or_nil')
        if entry in entries:
            raise ValueError('invalid_data_record_tree:duplicate_entry')
        if not entry or entry & 3 or entry > 0xffffffb8:
            raise ValueError('invalid_data_record_address')
        entries.add(entry)
        kind, type_ = struct.unpack('<II', take(entry+0x1c, 8))
        flags44 = struct.unpack('<I', take(entry+0x44, 4))[0]
        row = dict(record_candidate=entry, kind_candidate=kind, type_candidate=type_,
                   flags44_candidate=flags44, writer_excludes_record_candidate=bool(flags44 & 0x2000))
        if type_ == 6:
            row['objective_candidate'] = struct.unpack('<I', take(entry+8, 4))[0]
        elif type_ in (2, 7):
            flags = take(entry+8, 4)
            row['flag8_candidate'] = flags[0]
            if type_ == 2:
                row['flag9_candidate'] = flags[1]
        elif type_ == 3:
            row['words8_candidate'] = list(struct.unpack('<II', take(entry+8, 8)))
        elif type_ == 5:
            payload = take(entry+0x10, 8)
            row['word10_candidate'] = struct.unpack_from('<I', payload)[0]
            row['flag14_candidate'] = payload[4]
        records.append(row)
        if right != head:
            pending.append((right, node))
        if left != head:
            pending.append((left, node))
    if len(records) != count:
        raise ValueError('invalid_data_record_tree:count')
    return dict(records=records, count=count, traversal_is_serialized_order=False,
                key_semantics_verified=False, objective_identity_verified=False,
                loaded_world_verified=False)
