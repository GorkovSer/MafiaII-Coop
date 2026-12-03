"""Bounded offline SAVE-call evidence audit. Never grants world authority."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import re

MAX_SCAN_BYTES = 64 * 1024 * 1024
MAX_LINE_BYTES = 4096


def _fields(line, names, signed=()):
    result = {}
    for item in line.split()[1:]:
        key, separator, value = item.partition('=')
        pattern = r'-?(0|[1-9][0-9]*)' if key in signed else r'(0|[1-9][0-9]*)'
        if not separator or key in result or not re.fullmatch(pattern, value, re.ASCII):
            raise ValueError('invalid or duplicate SAVE diagnostic field')
        number = int(value)
        lo, hi = ((-(1 << 31), (1 << 31)-1) if key in signed else
                  (0, (1 << (64 if key == 'ms' else 32))-1))
        if str(number) != value or not lo <= number <= hi:
            raise ValueError('SAVE diagnostic integer overflow')
        result[key] = number
    if result.keys() != set(names.split()):
        raise ValueError('unexpected SAVE diagnostic fields')
    return result


def audit_stream(source):
    """Scan all UTF-8 source bytes; retain at most sixteen private call records.

    File order is only observed log order, not an atomic engine snapshot or a
    cross-thread causal clock. Missing/contended records remain possible.
    """
    digest = hashlib.sha256()
    size = 0
    limit = None
    calls = []
    pending = None
    open_load = None
    started = finished = associated = paired = 0
    unmatched_starts = unmatched_finishes = abandoned = 0
    stop_requested = False
    restored = False
    restore_failed = False
    restore_count = None
    late_calls = 0
    last_ms = None
    for line_number in range(1, MAX_SCAN_BYTES + 2):
        raw = source.readline(MAX_LINE_BYTES + 1)
        if not raw:
            break
        if len(raw) > MAX_LINE_BYTES:
            raise ValueError('SAVE source line exceeds budget')
        size += len(raw)
        if size > MAX_SCAN_BYTES:
            raise ValueError('SAVE source exceeds scan budget')
        digest.update(raw)
        line = raw.decode('utf-8', errors='strict').rstrip('\r\n')
        if line_number == 1:
            line = line.removeprefix('\ufeff')
        prefix = line.split(maxsplit=1)[0] if line else ''
        known_load = line.startswith(('observer=load_started', 'observer=load_finished'))
        if (line.startswith('save_load') or known_load) and not line.isascii():
            raise ValueError('non-ASCII diagnostic record')
        if known_load and prefix not in ('observer=load_started', 'observer=load_finished'):
            raise ValueError('malformed load observer prefix')
        if line.startswith('save_load'):
            if prefix == 'save_load_hook':
                if 'enabled=' in line:
                    row = _fields(line, 'enabled limit')
                    if limit is not None or row['enabled'] != 1 or not 1 <= row['limit'] <= 16:
                        raise ValueError('duplicate or invalid SAVE capture lifetime')
                    limit = row['limit']
                elif 'foreign_or_protection_failure=' in line:
                    row = _fields(line, 'restored foreign_or_protection_failure')
                    if limit is None or restored or restore_failed or row != {
                            'restored': 0, 'foreign_or_protection_failure': 1}:
                        raise ValueError('invalid SAVE restoration failure')
                    restore_failed = True
                    pending = None
                else:
                    row = _fields(line, 'restored captured')
                    if limit is None or restored or row['restored'] != 1 or row['captured'] not in (len(calls), len(calls)+1) or row['captured'] > limit:
                        raise ValueError('invalid SAVE restoration snapshot')
                    restored = True
                    restore_count = row['captured']
                    pending = None
            elif prefix == 'save_load_stop':
                row = _fields(line, 'requested')
                if limit is None or restored or restore_failed or stop_requested or row['requested'] != 1:
                    raise ValueError('invalid SAVE stop request')
                stop_requested = True
                pending = None
            elif prefix == 'save_load_call':
                row = _fields(line, 'sequence ms thread id result owner_match world_verified checkpoint_verified',
                              signed=('result',))
                if (limit is None or len(calls) >= limit or row['sequence'] != len(calls)+1 or
                        row['thread'] == 0 or row['owner_match'] not in (0, 1) or
                        row['world_verified'] or row['checkpoint_verified'] or
                        (last_ms is not None and row['ms'] < last_ms)):
                    raise ValueError('invalid SAVE call sequence, clock or proof flags')
                if restored or restore_failed:
                    late_calls += 1
                    if late_calls > 1:
                        raise ValueError('multiple SAVE captures after stop closure')
                last_ms = row['ms']
                calls.append(row)
                pending = row if (row['result'] == 0 and row['owner_match'] and
                                  not (stop_requested or restored or restore_failed)) else None
            else:
                raise ValueError('unknown SAVE diagnostic record')
        elif prefix in ('observer=load_started', 'observer=load_finished'):
            row = _fields(line, 'value thread detail')
            if limit is None or row['thread'] == 0 or row['detail'] != 0:
                raise ValueError('invalid load observer record')
            if prefix == 'observer=load_started':
                started += 1
                if row['value'] != started:
                    raise ValueError('load-start counter discontinuity')
                if open_load is not None:
                    abandoned += 1
                match = pending is not None and pending['thread'] == row['thread']
                associated += int(match)
                unmatched_starts += int(not match)
                open_load = (row['value'], row['thread'], match)
                pending = None
            else:
                finished += 1
                if row['value'] != finished:
                    raise ValueError('load-finish counter discontinuity')
                if open_load is not None and open_load[0] == row['value'] and open_load[1] == row['thread']:
                    paired += int(open_load[2])
                else:
                    unmatched_finishes += 1
                open_load = None
    else:
        raise ValueError('SAVE source line-count budget exceeded')
    if limit is None:
        raise ValueError('no opt-in SAVE capture lifetime')
    return {
        'schema': 1, 'source_bytes': size, 'source_sha256': digest.hexdigest(),
        'source_scanned_to_eof': True, 'capture_limit': limit, 'calls': calls,
        'read_returns_zero': sum(row['result'] == 0 for row in calls),
        'read_returns_nonzero': sum(row['result'] != 0 for row in calls),
        'load_starts': started, 'load_finishes': finished,
        'candidate_read_load_associations': associated, 'candidate_complete_pairs': paired,
        'unmatched_load_starts': unmatched_starts, 'unmatched_load_finishes': unmatched_finishes,
        'abandoned_load_starts': abandoned, 'load_open_at_eof': open_load is not None,
        'stop_requested': stop_requested, 'restoration_observed': restored,
        'restoration_failed': restore_failed, 'restoration_count_snapshot': restore_count,
        'captures_after_restore': late_calls, 'loaded_world_verified': False,
        'checkpoint_verified': False, 'complete_event_stream_proven': False,
    }


def audit(text):
    return audit_stream(io.BytesIO(text.encode('utf-8')))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('--output', type=Path, help='exclusive private JSON report')
    args = parser.parse_args()
    try:
        with args.log.open('rb') as source:
            result = audit_stream(source)
        if args.output:
            with args.output.open('x', encoding='utf-8') as target:
                json.dump(result, target, indent=2)
                target.write('\n')
    except (OSError, ValueError) as error:
        parser.exit(2, f'SAVE evidence audit refused: {error}\n')
    # No private source hash/path/IDs/threads on stdout.
    print(json.dumps({key: result[key] for key in (
        'schema', 'read_returns_zero', 'read_returns_nonzero', 'load_starts', 'load_finishes',
        'candidate_complete_pairs', 'unmatched_load_starts', 'restoration_observed',
        'restoration_failed', 'loaded_world_verified', 'checkpoint_verified')}))


if __name__ == '__main__':
    main()
