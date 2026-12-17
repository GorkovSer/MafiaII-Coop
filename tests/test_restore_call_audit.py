"""Synthetic log validation; original AL and hook restoration are not gameplay."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from restore_call_audit import inspect_restore_calls, MAX_BYTES

START = 'restore_hook enabled=1 limit=8\n'
STOP = 'restore_hook restored=1 captured=1\n'


def call(sequence=1, entered=10, returned=20, owner=1, result=1):
    return (f'restore_call sequence={sequence} entered_ms={entered} returned_ms={returned} '
            f'thread=23 id=123456 result={result} owner_match={owner} '
            'world_verified=0 checkpoint_verified=0\n')


class RestoreLogTests(unittest.TestCase):
    def test_chain_rows_are_bounded_separate_and_not_authority(self):
        start = START.rstrip() + ' point=chain\n'
        row = call().replace('restore_call', 'restore_request').replace(
            'result=1', 'mode=2 operation_present=1')
        def phase(i):
            return (f'attempt_trace local=1 phase={i} mode=2 '
                    'world_verified=0 checkpoint_verified=0\n')
        text = (start + phase(1) + row + ''.join(phase(i) for i in range(2, 7)) +
                call(sequence=2) + phase(7) + phase(8) + STOP.replace('=1\n', '=2\n'))
        result = inspect_restore_calls(text)
        self.assertEqual(result['phase_counts']['8'], 1)
        self.assertEqual(result['operation_presence_counts'], {'1': 1})
        self.assertEqual(result['result_counts'], {'1': 1})
        self.assertFalse(result['host_attempt_verified'] or result['gameplay_accepted'])
        self.assertNotIn('123456', str(result))
        for bad in (text.replace(phase(3), ''), text.replace(phase(6), phase(6)*2),
                    text.replace(phase(7), phase(7).replace('local=1', 'local=2')),
                    text.replace(phase(7), phase(7).replace('mode=2', 'mode=1')),
                    text.replace('local=1', 'local=01'), text.replace(' point=chain', ''),
                    text + phase(7), text.replace(phase(8), (phase(6)+phase(7))*65)):
            with self.assertRaises(ValueError):
                inspect_restore_calls(bad)

    def test_request_is_not_backend_or_host_authority(self):
        start = START.rstrip() + ' point=request\n'
        row = call().replace('restore_call', 'restore_request').replace(
            'result=1', 'mode=4294967295 operation_present=0')
        r = inspect_restore_calls(start+row+STOP)
        self.assertEqual(r['operation_presence_counts'], {'0': 1})
        self.assertNotIn('result_counts', r)
        self.assertFalse(r['backend_read_verified'] or r['host_attempt_verified'])
        self.assertNotIn('123456', str(r))
        self.assertNotIn('4294967295', str(r))
        for bad in (START+row, start+call(), start+row.replace('7295', '7296'),
                    start+row.replace('present=0', 'present=2'), start+row.replace('mode=4', 'mode=04')):
            with self.assertRaises(ValueError):
                inspect_restore_calls(bad+STOP)

    def test_observation_does_not_claim_world_or_process_acceptance(self):
        r = inspect_restore_calls(START+call()+STOP)
        self.assertEqual(r['capture_count'], 1)
        self.assertEqual(r['durations_ms'], [10])
        self.assertEqual(r['result_counts'], {'1': 1})
        for field in ('world_identity_verified', 'all_layers_success_verified',
                      'gameplay_accepted', 'process_exit_verified'):
            self.assertFalse(r[field])
        self.assertNotIn('id', r)
        self.assertNotIn('thread', r)
        self.assertNotIn('123456', str(r))

    def test_nonboolean_al_and_foreign_thread_are_observed_not_success(self):
        r = inspect_restore_calls(START+call(owner=0, result=255)+STOP)
        self.assertEqual(r['result_counts'], {'255': 1})
        self.assertEqual(r['foreign_thread_records'], 1)
        self.assertFalse(r['gameplay_accepted'])

    def test_original_al_zero_and_zero_duration_are_valid_observations(self):
        r = inspect_restore_calls(START+call(returned=10, result=0)+STOP)
        self.assertEqual(r['durations_ms'], [0])
        self.assertFalse(r['all_layers_success_verified'])

    def test_claimed_completion_after_stop_is_not_misreported_as_rearm(self):
        r = inspect_restore_calls(START+'restore_hook restored=1 captured=0\n'+call())
        self.assertEqual(r['records_after_stop'], 1)
        self.assertEqual(r['stop_count'], 0)
        self.assertFalse(r['process_exit_verified'])

    def test_nested_or_concurrent_completion_does_not_require_entry_order(self):
        r = inspect_restore_calls(START+call(entered=20, returned=30)+
                                 call(sequence=2, entered=10, returned=40)+
                                 'restore_hook restored=1 captured=2\n')
        self.assertEqual(r['durations_ms'], [10, 30])

    def test_missing_start_stop_records_or_foreign_slot_failure_refuses(self):
        for text in ('', START, call()+STOP, START+call(), START+STOP,
                     START+call()+'restore_hook restored=0 foreign_or_protection_failure=1\n',
                     START+START+call()+STOP, START+call()+STOP+STOP):
            with self.assertRaises(ValueError):inspect_restore_calls(text)

    def test_invalid_limits_sequences_clock_result_and_proof_flags_refuse(self):
        cases = [START.replace('limit=8', 'limit=17')+call()+STOP,
                 START+call(sequence=2)+STOP, START+call()+call()+STOP,
                 START+call(returned=9)+STOP, START+call(result=256)+STOP,
                 START+call(returned=2**64)+STOP,
                 START+call().replace('world_verified=0', 'world_verified=1')+STOP,
                 START+call().replace('thread=23', 'thread=0')+STOP,
                 START+call().replace('id=123456', 'id=4294967296')+STOP,
                 START+call().replace('sequence=1', 'sequence=01')+STOP,
                 START+call().replace('sequence=1', 'sequence=\u0661')+STOP,
                 START.replace('limit=8', 'limit=08')+call()+STOP,
                 START+call()+STOP.replace('captured=1', 'captured=01')]
        for text in cases:
            with self.assertRaises(ValueError):inspect_restore_calls(text)

    def test_budget_and_partial_record_refuse_but_zero_calls_can_restore(self):
        with self.assertRaises(ValueError):inspect_restore_calls('x'*(MAX_BYTES+1))
        with self.assertRaises(ValueError):inspect_restore_calls(START+call()[:-10]+STOP)
        for truncated in ('restore_call', 'restore_hook', 'restore_stop', 'restore_unknown'):
            with self.assertRaises(ValueError):inspect_restore_calls(START+truncated+'\n'+STOP)
        r = inspect_restore_calls(START+'restore_hook restored=1 captured=0\n')
        self.assertEqual(r['capture_count'], 0)
        self.assertFalse(r['gameplay_accepted'])


if __name__ == '__main__':
    unittest.main()
