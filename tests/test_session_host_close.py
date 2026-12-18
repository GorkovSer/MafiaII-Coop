"""Run with the built session_peer executable (two IPv4 loopback processes).

The relay forwards only between those local peers and can discard the first
or every normal host-close datagram. It does not inject or rewrite packets.
World/pose samples are synthetic; no game, profiles, or Radmin is involved.
"""
from pathlib import Path
import select
import socket
import subprocess
import sys
import tempfile
import time


LOOPBACK = '127.0.0.1'


def is_host_close(packet):
    # The vendored ENet uses a 2-byte peer header, optional sent time, and
    # CRC32. Both disconnect APIs clear queued commands on this peer first.
    if len(packet) < 14:
        return False
    flags = int.from_bytes(packet[:2], 'big')
    offset = (4 if flags & 0x8000 else 2) + 4
    return (len(packet) == offset + 8 and (packet[offset] & 0x0f) == 4
            and packet[offset + 1] == 0xff
            and int.from_bytes(packet[offset + 4:], 'big') == 4)


def run(exe, loss):
    processes = []
    with tempfile.TemporaryDirectory(prefix='mafia-host-close-') as temporary, \
            socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as relay:
        relay.bind((LOOPBACK, 0))
        logs = {role: Path(temporary) / f'{role}.txt' for role in ('host', 'guest')}
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as reserved:
            reserved.bind((LOOPBACK, 0))
            host_at = reserved.getsockname()

        def start(role, port, milliseconds):
            with logs[role].open('wb') as output:
                child = subprocess.Popen([str(exe), role, LOOPBACK, str(port), str(milliseconds), '5'],
                                         stdout=output, stderr=subprocess.STDOUT)
            processes.append(child)
            return child

        try:
            host = start('host', host_at[1], 2000)
            # Wait for a local-scene publication, not merely process startup.
            deadline = time.monotonic() + 1.5
            while (host.poll() is None and time.monotonic() < deadline
                   and 'fixture_scene_published=1' not in logs['host'].read_text(encoding='ascii')):
                time.sleep(.01)
            assert 'fixture_scene_published=1' in logs['host'].read_text(encoding='ascii')
            assert host.poll() is None, 'host exited before guest launch'
            # A silent host can leave the last app-level deadline 10 s out.
            # Keep this specimen alive past that deadline, not only pose expiry.
            guest_milliseconds = 13_000 if loss == 'all' else 7_500
            guest = start('guest', relay.getsockname()[1], guest_milliseconds)
            guest_at = None
            closes = drops = 0
            close_at = exited_at = None
            deadline = time.monotonic() + (16 if loss == 'all' else 10)
            while time.monotonic() < deadline and (host.poll() is None or guest.poll() is None):
                if host.poll() is not None and exited_at is None:
                    exited_at = time.monotonic()
                if not select.select([relay], [], [], .01)[0]:
                    continue
                try:
                    payload, sender = relay.recvfrom(4096)
                except ConnectionResetError:
                    if host.poll() is None:
                        raise
                    continue  # Windows may report ICMP after the host socket closes.
                if sender == host_at:
                    if is_host_close(payload):
                        closes += 1
                        if close_at is None:
                            close_at = time.monotonic()
                        if loss == 'all' or (loss == 'first' and closes == 1):
                            drops += 1
                            continue
                    if guest_at is not None:
                        relay.sendto(payload, guest_at)
                elif sender[0] == LOOPBACK and (guest_at is None or sender == guest_at):
                    guest_at = sender
                    if host.poll() is None:
                        relay.sendto(payload, host_at)
            for child in processes:
                child.wait(timeout=1)
            host_log, guest_log = [logs[role].read_text(encoding='ascii') for role in ('host', 'guest')]
            assert host.returncode == guest.returncode == 0, (host_log, guest_log)
            for log, role in ((host_log, 'host'), (guest_log, 'guest')):
                assert f'event=ready_{role}' in log and 'world_seen=1 ' in log, log
                assert 'remote_fixture_seen=1 ' in log and 'rejected=0 ' in log, log
            assert closes >= 1 and exited_at is not None and close_at is not None
            assert exited_at-close_at < .9, 'closing the host waited too long for a peer'
            if loss == 'all':
                assert drops == closes and 'event=host_closed' not in guest_log, guest_log
                # Stale avatar removal must precede closing this timed-out link,
                # rather than being a side effect of stopping the fixture.
                guest_events = guest_log.splitlines()
                assert 'remote_expired_while_ready=1' in guest_events, guest_log
                assert 'event=remote_expired' in guest_events, guest_log
                link_end = next((i for i, e in enumerate(guest_events)
                                 if e in ('event=disconnected', 'event=timeout')), None)
                assert link_end is not None and guest_events.index('event=remote_expired') < link_end, guest_log
                assert 'remote_active=0' in guest_log, guest_log
            else:
                assert drops == (1 if loss == 'first' else 0), (drops, closes)
                assert guest_log.count('event=host_closed') == 1, (loss, closes, guest_log)
                assert guest_log.index('event=host_closed') < guest_log.index('event=disconnected'), guest_log
            print(f'PASS {loss}: late guest saw pose and scene; close packets={closes}, dropped={drops}; '
                  f'host exit {(exited_at-close_at)*1000:.0f} ms', flush=True)
        finally:
            for child in processes:
                if child.poll() is None:
                    child.kill()
                child.wait(timeout=2)


if __name__ == '__main__':
    peer = Path(sys.argv[1]).resolve(strict=True)
    for loss_mode in ('none', 'first', 'all'):
        run(peer, loss_mode)
