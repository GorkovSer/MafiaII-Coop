import copy
from pathlib import Path
import struct
import subprocess
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import save_layer_audit as layer


def words(*values):
    return struct.pack('<'+'I'*len(values), *values)


def fixture():
    memory = {layer.SERVICE_GLOBAL: words(0x1000)}
    memory[0x1000] = words(layer.SERVICE_TABLE, 0x9000, 0, 0x4000, 11, 0, 0x2000, 11)
    tree = {}
    def build(lo, hi, parent):
        if lo >= hi:
            return 0x2000
        mid = (lo+hi)//2
        at = 0x2100+mid*32
        tree[mid] = at
        left, right = build(lo, mid, at), build(mid+1, hi, at)
        memory[at] = words(left, parent, right, mid, 0x3000+mid*32)+b'\0'*4
        return at
    root = build(0, 11, 0x2000)
    memory[0x2000] = words(tree[0], root, tree[10], 0, 0)+b'\0\1\0\0'
    shape = tree[8]
    memory[0x3100] = words(0xdeadbeef, 0x5000, 0x500c, 0x5010,
                           0, 0x6000, 3, 8, layer._name_hash('LAYER_POSTLOAD'))
    memory[0x5000] = words(0x7000, 0x7010, 0x7020)
    memory[0x7000] = words(0x8000, 30, 0xffffffff)
    memory[0x7010] = words(layer.APPLICATION_TABLE, 20, 0)
    memory[0x7020] = words(0x8010, 10, 100)
    memory[0x8000] = words(0, 0x500000)
    memory[layer.APPLICATION_TABLE] = words(0, layer.APPLICATION_READER)
    memory[0x8010] = words(0, 0x500010)
    assert shape in memory
    return memory


def run(memory, mutate=None, selected=None, data_owners=False, data_state=False, data_records=False):
    calls = []
    def read(at, size):
        calls.append((at, size))
        if mutate:
            replacement = mutate(at, size, calls)
            if replacement is not None:
                return replacement
        data = memory.get(at)
        return data if data is None or len(data) <= size else data[:size]
    executable = lambda address: address in (0x500000, 0x500010, layer.APPLICATION_READER, layer.MAIN_FIRST_READER,
                                             0x4d7e20, 0x882750, 0x861e60)
    result = (layer.inspect_postload_registrations(read, executable) if selected is None else
              layer.inspect_layer_registrations(read, executable, selected, data_owners=data_owners,
                                                 data_state=data_state, data_records=data_records))
    return result, calls


def data_fixture():
    memory = fixture()
    node = 0x2100+5*32
    entry = bytearray(memory[node]);struct.pack_into('<I', entry, 16, 0x3100)
    memory[node] = bytes(entry)
    shape = bytearray(memory[0x3100]);struct.pack_into('<I', shape, 0x1c, 5)
    struct.pack_into('<I', shape, 0x20, layer._name_hash(layer.LAYER_NAMES[5]))
    memory[0x3100] = bytes(shape)
    memory[0x5000] = words(0xc010, 0xb024, 0x7020)
    memory[0xc010] = words(0x195ae48, 23, 23)
    memory[0xc01c] = words(0xc000)
    memory[0xc000] = words(2, 0, 0x195ae40, 0xc000)
    memory[0xb024] = words(0x18f4e84, 26, 26)
    memory[0xb030] = words(0xb000)
    memory[0xb000] = words(0x18f82ac, 0x13, 0, 0x18f8294, 0x18f828c, 0, 0, 0, 0)
    memory[0x195ae48] = words(0, 0x882750)
    memory[0x18f4e84] = words(0, 0x4d7e20)
    memory[0xc044] = words(0xe000, 0xe008, 0xe010)
    memory[0xc0b4] = words(1234)
    memory[0xe000] = words(0xf000, 0xf010)
    memory[0xf000] = words(0xf100)
    memory[0xf010] = words(0xf100)
    memory[0xf120] = words(0x500010)
    memory[0xb034] = words(0, 0x11000, 0)
    memory[0x11000] = words(0x11000, 0x11000, 0x11000, 0, 0)+b'\0\1\0\0'
    return memory


class LayerTests(unittest.TestCase):
    def test_empty_data_record_tree_uses_enclosing_guards(self):
        result, _ = run(data_fixture(), selected=5, data_owners=True, data_records=True)
        records = result['callbacks'][1]['data_records']
        self.assertEqual(records['count'], 0)
        self.assertEqual(records['records'], [])
        self.assertFalse(records['objective_identity_verified'])
        self.assertFalse(records['loaded_world_verified'])

    def test_record_tree_failure_and_closing_mutation_clear_whole_catalogue(self):
        for target in (0xb034, 0x11000):
            memory = data_fixture(); memory[target] = memory[target][:-1]
            result, _ = run(memory, selected=5, data_owners=True, data_records=True)
            self.assertEqual(result['status'], 'unavailable')
            self.assertEqual(result['callbacks'], [])
            def mutate(at, size, calls):
                if at == target and calls.count((at, size)) == 2:
                    value = bytearray(data_fixture()[at]);value[0] ^= 1;return bytes(value)
            result, _ = run(data_fixture(), mutate, selected=5, data_owners=True, data_records=True)
            self.assertEqual(result['status'], 'changed_during_read')
            self.assertEqual(result['callbacks'], [])

    def test_records_separate_opt_in_and_selection_guard(self):
        _, calls = run(data_fixture(), selected=5, data_owners=True, data_state=True)
        self.assertNotIn((0xb034, 12), calls)
        def no_read(*args):self.fail('invalid records request touched memory')
        for owners, records in ((False, True), (True, 1), (True, 'yes')):
            result = layer.inspect_layer_registrations(no_read, no_read, 5,
                                                       data_owners=owners, data_records=records)
            self.assertEqual(result['status'], 'invalid_record_selection')
        script = Path(__file__).resolve().parents[1]/'scripts/inspect_runtime.py'
        result = subprocess.run([sys.executable, '-B', str(script), '0', '--output',
                                 'unused.json', '--save-data-records'], capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn('require --save-data-owners', result.stderr)
        self.assertNotIn('OpenProcess', result.stderr)

    def test_pinned_child_fields_keep_raw_bits_and_proof_closed(self):
        memory = data_fixture()
        memory[0xf010] = words(0x195c9e0)
        memory[0x195ca00] = words(0x861e60)
        memory[0xf044] = words(0x7fc00000)
        memory[0xf05c] = words(0x80000000, 0x7f800000, 0xffffffff)
        memory[0xf06c] = b'\xaa\x01\xbb\xcc'
        result, _ = run(memory, selected=5, data_owners=True, data_state=True)
        self.assertEqual(result['status'], 'observed_registrations')
        child = result['callbacks'][0]['data_state']['children'][1]
        fields = child['field_candidates']
        self.assertEqual(fields['word34'], 0x7fc00000)
        self.assertEqual(fields['words4c'], [0x80000000, 0x7f800000, 0xffffffff])
        self.assertEqual(fields['flag5d'], 1)
        self.assertFalse(fields['semantics_verified'])
        self.assertFalse(fields['checkpoint_identity_verified'])
        self.assertFalse(fields['loaded_world_verified'])
        self.assertNotIn('field_candidates', result['callbacks'][0]['data_state']['children'][0])

    def test_pinned_child_fields_refuse_short_changed_or_replaced_reader(self):
        memory = data_fixture()
        memory.update({0xf010: words(0x195c9e0), 0x195ca00: words(0x861e60),
                       0xf044: words(1), 0xf05c: words(2, 3, 4), 0xf06c: words(0)})
        for target in (0xf044, 0xf05c, 0xf06c):
            short = dict(memory);short[target] = short[target][:-1]
            result, _ = run(short, selected=5, data_owners=True, data_state=True)
            self.assertEqual(result['status'], 'unavailable')
            self.assertEqual(result['callbacks'], [])
            def mutate(at, size, calls):
                if at == target and calls.count((at, size)) == 2:
                    changed = bytearray(memory[at]);changed[-1] ^= 1;return bytes(changed)
            result, _ = run(memory, mutate, selected=5, data_owners=True, data_state=True)
            self.assertEqual(result['status'], 'changed_during_read')
            self.assertEqual(result['callbacks'], [])
        memory[0x195ca00] = words(0x500000)
        result, _ = run(memory, selected=5, data_owners=True, data_state=True)
        self.assertEqual(result['status'], 'changed_data_child_reader')
        self.assertEqual(result['callbacks'], [])

    def test_data_state_is_separate_opt_in_and_keeps_proof_closed(self):
        plain, calls = run(data_fixture(), selected=5, data_owners=True)
        for at in (0xc044, 0xc0b4, 0xe000, 0xf000, 0xf010, 0xf120):
            self.assertNotIn(at, [address for address, _ in calls])
        result, calls = run(data_fixture(), selected=5, data_owners=True, data_state=True)
        self.assertEqual(result['status'], 'observed_registrations')
        state = result['callbacks'][0]['data_state']
        self.assertEqual(state['serialized_word_candidate'], 1234)
        self.assertEqual(len(state['children']), 2)
        self.assertFalse(state['word_semantics_verified'])
        self.assertFalse(state['checkpoint_identity_verified'])
        self.assertFalse(state['loaded_world_verified'])
        self.assertLessEqual(len(calls), layer.MAX_READS)
        self.assertLessEqual(sum(size for _, size in calls), layer.MAX_READ_BYTES)
        self.assertEqual(calls[-1], (layer.SERVICE_GLOBAL, 4))
        self.assertNotIn('data_state', result['callbacks'][1])

    def test_data_state_empty_and_bounded_vector_guards(self):
        for vector, expected in ((words(0, 0, 0), 'observed_registrations'),
                                 (words(0, 4, 4), 'invalid_data_children'),
                                 (words(0xe001, 0xe008, 0xe010), 'invalid_data_children'),
                                 (words(0xe000, 0xdffc, 0xe010), 'invalid_data_children'),
                                 (words(0xe000, 0xe104, 0xe104), 'data_children_budget'),
                                 (words(0xe000, 0xe008, 0xe404), 'data_children_budget')):
            memory = data_fixture();memory[0xc044] = vector
            result, _ = run(memory, selected=5, data_owners=True, data_state=True)
            self.assertEqual(result['status'], expected)
            if expected != 'observed_registrations':self.assertEqual(result['callbacks'], [])

    def test_data_state_bad_child_reader_and_aliases_clear_partial_results(self):
        for at, value, expected in ((0xe000, words(0xf000, 0xf000), 'duplicate_data_child'),
                                    (0xf010, words(0), 'invalid_data_child_table'),
                                    (0xf010, words(0xffffffff), 'invalid_data_child_table'),
                                    (0xf120, words(0xdeadbeec), 'unknown_data_child_reader'),
                                    (0xe000, words(0xf000, 0xc044), 'overlapping_layout')):
            memory = data_fixture();memory[at] = value
            result, _ = run(memory, selected=5, data_owners=True, data_state=True)
            self.assertEqual(result['status'], expected)
            self.assertEqual(result['callbacks'], [])

    def test_data_state_short_and_changed_evidence_clear_catalogue(self):
        for target in (0xc044, 0xc0b4, 0xe000, 0xf000, 0xf010, 0xf120):
            memory = data_fixture();memory[target] = memory[target][:-1]
            result, _ = run(memory, selected=5, data_owners=True, data_state=True)
            self.assertEqual(result['status'], 'unavailable')
            self.assertEqual(result['callbacks'], [])
            def mutate(at, size, calls):
                if at == target and calls.count((at, size)) == 2:
                    changed = bytearray(data_fixture()[at]);changed[-1] ^= 1;return bytes(changed)
            result, _ = run(data_fixture(), mutate, selected=5, data_owners=True, data_state=True)
            self.assertEqual(result['status'], 'changed_during_read')
            self.assertEqual(result['callbacks'], [])

    def test_data_state_selection_guard_before_memory_or_process_access(self):
        def no_read(*args):self.fail('invalid state request touched memory')
        for owners, state in ((False, True), (True, 1), (True, 'yes')):
            result = layer.inspect_layer_registrations(no_read, no_read, 5,
                                                       data_owners=owners, data_state=state)
            self.assertEqual(result['status'], 'invalid_state_selection')
        script = Path(__file__).resolve().parents[1]/'scripts/inspect_runtime.py'
        result = subprocess.run([sys.executable, '-B', str(script), '0', '--output',
                                 'unused.json', '--save-data-state'], capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn('requires --save-data-owners', result.stderr)
        self.assertNotIn('OpenProcess', result.stderr)

    def test_owner_comparison_reports_addresses_without_instance_claims(self):
        loaded, _ = run(data_fixture(), selected=5, data_owners=True)
        same = layer.compare_data_owner_bindings(loaded, copy.deepcopy(loaded))
        self.assertEqual(same['status'], 'compared_candidates')
        self.assertEqual(same['same_address_count'], 2)
        self.assertEqual(same['changed_address_count'], 0)
        self.assertFalse(same['instance_continuity_verified'])
        changed = copy.deepcopy(loaded)
        changed['callbacks'][0]['data_owner_binding']['owner_candidate'] += 0x1000
        delta = layer.compare_data_owner_bindings(loaded, changed)
        self.assertEqual((delta['same_address_count'], delta['changed_address_count']), (1, 1))
        self.assertNotIn('owner_candidate', str(delta))
        self.assertFalse(delta['checkpoint_identity_verified'])
        self.assertFalse(delta['loaded_world_verified'])

    def test_owner_comparison_absent_differs_from_missing_opt_in(self):
        loaded, _ = run(data_fixture(), selected=5, data_owners=True)
        absent = copy.deepcopy(loaded);absent['callbacks'] = absent['callbacks'][2:]
        self.assertEqual(layer.compare_data_owner_bindings(absent, loaded)['added_count'], 2)
        self.assertEqual(layer.compare_data_owner_bindings(loaded, absent)['removed_count'], 2)
        plain, _ = run(data_fixture(), selected=5)
        self.assertEqual(layer.compare_data_owner_bindings(plain, loaded)['status'],
                         'unavailable_bindings')

    def test_owner_comparison_rejects_partial_malformed_or_promoted_evidence(self):
        loaded, _ = run(data_fixture(), selected=5, data_owners=True)
        invalid = [None, {}, dict(loaded, layer_id=8), dict(loaded, status='changed_during_read'),
                   dict(loaded, callbacks=[{}]*(layer.MAX_CALLBACKS+1))]
        for field, value in (('owner_candidate', True), ('owner_candidate', 0xffffffff),
                             ('owner_candidate', 0), ('embedded_offset', 0),
                             ('lifetime_verified', True), ('loaded_world_verified', True)):
            changed = copy.deepcopy(loaded)
            changed['callbacks'][0]['data_owner_binding'][field] = value
            invalid.append(changed)
        duplicate = copy.deepcopy(loaded);duplicate['callbacks'].append(duplicate['callbacks'][0])
        invalid.append(duplicate)
        for candidate in invalid:
            result = layer.compare_data_owner_bindings(loaded, candidate)
            self.assertEqual(result['status'], 'unavailable_bindings')
            self.assertNotIn('same_address_count', result)

    def test_data_owner_bindings_are_opt_in_and_never_lifetime_proof(self):
        memory = data_fixture()
        plain, calls = run(memory, selected=5)
        self.assertEqual(plain['status'], 'observed_registrations')
        for at in (0xb000, 0xb030, 0xc000, 0xc01c):
            self.assertNotIn(at, [address for address, _ in calls])
        self.assertTrue(all('data_owner_binding' not in row for row in plain['callbacks']))
        result, calls = run(memory, selected=5, data_owners=True)
        self.assertEqual(result['status'], 'observed_registrations')
        for row, owner in zip(result['callbacks'][:2], (0xc000, 0xb000)):
            binding = row['data_owner_binding']
            self.assertEqual(binding['owner_candidate'], owner)
            self.assertFalse(binding['lifetime_verified'])
            self.assertFalse(binding['checkpoint_identity_verified'])
            self.assertFalse(binding['loaded_world_verified'])
        self.assertNotIn('data_owner_binding', result['callbacks'][2])
        self.assertLessEqual(len(calls), layer.MAX_READS)
        self.assertLessEqual(sum(size for _, size in calls), layer.MAX_READ_BYTES)
        self.assertEqual(calls[-1], (layer.SERVICE_GLOBAL, 4))

    def test_bad_owner_binding_reader_or_prefix_refuses_partial_catalogue(self):
        for at, offset, value, status in (
                (0xb030, 0, 0, 'unbound_data_owner'),
                (0xb030, 0, 0xb004, 'unbound_data_owner'),
                (0xc01c, 0, 0xc004, 'unbound_data_owner'),
                (0xb000, 0, 0, 'unknown_data_owner'),
                (0xc000, 8, 0, 'unknown_data_owner'),
                (0xc000, 12, 0, 'unknown_data_owner'),
                (0x18f4e84, 4, 0x500000, 'changed_data_reader')):
            memory = data_fixture(); block = bytearray(memory[at])
            struct.pack_into('<I', block, offset, value); memory[at] = bytes(block)
            result, _ = run(memory, selected=5, data_owners=True)
            self.assertEqual(result['status'], status)
            self.assertEqual(result['callbacks'], [])
            self.assertFalse(result['registration_order_observed'])

    def test_owner_short_or_changed_read_refuses_everything(self):
        for target in (0xb000, 0xb030, 0xc000, 0xc01c):
            memory = data_fixture();memory[target] = memory[target][:-1]
            result, _ = run(memory, selected=5, data_owners=True)
            self.assertEqual(result['status'], 'unavailable')
            self.assertEqual(result['callbacks'], [])
            def mutate(at, size, calls):
                if at == target and calls.count((at, size)) == 2:
                    changed = bytearray(data_fixture()[at]); changed[-1] ^= 1
                    return bytes(changed)
            result, _ = run(data_fixture(), mutate, selected=5, data_owners=True)
            self.assertEqual(result['status'], 'changed_during_read')
            self.assertEqual(result['callbacks'], [])

    def test_owner_selection_refused_before_memory_access(self):
        def no_read(*args):
            self.fail('invalid owner request touched memory')
        for selected, owners in ((8, True), (0, True), (5, 1), (5, 'yes')):
            result = layer.inspect_layer_registrations(no_read, no_read, selected,
                                                       data_owners=owners)
            self.assertEqual(result['status'], 'invalid_owner_selection')
        script = Path(__file__).resolve().parents[1]/'scripts/inspect_runtime.py'
        result = subprocess.run([sys.executable, '-B', str(script), '0', '--output',
                                 'unused.json', '--save-data-owners'], capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn('require --save-layer-callbacks 5', result.stderr)
        self.assertNotIn('OpenProcess', result.stderr)

    def test_ordered_catalogue_not_execution_or_world_proof(self):
        result, calls = run(fixture())
        self.assertEqual(result['status'], 'observed_registrations')
        self.assertEqual(result['application_slots'], [1])
        self.assertEqual([r['priority_candidate'] for r in result['callbacks']], [-1, 0, 100])
        self.assertTrue(result['registration_order_observed'])
        self.assertFalse(result['execution_order_verified'])
        self.assertFalse(result['all_layers_success_verified'])
        self.assertFalse(result['loaded_world_verified'])
        self.assertLessEqual(len(calls), layer.MAX_READS)
        self.assertLessEqual(sum(size for _, size in calls), layer.MAX_READ_BYTES)
        self.assertEqual(calls[-1], (layer.SERVICE_GLOBAL, 4))

    def test_manager_layer_and_reader_guards(self):
        for at, offset, value in ((0x1000, 0, 0), (0x1000, 0x10, 10),
                                  (0x1000, 0x1c, 12), (0x3100, 0x20, 1),
                                  (0x3100, 0x1c, 9), (layer.APPLICATION_TABLE, 4, 0x500000),
                                  (0x8010, 4, 0xdeadbeec)):
            m = fixture()
            block = bytearray(m[at]);struct.pack_into('<I', block, offset, value);m[at] = bytes(block)
            r, _ = run(m)
            self.assertEqual(r['callbacks'], [], (at, r))
            self.assertFalse(r['registration_order_observed'])

    def test_tree_parent_bounds_cycle_sentinel_missing(self):
        for at, offset, value in ((0x2200, 4, 0), (0x2200, 12, 11),
                                  (0x21a0, 8, 0x21a0), (0x21a0, 8, 0x2000)):
            m = fixture();block = bytearray(m[at]);struct.pack_into('<I', block, offset, value);m[at] = bytes(block)
            r, _ = run(m);self.assertEqual(r['callbacks'], [])
        m = fixture();m[0x2000] = m[0x2000][:21]+b'\0'+m[0x2000][22:]
        self.assertEqual(run(m)[0]['status'], 'unknown_tree')

    def test_vector_and_callback_bounds_duplicates_priority(self):
        for begin, end, capacity in ((0x5001, 0x500c, 0x5010), (0x5000, 0x4ffc, 0x5010),
                                      (0, 4, 4), (0x5000, 0x5204, 0x5204),
                                      (0x5000, 0x500c, 0x5404)):
            m = fixture();block = bytearray(m[0x3100]);struct.pack_into('<3I', block, 4, begin, end, capacity);m[0x3100] = bytes(block)
            self.assertEqual(run(m)[0]['callbacks'], [])
        for block in (words(0x7000, 0x7000, 0x7020), words(0x7020, 0x7010, 0x7000)):
            m = fixture();m[0x5000] = block;self.assertEqual(run(m)[0]['callbacks'], [])
        m = fixture();m[0x7020] = words(0x8010, 20, 100)
        self.assertEqual(run(m)[0]['status'], 'invalid_registration_order')

    def test_empty_vector_and_shared_class_table(self):
        m = fixture();block = bytearray(m[0x3100]);struct.pack_into('<3I', block, 4, 0, 0, 0);m[0x3100] = bytes(block)
        r, _ = run(m);self.assertEqual(r['status'], 'observed_registrations');self.assertEqual(r['callbacks'], [])
        m = fixture();m[0x7020] = words(0x8000, 10, 100)
        r, _ = run(m);self.assertEqual(len(r['callbacks']), 3)

    def test_short_reads_overlaps_and_mutation_clear_everything(self):
        for at in fixture():
            m = fixture();m[at] = m[at][:-1]
            r, _ = run(m)
            # Only search-path entries and actual catalogue bodies are read.
            if r['status'] != 'observed_registrations':
                self.assertEqual(r['callbacks'], [])
        m = fixture();m[0x5000] = words(0x7000, 0x7004, 0x7020)
        self.assertEqual(run(m)[0]['status'], 'overlapping_layout')
        initial, calls = run(fixture());self.assertTrue(initial['callbacks'])
        for target in set(calls):
            def mutate(at, size, history):
                if (at, size) == target and history.count(target) == 2:
                    value = bytearray(fixture()[at]);value[0] ^= 1;return bytes(value)
            r, _ = run(fixture(), mutate)
            self.assertEqual(r['status'], 'changed_during_read', target)
            self.assertEqual(r['callbacks'], [])

    def test_all_layer_selection_and_compatibility(self):
        for selected in range(11):
            m = fixture()
            node = 0x2100+selected*32
            block = bytearray(m[node]);struct.pack_into('<I', block, 16, 0xa000);m[node] = bytes(block)
            block = bytearray(m[0x3100]);struct.pack_into('<I', block, 0x1c, selected)
            struct.pack_into('<I', block, 0x20, layer._name_hash(layer.LAYER_NAMES[selected]))
            m[0xa000] = bytes(block)
            r, _ = run(m, selected=selected)
            self.assertEqual(r['status'], 'observed_registrations', selected)
            self.assertEqual(r['layer_id'], selected)
        self.assertEqual(run(fixture())[0], run(fixture(), selected=8)[0])

    def test_invalid_layer_is_refused_without_any_reads(self):
        for selected in (-1, 11, True, 8.0, '8', None):
            def no_read(*args):
                self.fail('invalid selection touched memory')
            r = layer.inspect_layer_registrations(no_read, no_read, selected)
            self.assertEqual(r['status'], 'invalid_layer')
            self.assertEqual(r['callbacks'], [])

    def test_layer_cli_bounds_and_exclusive_choices_before_process_access(self):
        script = Path(__file__).resolve().parents[1]/'scripts/inspect_runtime.py'
        cases = [(['--save-layer-callbacks', '11'], 'invalid choice'),
                 (['--save-layer-callbacks', '-1'], 'invalid choice'),
                 (['--save-layer-callbacks', '1', '--sample-seconds', '1'], 'one-shot'),
                 (['--save-layer-callbacks', '5', '--story-sample-seconds', '1'], 'one-shot'),
                 (['--save-layer-callbacks', '1', '--save-layer-callbacks', '1'], 'distinct'),
                 (['--save-layer-callbacks', '8', '--save-postload-callbacks'], 'already selects')]
        for arguments, message in cases:
            r = subprocess.run([sys.executable, '-B', str(script), '0', '--output', 'unused.json']+
                               arguments, capture_output=True, text=True)
            self.assertEqual(r.returncode, 2, arguments)
            self.assertIn(message, r.stderr)
            self.assertNotIn('OpenProcess', r.stderr)

    def test_one_shot_cli_guard_before_process_access(self):
        script = Path(__file__).resolve().parents[1]/'scripts/inspect_runtime.py'
        for sampling in ('--sample-seconds', '--story-sample-seconds'):
            r = subprocess.run([sys.executable, '-B', str(script), '0', '--output', 'unused.json',
                                '--save-postload-callbacks', sampling, '1'], capture_output=True, text=True)
            self.assertEqual(r.returncode, 2)
            self.assertIn('POSTLOAD catalogue requires a one-shot', r.stderr)
            self.assertNotIn('OpenProcess', r.stderr)


def main_first_fixture():
    memory = fixture()
    entry = bytearray(memory[0x2100 + 32])
    struct.pack_into('<I', entry, 16, 0x3100)
    memory[0x2100 + 32] = bytes(entry)
    shape = bytearray(memory[0x3100])
    struct.pack_into('<II', shape, 0x1c, 1, layer._name_hash('LAYER_INIT'))
    memory[0x3100] = bytes(shape)
    memory[0x7000] = words(layer.MAIN_FIRST_TABLE, layer._name_hash('GAME_MAIN_FIRST'), 0)
    memory[layer.MAIN_FIRST_TABLE] = words(0x48be70, layer.MAIN_FIRST_READER)
    return memory


class MainFirstTests(unittest.TestCase):
    def test_exact_init_registration_is_classified_without_execution_proof(self):
        result, _ = run(main_first_fixture(), selected=1)
        self.assertEqual(result['status'], 'observed_registrations')
        self.assertEqual(result['main_first_slots'], [0])
        self.assertTrue(result['callbacks'][0]['main_first_reader'])
        self.assertFalse(result['callbacks'][0]['application_reader'])
        self.assertFalse(result['execution_order_verified'])
        self.assertFalse(result['loaded_world_verified'])

    def test_changed_identifier_priority_or_reader_refuses_whole_catalogue(self):
        for address, raw in ((0x7000, words(layer.MAIN_FIRST_TABLE, 1234, 0)),
                             (0x7000, words(layer.MAIN_FIRST_TABLE,
                                            layer._name_hash('GAME_MAIN_FIRST'), 0xffffffff)),
                             (layer.MAIN_FIRST_TABLE, words(0x48be70, 0x500000))):
            memory = main_first_fixture(); memory[address] = raw
            result, _ = run(memory, selected=1)
            self.assertEqual(result['status'], 'changed_main_first_registration')
            self.assertEqual(result['callbacks'], [])
            self.assertEqual(result['main_first_slots'], [])

    def test_same_known_reader_in_unrelated_layer_is_not_accepted_as_init(self):
        memory = fixture()
        memory[0x7000] = words(layer.MAIN_FIRST_TABLE, layer._name_hash('GAME_MAIN_FIRST'), 0)
        memory[layer.MAIN_FIRST_TABLE] = words(0x48be70, layer.MAIN_FIRST_READER)
        result, _ = run(memory)
        self.assertEqual(result['status'], 'changed_main_first_registration')
        self.assertEqual(result['main_first_slots'], [])

    def test_closing_change_clears_recognized_slot(self):
        memory = main_first_fixture()
        def mutate(at, size, calls):
            if at == 0x7000 and calls.count((at, size)) == 2:
                return words(layer.MAIN_FIRST_TABLE, 1234, 0)
        result, _ = run(memory, mutate, selected=1)
        self.assertEqual(result['status'], 'changed_during_read')
        self.assertEqual(result['callbacks'], [])
        self.assertEqual(result['main_first_slots'], [])

    def test_absent_registration_does_not_synthesize_a_slot(self):
        result, _ = run(fixture())
        self.assertEqual(result['status'], 'observed_registrations')
        self.assertEqual(result['main_first_slots'], [])


if __name__ == '__main__':
    unittest.main()
