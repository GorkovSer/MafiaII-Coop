"""Synthetic scheduler cases; no process, game, network or world proof."""
import math
from pathlib import Path
import sys
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from story_trace import collect_story_trace, validate_trace_options


class Clock:
    def __init__(self):
        self.now = 0.0
        self.sleeps = []

    def read(self):
        return self.now

    def sleep(self, seconds):
        self.sleeps.append(seconds)
        self.now += seconds


class TraceTests(unittest.TestCase):
    def collect(self, read=lambda: {'loaded_world_verified': False}, alive=lambda: True,
                seconds=.5, interval=100, clock=None):
        clock = clock or Clock()
        return collect_story_trace(read, alive, seconds, interval, clock.read, clock.sleep)

    def test_invalid_options_do_not_read(self):
        for seconds in (-1, 61, math.nan, math.inf):
            with self.assertRaises(ValueError):
                self.collect(seconds=seconds)
        for interval in (0, 19, 1001, 20.5):
            with self.assertRaises(ValueError):
                validate_trace_options(1, interval)

    def test_disabled_never_reads(self):
        def forbidden():
            self.fail('disabled trace accessed process')
        result = self.collect(forbidden, forbidden, seconds=0)
        self.assertEqual(result['samples'], 0)
        self.assertEqual(result['stop_reason'], 'disabled')

    def test_constant_history_retains_first_and_last(self):
        result = self.collect()
        self.assertEqual(result['samples'], 5)
        self.assertEqual([x['sample'] for x in result['transitions']], [0, 4])
        self.assertEqual(result['stop_reason'], 'duration')
        self.assertFalse(result['identity_verified'])
        self.assertFalse(result['checkpoint_mapping_verified'])

    def test_load_transition_and_unavailable_preserved(self):
        states = iter([{'status': 'menu'}, {'status': 'request'},
                       {'status': 'unavailable'}, {'status': 'game'}, {'status': 'game'}])
        result = self.collect(lambda: next(states))
        self.assertEqual([x['candidate']['status'] for x in result['transitions']],
                         ['menu', 'request', 'unavailable', 'game', 'game'])

    def test_reused_mutable_reader_cannot_rewrite_history(self):
        state = {'nested': {'number': 0}}
        def read():
            state['nested']['number'] += 1
            return state
        result = self.collect(read)
        state['nested']['number'] = 999
        self.assertEqual([x['candidate']['nested']['number'] for x in result['transitions']],
                         [1, 2, 3, 4, 5])

    def test_exit_stops_before_further_memory_read(self):
        checks = iter([True, False])
        result = self.collect(alive=lambda: next(checks))
        self.assertEqual(result['samples'], 1)
        self.assertEqual(result['stop_reason'], 'process_exited')

    def test_slow_reader_has_no_catch_up_burst(self):
        clock = Clock()
        starts = []
        def read():
            starts.append(clock.now)
            clock.now += .25
            return {'status': 'unknown'}
        result = self.collect(read, seconds=1, clock=clock)
        self.assertEqual(len(starts), 3)
        self.assertTrue(all(b-a >= .349 for a, b in zip(starts, starts[1:])))
        self.assertEqual(result['stop_reason'], 'duration')

    def test_clock_regression_closes_trace(self):
        clock = Clock()
        def read():
            clock.now -= .1
            return {'status': 'unknown'}
        result = self.collect(read, clock=clock)
        self.assertEqual(result['samples'], 1)
        self.assertEqual(result['stop_reason'], 'clock_regressed')

    def test_stationary_clock_is_bounded(self):
        clock = Clock()
        clock.sleep = lambda _: None
        result = self.collect(clock=clock)
        self.assertEqual(result['samples'], 6)
        self.assertEqual(result['stop_reason'], 'sample_limit')

    def test_max_window_is_bounded(self):
        result = self.collect(seconds=60, interval=20)
        self.assertLessEqual(result['samples'], 3001)
        self.assertLessEqual(len(result['transitions']), 2)


if __name__ == '__main__':
    unittest.main()
