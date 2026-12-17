"""Validate bounded restore-call observations, never world readiness."""
import argparse
import json
from pathlib import Path
import re

MAX_BYTES = 1024 * 1024
CALL = re.compile(r'restore_call sequence=(\d+) entered_ms=(\d+) returned_ms=(\d+) '
                  r'thread=(\d+) id=(\d+) result=(\d+) owner_match=([01]) '
                  r'world_verified=0 checkpoint_verified=0', re.ASCII)


REQUEST = re.compile(r'restore_request sequence=(\d+) entered_ms=(\d+) returned_ms=(\d+) '
                     r'thread=(\d+) id=(\d+) mode=(\d+) operation_present=([01]) owner_match=([01]) '
                     r'world_verified=0 checkpoint_verified=0', re.ASCII)


TRACE = re.compile(r'attempt_trace local=([1-9]\d?) phase=([0-9]) mode=([012]) '
                   r'world_verified=0 checkpoint_verified=0', re.ASCII)


def inspect_restore_calls(text):
    """No raw IDs, thread IDs, timestamps or paths escape this summary.

    The native wrapper records after original return. Claimed records may finish
    after Stop; concurrent/nested completion order is not entry order. Caller
    separately checks the actual scene, original profile and process exits.
    """
    if len(text.encode('utf-8')) > MAX_BYTES:
        raise ValueError('restore log exceeds budget')
    limit, restored, captured = None, False, None
    rows, durations, results = [], [], {}
    late = foreign = 0
    request = chain = False
    operations = {}
    phases = {}
    trace_count = local = phase = mode = 0
    allowed = {0: (1,), 1: (0, 2), 2: (0, 3), 3: (0, 4), 4: (0, 5),
               5: (0, 6), 6: (0, 7), 7: (0, 6, 8, 9), 8: (0,), 9: (0,)}
    for line in text.splitlines():
        if line.startswith('restore_hook enabled='):
            match = re.fullmatch(r'restore_hook enabled=1 limit=(\d+)(?: point=(request|chain))?', line, re.ASCII)
            if not match or limit is not None:
                raise ValueError('invalid restore hook start')
            request = match[2] == 'request'
            chain = match[2] == 'chain'
            limit = int(match[1])
            if str(limit) != match[1] or not 1 <= limit <= 16:
                raise ValueError('invalid restore capture limit')
        elif line.startswith('attempt_trace'):
            trace = TRACE.fullmatch(line)
            if not chain or not trace or trace_count >= 128 or restored:
                raise ValueError('invalid attempt trace')
            generation, new_phase, new_mode = map(int, trace.groups())
            if (new_phase not in allowed[phase] or generation > limit or
                    (new_phase == 1 and (generation <= local or not new_mode)) or
                    (new_phase != 1 and generation != local) or
                    (new_phase == 0 and new_mode) or
                    (new_phase > 1 and new_mode != mode)):
                raise ValueError('invalid attempt transition')
            local, phase, mode = generation, new_phase, new_mode
            trace_count += 1
            phases[str(phase)] = phases.get(str(phase), 0) + 1
        elif line.startswith(('restore_call', 'restore_request')):
            is_request = request or (chain and line.startswith('restore_request'))
            match = (REQUEST if is_request else CALL).fullmatch(line)
            if not match or limit is None:
                raise ValueError('invalid restore call record')
            fields = list(map(int, match.groups()))
            if is_request and fields.pop(5) > 0xffffffff:
                raise ValueError('invalid request mode')
            sequence, entered, returned, thread, id_, value, owner = fields
            if any(str(int(value)) != value for value in match.groups()):
                raise ValueError('noncanonical restore integer')
            if (sequence != len(rows)+1 or sequence > limit or
                    not 0 <= entered <= returned <= 0xffffffffffffffff or
                    not 0 < thread <= 0xffffffff or not 0 <= id_ <= 0xffffffff or value > 255):
                raise ValueError('invalid restore call bounds')
            rows.append(sequence)
            durations.append(returned-entered)
            counts = operations if chain and is_request else results
            counts[str(value)] = counts.get(str(value), 0)+1
            foreign += not owner
            late += restored
        elif line.startswith('restore_hook restored='):
            match = re.fullmatch(r'restore_hook restored=1 captured=(\d+)', line, re.ASCII)
            if not match or limit is None or restored:
                raise ValueError('restore slot restoration not established')
            captured = int(match[1])
            if str(captured) != match[1] or captured > limit:
                raise ValueError('invalid restore stop count')
            restored = True
        elif line.startswith('restore_stop'):
            if line != 'restore_stop requested=1':
                raise ValueError('invalid restore stop request')
        elif line.startswith('restore_'):
            raise ValueError('unknown restore observation record')
    if limit is None or not restored or captured > len(rows):
        raise ValueError('incomplete restore observation')
    summary = dict(schema=1, status='observed_call_bounds', capture_count=len(rows),
                hook_restored=True, stop_count=captured, records_after_stop=late,
                foreign_thread_records=foreign, result_counts=results,
                durations_ms=durations, process_exit_verified=False,
                world_identity_verified=False, all_layers_success_verified=False,
                gameplay_accepted=False)
    if chain:
        # Count reducer rows only. In a mixed log, records may have been lost
        # outside of this grammar, including SAVE reads; no proof is inferred.
        summary.update(schema=3, status='observed_local_chain_rows',
                       operation_presence_counts=operations, phase_counts=phases,
                       host_attempt_verified=False, backend_read_verified=False)
    if request:
        summary.update(schema=2, status='observed_request_bounds',
                       operation_presence_counts=summary.pop('result_counts'),
                       backend_read_verified=False, host_attempt_verified=False)
    return summary


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    args = parser.parse_args()
    try:
        if args.log.stat().st_size > MAX_BYTES:
            raise ValueError('restore log exceeds budget')
        print(json.dumps(inspect_restore_calls(args.log.read_text(encoding='utf-8-sig')), indent=2))
    except (OSError, ValueError) as error:
        parser.exit(1, f'Restore observation refused: {error}\n')
