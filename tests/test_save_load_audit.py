"""Synthetic source only; actual logs remain private."""
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import save_load_audit as audit

HOOK = 'save_load_hook enabled=1 limit=8\n'


def call(sequence=1, result=0, thread=7, owner=1, ms=100):
    return (f'save_load_call sequence={sequence} ms={ms} thread={thread} id=1 '
            f'result={result} owner_match={owner} world_verified=0 checkpoint_verified=0\n')


def event(kind, count=1, thread=7):
    return f'observer=load_{kind} value={count} thread={thread} detail=0\n'


class SaveLoadAuditTests(unittest.TestCase):
    def test_success_is_only_candidate(self):
        result = audit.audit(HOOK+call()+event('started')+event('finished'))
        self.assertEqual(result['candidate_complete_pairs'], 1)
        self.assertFalse(result['loaded_world_verified'])
        self.assertFalse(result['checkpoint_verified'])
        self.assertFalse(result['complete_event_stream_proven'])
        self.assertFalse(result['restoration_observed'])

    def test_failed_retries_cancel_then_recovery(self):
        text = HOOK+''.join(call(i, -3, ms=i*100) for i in range(1, 5))
        text += 'observer=no_game_tick value=1 thread=7 detail=0\n'
        text += call(5, ms=500)+event('started')+event('finished')
        result = audit.audit(text)
        self.assertEqual(result['read_returns_nonzero'], 4)
        self.assertEqual(result['load_starts'], 1)
        self.assertEqual(result['candidate_complete_pairs'], 1)

    def test_nonzero_foreign_thread_or_reused_read_never_binds(self):
        for candidate in (call(result=-2), call(owner=0), call(thread=9)):
            with self.subTest(candidate=candidate):
                r = audit.audit(HOOK+candidate+event('started')+event('finished'))
                self.assertEqual(r['candidate_complete_pairs'], 0)
                self.assertEqual(r['unmatched_load_starts'], 1)
        r = audit.audit(HOOK+call()+event('started')+event('finished')+
                        event('started', 2)+event('finished', 2))
        self.assertEqual(r['candidate_complete_pairs'], 1)
        self.assertEqual(r['unmatched_load_starts'], 1)

    def test_latest_failed_or_foreign_read_invalidates_pending(self):
        for second in (call(2, -3), call(2, owner=0), call(2, thread=9)):
            r = audit.audit(HOOK+call()+second+event('started')+event('finished'))
            self.assertEqual(r['candidate_complete_pairs'], 0)

    def test_restored_original_load_remains_unmatched(self):
        text = HOOK+call()+event('started')+event('finished')
        text += 'save_load_stop requested=1\nsave_load_hook restored=1 captured=1\n'
        text += event('started', 2)+event('finished', 2)
        r = audit.audit(text)
        self.assertTrue(r['restoration_observed'])
        self.assertEqual(r['candidate_complete_pairs'], 1)
        self.assertEqual(r['unmatched_load_starts'], 1)

    def test_single_claim_may_finish_after_stop_snapshot(self):
        for count in (0, 1):
            r = audit.audit(HOOK+f'save_load_hook restored=1 captured={count}\n'+call())
            self.assertEqual(r['captures_after_restore'], 1)
            self.assertEqual(r['candidate_read_load_associations'], 0)
        with self.assertRaises(ValueError):
            audit.audit(HOOK+'save_load_hook restored=1 captured=0\n'+call()+call(2))

    def test_foreign_restore_failure_never_claims_success(self):
        text = HOOK+call()+'save_load_hook restored=0 foreign_or_protection_failure=1\n'
        r = audit.audit(text+event('started')+event('finished'))
        self.assertTrue(r['restoration_failed'])
        self.assertFalse(r['restoration_observed'])
        self.assertEqual(r['candidate_complete_pairs'], 0)

    def test_open_and_interrupted_loads_are_not_completed_pairs(self):
        r = audit.audit(HOOK+call()+event('started'))
        self.assertTrue(r['load_open_at_eof'])
        self.assertEqual(r['candidate_complete_pairs'], 0)
        r = audit.audit(HOOK+call()+event('started')+call(2)+event('started', 2)+event('finished'))
        self.assertEqual(r['abandoned_load_starts'], 1)
        self.assertEqual(r['unmatched_load_finishes'], 1)
        self.assertEqual(r['candidate_complete_pairs'], 0)
        r = audit.audit(HOOK+call()+event('started')+event('finished', thread=9))
        self.assertEqual(r['candidate_complete_pairs'], 0)

    def test_malformed_or_unsupported_known_rows_refused(self):
        bad = [call().replace('sequence=1', 'sequence=2'),
               call().replace('world_verified=0', 'world_verified=1'),
               call().replace('owner_match=1', 'owner_match=2'),
               call().replace('thread=7', 'thread=0'),
               call().replace('result=0', 'result=-0'),
               call().replace('result=0', 'result=2147483648'),
               call().replace('ms=100', 'ms=18446744073709551616'),
               call().replace('id=1', 'id=1 id=1'),
               call().replace(' id=1', ''), 'save_load_future value=1\n',
               call().replace(' ms=', '\u00a0ms='),
               'observer=load_startedBAD value=1 thread=7 detail=0\n',
               event('started', 2), event('finished', 2),
               'save_load_hook restored=1 captured=2\n',
               'save_load_stop requested=0\n']
        for row in bad:
            with self.subTest(row=row), self.assertRaises(ValueError):
                audit.audit(HOOK+row)
        for text in (call(), event('started')+HOOK, HOOK+HOOK, HOOK.replace('limit=8', 'limit=17')):
            with self.assertRaises(ValueError):
                audit.audit(text)

    def test_budget_clock_and_duplicate_closure(self):
        with self.assertRaises(ValueError):
            audit.audit(HOOK.replace('limit=8', 'limit=1')+call()+call(2))
        with self.assertRaises(ValueError):
            audit.audit(HOOK+call()+call(2, ms=99))
        with self.assertRaises(ValueError):
            audit.audit(HOOK+'save_load_hook restored=1 captured=0\n'*2)
        with self.assertRaises(ValueError):
            audit.audit(HOOK+'save_load_stop requested=1\n'*2)

    def test_whole_source_digest_bom_utf8_and_bounded_reads(self):
        raw = ('\ufeffunrelated русский\n'+HOOK+call()+'tail\n').encode()
        class Bounded(io.BytesIO):
            def readline(self, size=-1):
                self.assert_size(size)
                return super().readline(size)
            @staticmethod
            def assert_size(size):
                assert size == audit.MAX_LINE_BYTES+1
        r = audit.audit_stream(Bounded(raw))
        self.assertEqual(r['source_sha256'], hashlib.sha256(raw).hexdigest())
        self.assertEqual(r['source_bytes'], len(raw))
        with self.assertRaises(UnicodeError):
            audit.audit_stream(io.BytesIO(HOOK.encode()+b'bad\xff\n'))
        with mock.patch.object(audit, 'MAX_SCAN_BYTES', 16), self.assertRaises(ValueError):
            audit.audit(HOOK)
        with mock.patch.object(audit, 'MAX_LINE_BYTES', 16), self.assertRaises(ValueError):
            audit.audit(HOOK)

    def test_cli_private_exclusive_output_and_no_output_on_invalid(self):
        script = str(Path(audit.__file__))
        with tempfile.TemporaryDirectory() as folder:
            source, output = Path(folder)/'private.log', Path(folder)/'report.json'
            source.write_text(HOOK+call(), encoding='utf-8')
            before = source.read_bytes()
            cmd = [sys.executable, '-B', script, str(source), '--output', str(output)]
            result = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertNotIn('source_sha256', result.stdout)
            self.assertNotIn('calls', result.stdout)
            self.assertNotIn(folder, result.stdout)
            private = output.read_bytes()
            self.assertEqual(len(json.loads(private)['calls']), 1)
            self.assertEqual(subprocess.run(cmd, capture_output=True).returncode, 2)
            self.assertEqual(output.read_bytes(), private)
            self.assertEqual(source.read_bytes(), before)
            invalid = Path(folder)/'invalid.json'
            source.write_text(HOOK+'save_load_broken\n', encoding='utf-8')
            cmd[-1] = str(invalid)
            self.assertEqual(subprocess.run(cmd, capture_output=True).returncode, 2)
            self.assertFalse(invalid.exists())


if __name__ == '__main__':
    unittest.main()
