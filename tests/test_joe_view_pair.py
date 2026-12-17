"""Dev-only: python tests/test_joe_view_pair.py <built joe_view_peer executable>.

Two actual, separate ENet processes communicate over IPv4 loopback. All Joe
samples are synthetic. This does not start the game, apply a guest objective,
establish a common world, or verify a two-PC session. No third-party Python.
"""
from pathlib import Path
import queue
import re
import socket
import subprocess
import sys
import tempfile
import threading
import time


class Peer:
    def __init__(self, exe, directory, role, port):
        self.control = directory / f'{role}.txt'
        self.control.write_bytes(b'quiet\n')
        self.role, self.lines, self.out = role, [], queue.Queue()
        self.p = subprocess.Popen([str(exe), role, str(port), self.control.name], cwd=directory,
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                  text=True, encoding='utf-8', errors='replace')
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        with self.p.stdout as pipe:
            for line in pipe:
                self.out.put(line.rstrip('\r\n'))
        self.out.put(None)

    def wait(self, pattern, timeout=7):
        deadline = time.monotonic() + timeout
        while True:
            try:
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    raise queue.Empty
                line = self.out.get(timeout=remaining)
            except queue.Empty:
                line = None
            if line is None:
                raise AssertionError(f'{self.role}: missing {pattern!r}; tail={self.lines[-12:]}')
            self.lines.append(line)
            if line.startswith(('event=reject_', 'event=timeout', 'event=foreign_peer_refused')):
                raise AssertionError(f'{self.role}: unexpected transport fault {line}')
            match = re.fullmatch(pattern, line)
            if match:
                return match

    def set(self, token):
        tmp = self.control.with_suffix('.new')
        tmp.write_bytes(token.encode('ascii')+b'\n')
        # The child reads and closes a tiny file each pass; a Windows CRT handle
        # can temporarily deny replace until fclose. Never expose partial input.
        deadline = time.monotonic()+2
        while True:
            try:
                tmp.replace(self.control)
                return
            except PermissionError:
                if time.monotonic() >= deadline:
                    raise
                time.sleep(.015)

    def phase(self, token):
        self.set(token)
        self.wait('phase='+token)

    def stop(self):
        self.set('stop')
        line = self.wait(r'summary (.*)').group(1)
        if self.p.wait(timeout=3):
            raise AssertionError(f'{self.role} did not exit cleanly')
        return dict((key, int(value)) for key, value in (part.split('=') for part in line.split()))

    def cleanup(self):
        if self.p.poll() is None:
            self.set('stop')
            try:
                self.p.wait(timeout=2)
            except subprocess.TimeoutExpired:
                self.p.terminate()
                self.p.wait(timeout=3)


def check(exe):
    peers = []
    with tempfile.TemporaryDirectory(prefix='mafia-joe-peer-') as temporary:
        d = Path(temporary)
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
            probe.bind(('127.0.0.1',0))
            port = probe.getsockname()[1]

        def make(role):
            p = Peer(exe, d, role, port)
            peers.append(p)
            return p

        def open_guest(host):
            guest = make('guest-on')
            guest.wait('event=ready_guest')
            nonce = int(guest.wait(r'scope=([1-9][0-9]*)').group(1))
            # This is the answer to a real poll, not merely 'we slept and saw
            # no output'. A view cached before the peer arrived must stay hidden.
            guest.sid = guest.wait(r'joe_host_scope session_id=([0-9a-f]{16}) connection_generation=1 ms=[0-9]+').group(1)
            guest.wait(r'answered=[1-9][0-9]* status=0 load_floor=0')
            assert not any(l.startswith('joe_host_observation status=') for l in guest.lines)
            host.wait('event=ready_host')
            return guest, nonce

        def row(guest, status, load):
            # Exact row from the same native formatter the Windows launcher reads.
            ttl = int(guest.wait(f'joe_host_observation status={status} load_starts={load} '
                f'session_id={guest.sid} connection_generation=1 spectator_only=1 '
                r'shared_attempt_verified=0 guest_applied=0 ms=[0-9]+ valid_for_ms=([0-9]+)').group(1))
            assert (ttl==0 if status=='withdrawn' else 0<ttl<=1000), (status, ttl)

        try:
            host = make('host-on')
            host.wait('event=listening')
            host.phase('old')          # pre-join producer row must not cross
            host.phase('quiet')
            g, nonce1 = open_guest(host)
            for token, status, load in [('active','active',41), ('done','done',41), ('withdraw','withdrawn',41),
                                        ('replay','active',42), ('failed','failed',42)]:
                host.phase(token)
                row(g,status,load)
            host.phase('quiet')        # no more producer samples
            row(g,'withdrawn',42)
            host.phase('after')
            row(g,'active',43)
            host.phase('quiet')
            first = g.stop()
            assert first['connections']==first['scopes']==first['stopped']==1 and first['world_seen']==0
            host.wait('event=disconnected')

            g, nonce2 = open_guest(host)
            assert nonce2 != nonce1, 'reconnected guest reused a previous connection scope'
            host.phase('fresh')
            row(g,'done',43)
            second = g.stop()
            assert second['connections']==second['scopes']==second['stopped']==1 and second['world_seen']==0
            host.wait('event=disconnected')

            off = make('guest-off')     # host keeps producing; same negotiated capabilities
            host.wait('event=ready_host')
            off.wait('event=ready_guest')
            off.wait('pose_link_lively=1')  # active traffic, not silence due to a broken connection
            disabled = off.stop()
            assert disabled == dict(connections=1, scopes=0, rows=0, positive=0, requests=0,
                                    nonce_present=0, world_seen=0, stopped=1), disabled
            host.wait('event=disconnected')
            hs = host.stop()
            assert hs['connections']==3 and hs['stopped']==1 and hs['world_seen']==0, hs
            # A separate new host supplies synthetic observations locally, but has NOT granted
            # permission to share them. A subscribed guest must learn no status or load.
            private = make('host-off')
            private.wait('event=listening')
            subscribed = make('guest-on')
            subscribed.wait('event=ready_guest')
            subscribed.wait(r'scope=[1-9][0-9]*')
            private.wait('event=ready_host')
            private.phase('active')
            subscribed.wait('pose_link_lively=1')
            private.phase('fresh')
            subscribed.wait('pose_link_lively=2')
            silent = subscribed.stop()
            assert silent['connections']==silent['scopes']==silent['stopped']==1 and silent['requests']>=1
            assert silent['world_seen']==silent['positive']==0, silent
            assert not any('joe_host_observation ' in l and 'status=withdrawn load_starts=0 ' not in l
                           for l in subscribed.lines), subscribed.lines
            private.wait('event=disconnected')
            neither = make('guest-off')
            neither.wait('event=ready_guest')
            neither.wait('pose_link_lively=1')
            assert neither.stop()==disabled
            private.wait('event=disconnected')
            assert private.stop()['connections']==2
            print('PASS real ENet/IPv4 loopback, separate fixture processes: host started solo; guest saw '
                  'ACTIVE/DONE, withdrawal, next local load ACTIVE/FAILED and stale sample disappear; '
                  'reconnect/new scope and fresh-only display; all four host/share and guest/view consent pairs '
                  'kept normal poses, only both enabled produced positive objective rows. '
                  'Synthetic host observations, no shared objective or game execution.')
        finally:
            for p in reversed(peers):
                p.cleanup()


if __name__ == '__main__':
    if not __debug__:
        raise SystemExit('Run without -O: assertions are required.')
    if len(sys.argv) != 2:
        raise SystemExit(__doc__.splitlines()[0])
    check(Path(sys.argv[1]).resolve(strict=True))
