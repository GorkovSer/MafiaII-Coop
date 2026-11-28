"""Bounded passive candidate history. Never a loaded-world authorization source."""
import copy
import math
import time


def validate_trace_options(seconds, interval_ms):
    if not math.isfinite(seconds) or not 0 <= seconds <= 60:
        raise ValueError('Story sample duration must be between 0 and 60 seconds')
    if not isinstance(interval_ms, int) or not 20 <= interval_ms <= 1000:
        raise ValueError('Story sample interval must be between 20 and 1000 ms')


def collect_story_trace(read_story, alive, seconds, interval_ms=100,
                        clock=time.monotonic, sleep=time.sleep):
    """Retain changes plus first/last observations, with no catch-up read burst.

    Readers are synchronous and may miss transitions between observations. A
    retained process handle, hash validation and read-only access belong to the
    caller. No PID is reopened, no memory is written, and no event is inferred.
    """
    validate_trace_options(seconds, interval_ms)
    result = dict(schema=1, identity_verified=False, checkpoint_mapping_verified=False,
                  requested_seconds=seconds, interval_ms=interval_ms, samples=0,
                  transitions=[], stop_reason='disabled', elapsed_ms=0)
    if not seconds:
        return result
    start = clock()
    if not math.isfinite(start):
        raise ValueError('Invalid sampling clock')
    previous_time = start
    previous_state = None
    last = None
    # Absolute ceiling also bounds broken/stationary clocks in test or host.
    limit = math.ceil(seconds * 1000 / interval_ms) + 1
    result['stop_reason'] = 'sample_limit'
    for index in range(limit):
        now = clock()
        if not math.isfinite(now) or now < previous_time:
            result['stop_reason'] = 'clock_regressed'
            break
        previous_time = now
        result['elapsed_ms'] = round((now - start) * 1000, 3)
        if now - start >= seconds:
            result['stop_reason'] = 'duration'
            break
        if not alive():
            result['stop_reason'] = 'process_exited'
            break
        state = copy.deepcopy(read_story())
        last = dict(sample=index, elapsed_ms=result['elapsed_ms'], candidate=state)
        result['samples'] += 1
        if state != previous_state or not result['transitions']:
            result['transitions'].append(last)
        previous_state = state
        after = clock()
        if not math.isfinite(after) or after < previous_time:
            result['stop_reason'] = 'clock_regressed'
            break
        previous_time = after
        result['elapsed_ms'] = round((after - start) * 1000, 3)
        remaining = seconds - (after - start)
        if remaining <= 0:
            result['stop_reason'] = 'duration'
            break
        sleep(min(interval_ms / 1000, remaining))
    if last and (not result['transitions'] or result['transitions'][-1]['sample'] != last['sample']):
        result['transitions'].append(last)
    return result
