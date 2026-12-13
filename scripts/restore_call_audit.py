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
    request = False
    for line in text.splitlines():
        if line.startswith('restore_hook enabled='):
            match = re.fullmatch(r'restore_hook enabled=1 limit=(\d+)( point=request)?', line, re.ASCII)
            if not match or limit is not None:
                raise ValueError('invalid restore hook start')
            request = bool(match[2])
            limit = int(match[1])
            if str(limit) != match[1] or not 1 <= limit <= 16:
                raise ValueError('invalid restore capture limit')
        elif line.startswith(('restore_call', 'restore_request')):
            match = (REQUEST if request else CALL).fullmatch(line)
            if not match or limit is None:
                raise ValueError('invalid restore call record')
            fields = list(map(int, match.groups()))
            if request and fields.pop(5) > 0xffffffff:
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
            results[str(value)] = results.get(str(value), 0)+1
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
