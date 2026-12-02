"""Synthetic bounded-tree cases; never game-goal or checkpoint acceptance."""
from pathlib import Path
import struct
import sys
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from quest_audit import inspect_selected_quest, inspect_quest_tree, MAIN, MAIN_TABLE, SAVE_TABLE, OBJECT_TABLE, OBJECTIVE_TABLE


def node(left, parent, right, key, value, nil=0):
    return struct.pack('<5IBB2x', left, parent, right, key, value, 1, nil)


class Memory:
    def __init__(self):
        self.head, self.node, self.obj = 0x2000, 0x3000, 0x4000
        self.blocks = {
            MAIN: struct.pack('<9I', MAIN_TABLE, SAVE_TABLE, 0, 28, MAIN, 0,
                              self.head, 1, self.obj),
            self.head: node(self.node, self.node, self.node, 0, 0, 1),
            self.node: node(self.head, self.head, self.head, 123, self.obj),
            self.obj: struct.pack('<6I', OBJECT_TABLE, 0, 0, 123, 0, 2),
        }
        self.calls = 0
        self.mutate = None

    def word(self, at, offset, value):
        raw = bytearray(self.blocks[at])
        struct.pack_into('<I', raw, offset, value)
        self.blocks[at] = bytes(raw)

    def read(self, at, size):
        self.calls += 1
        if self.mutate:
            self.mutate(self, self.calls)
        raw = self.blocks.get(at)
        return raw if raw is not None and len(raw) == size else None

    def inspect(self):
        return inspect_selected_quest(self.read)


class QuestTests(unittest.TestCase):
    def objective_memory(self):
        memory = Memory()
        memory.blocks[memory.obj+0x38] = struct.pack('<3I', 0x7000, 0x7004, 0x7004)
        memory.blocks[0x7000] = struct.pack('<I', 0x8000)
        memory.blocks[0x8000] = struct.pack('<8I', OBJECTIVE_TABLE, 0, memory.obj, 1, 9, 0, 0, 0)
        return memory

    def test_objective_enum_differs_from_quest_enum(self):
        memory = self.objective_memory()
        result = inspect_quest_tree(memory.read, True)
        self.assertEqual(result['status'], 'observed_tree_candidates')
        objective = result['objects'][0]['objective_candidates'][0]
        self.assertEqual(objective['text_id_candidate'], 9)
        self.assertEqual(objective['state_label_candidate'], 'FINISHED')
        self.assertEqual(result['objects'][0]['state_label_candidate'], 'FINISHED')
        memory.word(0x8000, 12, 2)
        self.assertEqual(inspect_quest_tree(memory.read, True)['objects'][0]
                         ['objective_candidates'][0]['state_label_candidate'], 'FAILED')

    def test_objective_vector_and_parent_refuse_partial_output(self):
        for mode, expected in (('order', 'invalid_objective_vector'),
                               ('budget', 'objective_budget'), ('owner', 'unknown_objective'),
                               ('duplicate', 'unknown_objective')):
            memory = self.objective_memory()
            if mode == 'order':
                memory.word(memory.obj+0x38, 4, 0x6ffc)
            elif mode == 'budget':
                memory.word(memory.obj+0x38, 8, 0x7100)
            elif mode == 'owner':
                memory.word(0x8000, 8, 0)
            else:
                memory.blocks[memory.obj+0x38] = struct.pack('<3I', 0x7000, 0x7008, 0x7008)
                memory.blocks[0x7000] = struct.pack('<2I', 0x8000, 0x8000)
            result = inspect_quest_tree(memory.read, True)
            self.assertEqual(result['status'], expected, mode)
            self.assertEqual(result['objects'], [])

    def test_objective_reread_rejects_changed_state(self):
        memory = self.objective_memory()
        objective_reads = 0
        def read(at, size):
            nonlocal objective_reads
            if at == 0x8000:
                objective_reads += 1
                if objective_reads == 2:
                    memory.word(0x8000, 12, 2)
            return memory.read(at, size)
        result = inspect_quest_tree(read, True)
        self.assertEqual(result['status'], 'changed')
        self.assertEqual(result['objects'], [])

    def test_repeated_objective_text_id_is_not_a_unique_identity(self):
        memory = self.objective_memory()
        memory.blocks[memory.obj+0x38] = struct.pack('<3I', 0x7000, 0x7008, 0x7008)
        memory.blocks[0x7000] = struct.pack('<2I', 0x8000, 0x9000)
        memory.blocks[0x9000] = memory.blocks[0x8000]
        result = inspect_quest_tree(memory.read, True)
        self.assertEqual(result['status'], 'observed_tree_candidates')
        objectives = result['objects'][0]['objective_candidates']
        self.assertEqual([x['text_id_candidate'] for x in objectives], [9, 9])
        self.assertEqual([x['slot_candidate'] for x in objectives], [0, 1])

    def test_name_tokens_are_opaque_and_not_deduplicated(self):
        memory = self.objective_memory()
        memory.blocks[memory.obj+0x38] = struct.pack('<3I', 0x7000, 0x7008, 0x7008)
        memory.blocks[0x7000] = struct.pack('<2I', 0x8000, 0x9000)
        memory.word(0x8000, 24, 0xffffffff)
        memory.word(0x8000, 28, 0x80000001)
        memory.blocks[0x9000] = memory.blocks[0x8000]
        result = inspect_quest_tree(memory.read, True)
        children = result['objects'][0]['objective_candidates']
        self.assertEqual([x['name_token_words_candidate'] for x in children],
                         [[0xffffffff, 0x80000001]] * 2)
        self.assertFalse(result['identity_verified'])

    def test_unknown_child_state_stays_unlabelled(self):
        memory = self.objective_memory()
        memory.word(0x8000, 12, 0xffffffff)
        result = inspect_quest_tree(memory.read, True)
        self.assertIsNone(result['objects'][0]['objective_candidates'][0]['state_label_candidate'])

    def test_full_tree_without_selected_object(self):
        memory = Memory()
        memory.word(MAIN, 32, 0)
        result = inspect_quest_tree(memory.read)
        self.assertEqual(result['status'], 'observed_tree_candidates')
        self.assertEqual(result['objects'][0]['key_candidate'], 123)
        self.assertFalse(result['identity_verified'])

    def test_full_tree_count_order_cycle_and_object_integrity(self):
        for mode, expected in (('count', 'count_mismatch'), ('cycle', 'cycle'),
                               ('order', 'invalid_tree'), ('object', 'unknown_object')):
            memory = Memory()
            if mode == 'count':
                memory.word(MAIN, 28, 2)
            elif mode == 'cycle':
                memory.word(memory.node, 0, memory.node)
            elif mode == 'object':
                memory.word(memory.obj, 12, 999)
            else:
                memory.word(MAIN, 28, 2)
                memory.word(memory.node, 0, 0x5000)
                memory.blocks[0x5000] = node(memory.head, memory.node, memory.head, 1, memory.obj)
            result = inspect_quest_tree(memory.read)
            self.assertEqual(result['status'], expected, mode)
            self.assertEqual(result['objects'], [])

    def test_full_tree_reread_rejects_changed_payload(self):
        memory = Memory()
        def mutate(m, call):
            if call == 6:
                m.word(m.obj, 20, 999)
        memory.mutate = mutate
        result = inspect_quest_tree(memory.read)
        self.assertEqual(result['status'], 'changed')
        self.assertEqual(result['objects'], [])

    def test_member_is_only_a_candidate(self):
        result = Memory().inspect()
        self.assertEqual(result['status'], 'observed_selected_candidate')
        self.assertEqual(result['selected_key_candidate'], 123)
        self.assertEqual(result['selected_state_word_candidate'], 2)
        self.assertFalse(result['identity_verified'])
        self.assertFalse(result['checkpoint_mapping_verified'])

    def test_state_labels_do_not_invent_unknown_meanings(self):
        for state, label in enumerate(('IN_PROGRESS', 'TIMEOUT', 'FINISHED',
                                       'UNCOMPLETED', 'FAILED', 'CANCELED')):
            memory = Memory()
            memory.word(memory.obj, 20, state)
            self.assertEqual(memory.inspect()['selected_state_label_candidate'], label)
        memory = Memory()
        memory.word(memory.obj, 20, 0xffffffff)
        self.assertIsNone(memory.inspect()['selected_state_label_candidate'])
        result = inspect_quest_tree(memory.read)
        self.assertIsNone(result['objects'][0]['state_label_candidate'])

    def test_manager_and_owner_are_verified_before_following(self):
        for offset in (0, 4, 12, 16):
            memory = Memory()
            memory.word(MAIN, offset, 0)
            self.assertEqual(memory.inspect()['status'], 'unknown_manager')
            self.assertEqual(memory.calls, 1)

    def test_unavailable_and_truncated(self):
        memory = Memory()
        memory.blocks[MAIN] = b'bad'
        self.assertEqual(memory.inspect()['status'], 'unavailable')
        memory = Memory()
        memory.blocks[memory.node] = memory.blocks[memory.node][:-1]
        self.assertEqual(memory.inspect()['status'], 'unavailable')

    def test_budget_is_checked_before_chasing(self):
        memory = Memory()
        memory.word(MAIN, 0x1c, 129)
        self.assertEqual(memory.inspect()['status'], 'node_budget')
        self.assertEqual(memory.calls, 1)

    def test_no_selection_and_inconsistent_zero_count(self):
        memory = Memory()
        memory.word(MAIN, 0x20, 0)
        self.assertEqual(memory.inspect()['status'], 'no_selected_candidate')
        memory = Memory()
        memory.word(MAIN, 0x1c, 0)
        self.assertEqual(memory.inspect()['status'], 'inconsistent_selection')

    def test_layout_and_pointer_refusal(self):
        for value in (1, 0xfffffffc):
            memory = Memory()
            memory.word(MAIN, 0x20, value)
            self.assertEqual(memory.inspect()['status'], 'unavailable')
        memory = Memory()
        memory.word(memory.obj, 0, 0)
        self.assertEqual(memory.inspect()['status'], 'unknown_layout')

    def test_object_must_be_tree_member_with_matching_key(self):
        memory = Memory()
        memory.word(memory.node, 0x10, memory.obj+4)
        result = memory.inspect()
        self.assertEqual(result['status'], 'selection_not_in_tree')
        self.assertIsNone(result['selected_key_candidate'])
        memory = Memory()
        memory.word(memory.node, 4, 0)
        self.assertEqual(memory.inspect()['status'], 'invalid_path')

    def test_unsigned_descending_lookup(self):
        memory = Memory()
        child = 0x5000
        memory.word(MAIN, 0x1c, 2)
        memory.blocks[memory.node] = node(child, memory.head, memory.head, 100, 0x6000)
        memory.blocks[child] = node(memory.head, memory.node, memory.head, 0xfffffffe, memory.obj)
        memory.word(memory.obj, 0xc, 0xfffffffe)
        result = memory.inspect()
        self.assertEqual(result['status'], 'observed_selected_candidate')
        self.assertEqual(result['observed_path_nodes'], 2)

    def test_cycle_and_wrong_key_are_bounded(self):
        memory = Memory()
        memory.word(MAIN, 0x1c, 2)
        memory.word(memory.node, 0, memory.node)
        memory.word(memory.obj, 0xc, 999)
        self.assertEqual(memory.inspect()['status'], 'cycle')
        self.assertLess(memory.calls, 10)
        memory = Memory()
        memory.word(memory.obj, 0xc, 999)
        self.assertEqual(memory.inspect()['status'], 'selection_not_in_tree')

    def test_visible_reread_changes_return_no_candidate(self):
        for target, call, offset in (('node', 5, 12), ('head', 6, 4),
                                      ('obj', 7, 20), ('root', 8, 32)):
            memory = Memory()
            def mutate(m, index):
                if index == call:
                    at = MAIN if target == 'root' else getattr(m, target)
                    m.word(at, offset, 999)
            memory.mutate = mutate
            result = memory.inspect()
            self.assertEqual(result['status'], 'changed', target)
            self.assertIsNone(result['selected_key_candidate'])


if __name__ == '__main__':
    unittest.main()
