"""Read-only selected QUEST_MANAGER object candidates. No checkpoint authority."""
import struct

MAIN = 0x1cbfed8
MAIN_TABLE = 0x196c394
SAVE_TABLE = 0x196aecc
OBJECT_TABLE = 0x196be94
MAX_NODES = 128  # Diagnostic budget, not an engine capacity.
STATE_LABELS = {0: 'IN_PROGRESS', 1: 'TIMEOUT', 2: 'FINISHED',
                3: 'UNCOMPLETED', 4: 'FAILED', 5: 'CANCELED'}
OBJECTIVE_TABLE = 0x196aed8
OBJECTIVE_STATE_LABELS = {0: 'IN_PROGRESS', 1: 'FINISHED', 2: 'FAILED'}
MAX_OBJECTIVES = 32
MAX_TOTAL_OBJECTIVES = 128


def inspect_quest_tree(read_bytes, include_objectives=False):
    """Bounded complete candidate tree, including objects with no selection."""
    result = dict(status='unavailable', identity_verified=False,
                  checkpoint_mapping_verified=False, objects=[])

    def take(at, size):
        if not at or at & 3 or at > 0x100000000-size:
            return None
        raw = read_bytes(at, size)
        return raw if raw is not None and len(raw) == size else None

    root = take(MAIN, 0x24)
    if root is None:
        return result
    table, callback, _, save_kind, owner, _, head, count, _ = struct.unpack('<9I', root)
    if (table, callback, save_kind, owner) != (MAIN_TABLE, SAVE_TABLE, 28, MAIN):
        result['status'] = 'unknown_manager'
        return result
    if count > MAX_NODES:
        result['status'] = 'node_budget'
        return result
    header = take(head, 24)
    if header is None:
        return result
    if header[0x15] != 1:
        result['status'] = 'unknown_layout'
        return result
    start = struct.unpack_from('<I', header, 4)[0]
    pending = [(start, head, -1, 0x100000000)]
    visited, snapshots, objects = set(), [], []
    total_objectives = 0
    while pending:
        at, parent_expected, lower, upper = pending.pop()
        if at == head:
            continue
        if at in visited:
            result['status'] = 'cycle'
            return result
        if len(visited) >= count:
            result['status'] = 'count_mismatch'
            return result
        visited.add(at)
        raw = take(at, 24)
        if raw is None:
            return result
        left, parent, right, key, value = struct.unpack_from('<5I', raw)
        if raw[0x15] or parent != parent_expected or not lower < key < upper:
            result['status'] = 'invalid_tree'
            return result
        obj = take(value, 24)
        if obj is None:
            return result
        if struct.unpack_from('<I', obj)[0] != OBJECT_TABLE or struct.unpack_from('<I', obj, 12)[0] != key:
            result['status'] = 'unknown_object'
            return result
        snapshots.extend(((at, raw), (value, obj)))
        state = struct.unpack_from('<I', obj, 20)[0]
        candidate = dict(key_candidate=key, kind_byte_candidate=obj[16],
                         state_word_candidate=state, state_label_candidate=STATE_LABELS.get(state))
        if include_objectives:
            vector = take(value + 0x38, 12)
            if vector is None:
                return result
            begin, end, capacity = struct.unpack('<3I', vector)
            if (begin | end | capacity) & 3 or not begin <= end <= capacity or (not begin and (end or capacity)):
                result['status'] = 'invalid_objective_vector'
                return result
            amount = (end - begin) // 4
            if (capacity - begin) // 4 > MAX_OBJECTIVES or total_objectives + amount > MAX_TOTAL_OBJECTIVES:
                result['status'] = 'objective_budget'
                return result
            array = take(begin, amount * 4) if amount else b''
            if array is None:
                return result
            snapshots.append((value + 0x38, vector))
            if amount:
                snapshots.append((begin, array))
            objective_pointers, objectives = set(), []
            for slot, pointer in enumerate(struct.unpack('<' + 'I' * amount, array)):
                objective = take(pointer, 32)
                if objective is None:
                    return result
                obj_table, _, parent, obj_state, text_id = struct.unpack_from('<5I', objective)
                if obj_table != OBJECTIVE_TABLE or parent != value or pointer in objective_pointers:
                    result['status'] = 'unknown_objective'
                    result['refusal_context'] = dict(quest_key_candidate=key,
                        objective_table_candidate=obj_table,
                        parent_matches=parent == value, duplicate_pointer=pointer in objective_pointers)
                    return result
                objective_pointers.add(pointer)
                snapshots.append((pointer, objective))
                # AddObjective(nameText) derives this field from its text input.
                # It can repeat. Slot is an observation coordinate, not a stable
                # identity across removal/reload or a host-issued network ID.
                # SetName stores this opaque 64-bit token; native lookup scans
                # from the vector's end. Neither token nor text proves a unique
                # instance, and no hash algorithm is assumed here.
                name_words = list(struct.unpack_from('<2I', objective, 0x18))
                objectives.append(dict(slot_candidate=slot, text_id_candidate=text_id,
                                       name_token_words_candidate=name_words, state_word_candidate=obj_state,
                                       state_label_candidate=OBJECTIVE_STATE_LABELS.get(obj_state)))
            total_objectives += amount
            candidate['objective_candidates'] = objectives
        objects.append(candidate)
        # Native map ordering is unsigned descending, not standard ascending.
        pending.extend(((right, at, lower, key), (left, at, key, upper)))
    if len(visited) != count:
        result['status'] = 'count_mismatch'
        return result
    if (any(take(at, len(raw)) != raw for at, raw in snapshots) or
            take(head, 24) != header or take(MAIN, 0x24) != root):
        result['status'] = 'changed'
        return result
    result.update(status='observed_tree_candidates', objects=objects)
    return result


def inspect_selected_quest(read_bytes):
    result = dict(status='unavailable', identity_verified=False,
                  checkpoint_mapping_verified=False, selected_key_candidate=None,
                  selected_state_word_candidate=None, observed_path_nodes=0,
                  declared_tree_count_candidate=None, selected_state_label_candidate=None)

    def take(at, size):
        if not at or at & 3 or at > 0x100000000-size:
            return None
        raw = read_bytes(at, size)
        return raw if raw is not None and len(raw) == size else None

    root = take(MAIN, 0x24)
    if root is None:
        return result
    words = struct.unpack('<9I', root)
    table, callback, _, save_kind, owner, _, head, count, selected = words
    if (table, callback, save_kind, owner) != (MAIN_TABLE, SAVE_TABLE, 28, MAIN):
        result['status'] = 'unknown_manager'
        return result
    if count > MAX_NODES:
        result['status'] = 'node_budget'
        return result
    # An empty selected pointer is an observation, never world withdrawal proof.
    if not selected:
        if take(MAIN, 0x24) == root:
            result.update(status='no_selected_candidate', declared_tree_count_candidate=count)
        else:
            result['status'] = 'changed'
        return result
    if not count:
        result['status'] = 'inconsistent_selection'
        return result
    header = take(head, 24)
    obj = take(selected, 24)
    if header is None or obj is None:
        return result
    if header[0x15] != 1 or struct.unpack_from('<I', obj)[0] != OBJECT_TABLE:
        result['status'] = 'unknown_layout'
        return result
    key = struct.unpack_from('<I', obj, 0x0c)[0]
    node = struct.unpack_from('<I', header, 4)[0]
    previous = head
    visited = set()
    snapshots = []
    found = False
    for _ in range(count):
        if node == head:
            break
        if node in visited:
            result['status'] = 'cycle'
            return result
        visited.add(node)
        raw = take(node, 24)
        if raw is None:
            return result
        left, parent, right, node_key, value = struct.unpack_from('<5I', raw)
        if raw[0x15] != 0 or parent != previous:
            result['status'] = 'invalid_path'
            return result
        snapshots.append((node, raw))
        if node_key == key:
            found = value == selected
            break
        previous = node
        # Pinned lookup0xa5b000 uses unsigned descending order: node<=key
        # selects its left subtree, otherwise the right one.
        node = left if node_key < key else right
    if not found:
        result['status'] = 'selection_not_in_tree'
        return result
    # Recheck bytes before the owner metadata. This rejects visible changes,
    # but cannot provide atomicity, references, lifetime ownership or ABA proof.
    if (any(take(at, 24) != raw for at, raw in snapshots) or
            take(head, 24) != header or take(selected, 24) != obj or
            take(MAIN, 0x24) != root):
        result['status'] = 'changed'
        return result
    state = struct.unpack_from('<I', obj, 0x14)[0]
    result.update(status='observed_selected_candidate', selected_key_candidate=key,
                  selected_state_word_candidate=state, selected_state_label_candidate=STATE_LABELS.get(state),
                  observed_path_nodes=len(snapshots), declared_tree_count_candidate=count)
    return result
