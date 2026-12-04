"""Bounded read-only SAVE layer registration catalogues, never execution proof."""
import struct
from save_record_audit import inspect_data_records

SERVICE_GLOBAL = 0x1ac0c48
SERVICE_TABLE = 0x190c70c
APPLICATION_TABLE = 0x18f4f54
APPLICATION_READER = 0x507f60
MAIN_FIRST_TABLE = 0x18f4f6c
MAIN_FIRST_READER = 0x48be80
LAYER_NAMES = ('LAYER_PREINIT', 'LAYER_INIT', 'LAYER_CLEANUP', 'LAYER_DATA_DEPENDENT',
               'LAYER_PREREQUISITIES', 'LAYER_DATA', 'LAYER_DEPENDENCIES', 'LAYER_DONE',
               'LAYER_POSTLOAD', 'LAYER_LOAD_FAILED', 'LAYER_CHECK_SAVE_ENABLED')
MAX_CALLBACKS = 128
MAX_CAPACITY = 256
MAX_READ_BYTES = 16 * 1024
MAX_READS = 600
MAX_DATA_CHILDREN = 64


def _name_hash(name):
    value = 0x811c9dc5
    for byte in name.encode('ascii'):
        value = ((value * 0x1000193) ^ byte) & 0xffffffff
    return value


def inspect_layer_registrations(read_bytes, executable, layer_id=8, *, data_owners=False,
                                data_state=False, data_records=False):
    """Caller pins the complete EXE/base/process. No refs, calls or writes.

    Catalogue order belongs to the null-stream vector dispatcher. Non-null
    SAVE sections choose callbacks by serialized keys, not this vector index.
    Bracketed rereads detect visible mutation; they cannot exclude ABA.
    """
    result = dict(status='unavailable', callbacks=[], application_slots=[], main_first_slots=[],
                  registration_order_observed=False, execution_order_verified=False,
                  all_layers_success_verified=False, loaded_world_verified=False)
    if type(layer_id) is not int or not 0 <= layer_id < len(LAYER_NAMES):
        result['status'] = 'invalid_layer'
        return result
    if type(data_owners) is not bool or (data_owners and layer_id != 5):
        result['status'] = 'invalid_owner_selection'
        return result
    if type(data_state) is not bool or (data_state and not data_owners):
        result['status'] = 'invalid_state_selection'
        return result
    if type(data_records) is not bool or (data_records and not data_owners):
        result['status'] = 'invalid_record_selection'
        return result
    result['layer_id'] = layer_id
    snapshots = {}
    spent = reads = 0

    def raw(at, size):
        nonlocal spent, reads
        if not at or at & 3 or not 0 < size <= MAX_READ_BYTES or at > 0x100000000-size:
            raise ValueError('invalid_address')
        reads += 1
        spent += size
        if reads > MAX_READS or spent > MAX_READ_BYTES:
            raise ValueError('read_budget')
        value = read_bytes(at, size)
        if value is None or len(value) != size:
            raise ValueError('unavailable')
        return value

    def take(at, size):
        if at in snapshots:
            if len(snapshots[at]) != size:
                raise ValueError('overlapping_layout')
            return snapshots[at]
        if any(at < other+len(value) and other < at+size for other, value in snapshots.items()):
            raise ValueError('overlapping_layout')
        value = raw(at, size)
        snapshots[at] = value
        return value

    try:
        root = take(SERVICE_GLOBAL, 4)
        service = struct.unpack('<I', root)[0]
        header = take(service, 32)
        if struct.unpack_from('<I', header)[0] != SERVICE_TABLE:
            raise ValueError('unknown_service')
        hash_count = struct.unpack_from('<I', header, 0x10)[0]
        head, count = struct.unpack_from('<II', header, 0x18)
        if hash_count != 11 or count != 11:
            raise ValueError('incomplete_layers')
        sentinel = take(head, 24)
        if sentinel[0x15] != 1:
            raise ValueError('unknown_tree')
        node = struct.unpack_from('<I', sentinel, 4)[0]
        parent = head
        lower, upper = -1, 11
        visited = set()
        layer = None
        while node != head:
            if node in visited or len(visited) >= count:
                raise ValueError('tree_budget_or_cycle')
            visited.add(node)
            entry = take(node, 24)
            left, actual_parent, right, key, value = struct.unpack_from('<5I', entry)
            if entry[0x15] or actual_parent != parent or not lower < key < upper:
                raise ValueError('invalid_tree')
            if key == layer_id:
                layer = value
                break
            parent = node
            if key < layer_id:
                node, lower = right, key
            else:
                node, upper = left, key
        if layer is None:
            raise ValueError('missing_layer')
        shape = take(layer, 36)
        _, begin, end, capacity = struct.unpack_from('<4I', shape)
        hash_ = struct.unpack_from('<I', shape, 0x20)[0]
        if hash_ != _name_hash(LAYER_NAMES[layer_id]) or struct.unpack_from('<I', shape, 0x1c)[0] != layer_id:
            raise ValueError('unknown_layer')
        if ((begin | end | capacity) & 3 or not begin <= end <= capacity or
                (not begin and (end or capacity))):
            raise ValueError('invalid_vector')
        amount = (end-begin)//4
        if amount > MAX_CALLBACKS or (capacity-begin)//4 > MAX_CAPACITY:
            raise ValueError('callback_budget')
        vector = take(begin, amount*4) if amount else b''
        objects, identifiers, callbacks, application, main_first = set(), set(), [], [], []
        last_priority = None
        for slot, pointer in enumerate(struct.unpack('<'+'I'*amount, vector)):
            if pointer in objects:
                raise ValueError('duplicate_callback')
            objects.add(pointer)
            object_ = take(pointer, 12)
            table, identifier, priority = struct.unpack('<IIi', object_)
            if identifier in identifiers or (last_priority is not None and priority < last_priority):
                raise ValueError('invalid_registration_order')
            identifiers.add(identifier)
            last_priority = priority
            methods = take(table, 8)
            reader = struct.unpack_from('<I', methods, 4)[0]
            if not executable(reader):
                raise ValueError('unknown_reader')
            known = table == APPLICATION_TABLE and reader == APPLICATION_READER
            if table == APPLICATION_TABLE and not known:
                raise ValueError('changed_application_reader')
            first = table == MAIN_FIRST_TABLE
            if first and (reader != MAIN_FIRST_READER or priority != 0 or
                          identifier != _name_hash('GAME_MAIN_FIRST') or layer_id != 1):
                raise ValueError('changed_main_first_registration')
            callback = dict(slot=slot, identifier_candidate=identifier,
                                  priority_candidate=priority, vtable_candidate=table,
                                  read_method_candidate=reader, application_reader=known,
                                  main_first_reader=first)
            # Explicitly requested, private, read-only constructor relationships.
            # The owner prefix ends before the embedded callback: no overlapping
            # layouts, whole-owner dump or traversal of child/entry pointers.
            if data_owners and table in (0x18f4e84, 0x195ae48):
                offset, expected_reader = ((0x24, 0x4d7e20) if table == 0x18f4e84
                                           else (0x10, 0x882750))
                if reader != expected_reader:
                    raise ValueError('changed_data_reader')
                owner = struct.unpack('<I', take(pointer+12, 4))[0]
                if not owner or pointer < offset or owner != pointer-offset:
                    raise ValueError('unbound_data_owner')
                prefix = take(owner, offset)
                if table == 0x18f4e84:
                    valid = struct.unpack_from('<I', prefix)[0] == 0x18f82ac
                else:
                    valid = (struct.unpack_from('<I', prefix, 8)[0] == 0x195ae40 and
                             struct.unpack_from('<I', prefix, 12)[0] == owner)
                if not valid:
                    raise ValueError('unknown_data_owner')
                callback['data_owner_binding'] = dict(
                    status='observed_constructor_binding', owner_candidate=owner,
                    embedded_offset=offset, lifetime_verified=False,
                    checkpoint_identity_verified=False, loaded_world_verified=False)
                if data_records and table == 0x18f4e84:
                    callback['data_records'] = inspect_data_records(take, owner)
                if data_state and table == 0x195ae48:
                    begin, end, capacity = struct.unpack('<III', take(owner+0x44, 12))
                    if ((begin | end | capacity) & 3 or not begin <= end <= capacity or
                            (not begin and (end or capacity))):
                        raise ValueError('invalid_data_children')
                    amount_children = (end-begin)//4
                    if amount_children > MAX_DATA_CHILDREN or (capacity-begin)//4 > MAX_CAPACITY:
                        raise ValueError('data_children_budget')
                    word = struct.unpack('<I', take(owner+0xb4, 4))[0]
                    child_vector = take(begin, amount_children*4) if amount_children else b''
                    children, seen_children = [], set()
                    for child in struct.unpack('<'+'I'*amount_children, child_vector):
                        if child in seen_children:
                            raise ValueError('duplicate_data_child')
                        seen_children.add(child)
                        child_table = struct.unpack('<I', take(child, 4))[0]
                        if not child_table or child_table & 3 or child_table > 0xffffffdc:
                            raise ValueError('invalid_data_child_table')
                        child_reader = struct.unpack('<I', take(child_table+0x20, 4))[0]
                        if not executable(child_reader):
                            raise ValueError('unknown_data_child_reader')
                        child_row = dict(child_candidate=child, vtable_candidate=child_table,
                                         read_method_candidate=child_reader)
                        # One pinned child has four32-bit stores and one byte
                        # flag. Keep raw words (including NaN bit patterns), not
                        # invented units, IDs, canonical states or live handles.
                        if child_table == 0x195c9e0:
                            if child_reader != 0x861e60:
                                raise ValueError('changed_data_child_reader')
                            word34 = struct.unpack('<I', take(child+0x34, 4))[0]
                            words4c = struct.unpack('<III', take(child+0x4c, 12))
                            flag5d = take(child+0x5c, 4)[1]
                            child_row['field_candidates'] = dict(
                                word34=word34, words4c=list(words4c), flag5d=flag5d,
                                semantics_verified=False, checkpoint_identity_verified=False,
                                loaded_world_verified=False)
                        children.append(child_row)
                    callback['data_state'] = dict(serialized_word_candidate=word, children=children,
                                                 word_semantics_verified=False,
                                                 checkpoint_identity_verified=False,
                                                 loaded_world_verified=False)
            callbacks.append(callback)
            if known:
                application.append(slot)
            if first:
                main_first.append(slot)
        # Inner bodies close before the service/global, which are reread last.
        for at, value in reversed(tuple(snapshots.items())):
            if raw(at, len(value)) != value:
                raise ValueError('changed_during_read')
        result.update(status='observed_registrations', callbacks=callbacks,
                      application_slots=application, main_first_slots=main_first,
                      registration_order_observed=True)
    except (ValueError, struct.error) as error:
        result['status'] = str(error)
    return result


def inspect_postload_registrations(read_bytes, executable):
    """Compatibility entry point for the original bounded layer8 catalogue."""
    return inspect_layer_registrations(read_bytes, executable, 8)


def compare_data_owner_bindings(before, after):
    """Address-only batch comparison, never persistent object/attempt identity.

    No memory access or addresses in the output. Missing opt-in evidence for
    a known registration is unavailable, not equivalent to an absent owner.
    """
    result = dict(status='unavailable_bindings', instance_continuity_verified=False,
                  checkpoint_identity_verified=False, loaded_world_verified=False)

    def collect(catalogue):
        if (not isinstance(catalogue, dict) or catalogue.get('layer_id') != 5 or
                catalogue.get('status') != 'observed_registrations' or
                catalogue.get('registration_order_observed') is not True):
            raise ValueError('unavailable_bindings')
        rows = catalogue.get('callbacks')
        if not isinstance(rows, list) or len(rows) > MAX_CALLBACKS:
            raise ValueError('unavailable_bindings')
        found = {}
        for row in rows:
            if not isinstance(row, dict):
                raise ValueError('unavailable_bindings')
            table = row.get('vtable_candidate')
            if table not in (0x18f4e84, 0x195ae48):
                continue
            offset, reader = ((0x24, 0x4d7e20) if table == 0x18f4e84 else (0x10, 0x882750))
            identifier = row.get('identifier_candidate')
            binding = row.get('data_owner_binding')
            if (type(identifier) is not int or not 0 <= identifier <= 0xffffffff or
                    row.get('read_method_candidate') != reader or not isinstance(binding, dict)):
                raise ValueError('unavailable_bindings')
            owner = binding.get('owner_candidate')
            if (binding.get('status') != 'observed_constructor_binding' or
                    binding.get('embedded_offset') != offset or type(owner) is not int or
                    owner <= 0 or owner & 3 or owner > 0x100000000-offset-16 or
                    any(binding.get(flag) is not False for flag in (
                        'lifetime_verified', 'checkpoint_identity_verified', 'loaded_world_verified'))):
                raise ValueError('unavailable_bindings')
            key = table, identifier
            if key in found:
                raise ValueError('unavailable_bindings')
            found[key] = owner
        return found

    try:
        old, new = collect(before), collect(after)
    except ValueError:
        return result
    shared = old.keys() & new.keys()
    result.update(status='compared_candidates', added_count=len(new.keys()-old.keys()),
                  removed_count=len(old.keys()-new.keys()),
                  same_address_count=sum(old[key] == new[key] for key in shared),
                  changed_address_count=sum(old[key] != new[key] for key in shared))
    return result
