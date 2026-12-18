"""Private cross-PC control run. A matched delivery is never a game-state grant.

Only anonymous verdicts leave the program. Clocks from different processes are
never compared. Supply the ZIP hash independently of the inspected run/ZIP.
"""
import argparse
from bisect import bisect_left
from dataclasses import dataclass, field
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import zipfile

GAME = bytes.fromhex("16c79a3be483e582719e43d7b451e887e89414be81ca7ecfc0536dd8185e6c2f")
HEX = r"[0-9a-f]"
U = r"(?:0|[1-9][0-9]*)"
NET = re.compile(rf"network=([a-z_]+) thread=({U}) sent=({U}) received=({U}) ms=({U}) utc_ms=({U})")
LINK = re.compile(rf"joe_pair_link role=(host|guest) session=({HEX}{{16}}) nonce=({HEX}{{16}}) generation=({U}) build=({HEX}{{64}}) ms=({U})")
TERM = re.compile(rf"joe_pair_terminal role=(host|guest) request=({U}) host_load=({U}) status=(done|failed) ms=({U})")
LOCAL = re.compile(rf"joe_local_observation status=(active|done|failed|withdrawn) load_starts=({U}) observer_only=1 shared_attempt_verified=0 guest_applied=0 ms=({U})")
REMOTE = re.compile(rf"joe_host_observation status=(active|done|failed|withdrawn) load_starts=({U}) session_id=({HEX}{{16}}) connection_generation=({U}) spectator_only=1 shared_attempt_verified=0 guest_applied=0 ms=({U}) valid_for_ms=({U})")
LIFE = re.compile(rf"observer=([a-z_]+) value=({U}) thread=({U}) detail=({U})")
SCOPE = re.compile(rf"joe_host_scope session_id=({HEX}{{16}}) connection_generation=({U}) ms=({U})")
MAX64, MAX32 = 2**64-1, 2**32-1
CLOSE = {"disconnected", "timeout", "host_closed", "retry_refused", "stopped", "reject_wire",
         "reject_identity", "reject_welcome", "reject_compatibility", "reject_phase", "reject_world"}


def check(ok, reason):
    if not ok:
        raise ValueError(reason)


def number(text, maximum=MAX64, positive=False):
    check(len(text) <= 20 and int(text) <= maximum and (not positive or int(text)), "invalid numeric evidence")
    return int(text)


def unique_fields(pairs):
    result = dict(pairs)
    check(len(result) == len(pairs), "ambiguous package metadata")
    return result


def archive_token(path, expected_digest):
    check(re.fullmatch(HEX+"{64}", expected_digest), "an independent exact ZIP digest is required")
    with path.open("rb") as f:
        digest = hashlib.sha256()
        size = 0
        while block := f.read(1024*1024):
            size += len(block)
            check(size <= 256*1024*1024, "package exceeds the inspection bound")
            digest.update(block)
        check(digest.hexdigest() == expected_digest, "ZIP differs from the supplied digest")
        f.seek(0)
        with zipfile.ZipFile(f) as z:
            members = z.infolist()
            check(len(members) <= 256, "unexpected package layout")
            names = [m.filename for m in members]
            check(len(names) == len(set(names)), "duplicate package member")
            for name in names:
                parts = name.removesuffix("/").split("/")
                check(all(part and part not in (".", "..") and "\\" not in part and ":" not in part
                          for part in parts), "unsafe package member")
            found = [m for m in members if PurePosixPath(m.filename).name == "visual-preview-manifest.json"]
            check(len(found) == 1 and found[0].file_size <= 128*1024, "package manifest unavailable")
            manifest = json.loads(z.read(found[0]).decode("utf-8-sig"), object_pairs_hook=unique_fields)
            check(isinstance(manifest, dict) and manifest.get("schema") == 1 and
                  manifest.get("protocol") == 3 and manifest.get("module_version") == 6 and
                  manifest.get("mode") == "visual-only-preview" and
                  re.fullmatch(HEX+"{40}", str(manifest.get("source_commit"))), "unsupported package manifest")
            folder = manifest.get("build_directory")
            check(isinstance(folder, str) and re.fullmatch(r"build/[A-Za-z0-9_-]{1,80}", folder), "invalid build directory")
            rel = folder+"/coop_observer.dll"
            entries = manifest.get("files")
            check(isinstance(entries, list) and 1 <= len(entries) <= 128 and
                  all(isinstance(v, dict) for v in entries), "invalid package records")
            selected = [v for v in entries if v.get("path") == rel]
            check(len(selected) == 1, "ambiguous packaged observer")
            record = selected[0]
            member = z.getinfo(str(PurePosixPath(found[0].filename).parent/rel))
            check(type(record.get("bytes")) is int and 0 < member.file_size == record["bytes"] <= 32*1024*1024
                  and re.fullmatch(HEX+"{64}", str(record.get("sha256"))), "invalid packaged runtime")
            raw = z.read(member)
            check(len(raw) == member.file_size and hashlib.sha256(raw).hexdigest() == record["sha256"],
                  "packaged runtime differs from its manifest")
            return hashlib.sha256(GAME+raw).hexdigest()


@dataclass
class Episode:
    generation: int
    ready: int
    start: int
    end: int = 0
    link: tuple | None = None
    scope: tuple | None = None
    terminals: dict = field(default_factory=dict)
    local: list = field(default_factory=list)
    remote: list = field(default_factory=list)
    breaks: list = field(default_factory=list)


def trace(source, role, token, native=None):
    episodes, current, total, relevant = [], None, 0, 0
    closed, worker, lastnet = False, None, 0
    dead, paused, in_load, usable = False, False, False, True

    def worker_time(text):
        nonlocal lastnet
        at = number(text)
        check(at >= lastnet, "network worker clock regressed")
        lastnet = at
        return at
    for n in range(1, 2000001):
        b = source.readline(4097)
        if not b:
            break
        total += len(b)
        check(total <= 64*1024*1024 and len(b) <= 4096 and b.endswith(b"\n"), "incomplete or oversized private log")
        line = b[:-1].removesuffix(b"\r").decode("utf-8-sig" if n == 1 else "utf-8")
        if native is not None:
            native.collect(n, line, len(b))
        if not line.startswith(("network=", "observer=", "joe_pair", "joe_host", "joe_local_observation")):
            continue
        relevant += 1
        check(relevant <= 50000, "too many diagnostic records")
        if line.startswith("observer="):
            m = LIFE.fullmatch(line)
            check(m and number(m[3], MAX32, True), "malformed game callback")
            event = m[1]
            if event in ("tick", "tick_always", "render"):
                continue
            if current is not None:
                current.breaks.append(n)
            if event in ("game_done", "shutdown") or event.startswith("refused_"):
                dead = True  # do not restore this process's earlier control life
            elif event in ("game_paused", "tick_paused"):
                paused = True
            elif event == "game_unpaused":
                paused = False
            elif event == "load_started":
                in_load, usable = True, False
            elif event == "load_finished":
                usable, in_load = in_load, False
            elif event in ("mission_before_close", "mission_close", "no_game_start", "no_game_end",
                           "no_game_tick", "no_game_render", "game_restore"):
                usable, in_load = False, False
            elif event in ("mission_before_open", "mission_open", "game_init"):
                usable = False  # no new load solely from a label or init
            continue
        if line.startswith("network="):
            m = NET.fullmatch(line)
            check(m and not closed, "malformed network lifetime")
            event, thread, _, _, stamp, _ = m.groups()
            now = number(stamp)
            if event == "worker_started":
                check(worker is None, "duplicate network worker")
                worker = thread
            if worker is not None:
                check(thread == worker and now >= lastnet, "network worker or monotonic clock changed")
            lastnet = now
            if event in ("ready_host", "ready_guest"):
                check(event == "ready_"+role and current is None and worker is not None, "ambiguous peer admission")
                current = Episode(len(episodes)+1, now, n)
                episodes.append(current)
            elif event in CLOSE:
                if current is not None:
                    current.end = n
                current = None
            if event == "stopped":
                closed = True
            continue
        if line.startswith("joe_local_observation"):
            m = LOCAL.fullmatch(line)
            check(m, "invalid local observation")
            state, ld, stamp = m.groups()
            load, at = number(ld, MAX32, True), number(stamp, positive=True)
            if current is not None and not dead and not paused and usable:
                check(not current.local or at >= current.local[-1][1], "local observer clock regressed")
                current.local.append((n, at, load, state))
            continue
        # The guest can log a final withdrawal just after host_closed; no
        # other out-of-scope receipt may contribute to an episode.
        if current is None:
            m = REMOTE.fullmatch(line)
            check(m and role == "guest" and m[1] == "withdrawn" and m[6] == "0", "out-of-scope peer evidence")
            worker_time(m[5])
            continue
        if line.startswith("joe_host_scope"):
            m = SCOPE.fullmatch(line)
            check(m and role == "guest" and current.scope is None and number(m[2], MAX32, True) == current.generation
                  and worker_time(m[3]) >= current.ready, "invalid guest scope")
            current.scope = (m[1], n)
        elif line.startswith("joe_pair_link"):
            m = LINK.fullmatch(line)
            check(m and m[1] == role and current.link is None and number(m[4], MAX32, True) == current.generation
                  and int(m[2], 16) and int(m[3], 16) and m[5] == token and worker_time(m[6]) >= current.ready,
                  "connection does not match the exact packaged runtime")
            check(role != "guest" or (current.scope and current.scope[0] == m[2]), "link does not match guest admission")
            current.link = (m[2], m[3], m[5])
        elif line.startswith("joe_pair_terminal"):
            m = TERM.fullmatch(line)
            check(m and current.link and m[1] == role, "terminal outside opted-in link")
            request, load, stamp = number(m[2], MAX32, True), number(m[3], MAX32, True), worker_time(m[5])
            check(stamp >= current.ready and (not current.terminals or request > next(reversed(current.terminals))),
                  "terminal poll duplicated or reordered")
            current.terminals[request] = (n, stamp, load, m[4])
        elif line.startswith("joe_host_observation"):
            m = REMOTE.fullmatch(line)
            check(m and role == "guest" and current.scope and current.scope[0] == m[3]
                  and current.generation == number(m[4], MAX32, True), "observation does not match guest scope")
            state, load, at, ttl = m[1], number(m[2], MAX32), worker_time(m[5]), number(m[6], 1000)
            check((state == "withdrawn") == (ttl == 0) and (not ttl or load), "invalid display lifetime")
            current.remote.append((n, at, load, state, ttl))
        else:
            raise ValueError("unknown pair evidence")
    else:
        raise ValueError("too many log lines")
    check(closed and episodes and all(e.end for e in episodes), "closed connected log required")
    return episodes


def uninterrupted(breaks, left, right):
    i = bisect_left(breaks, left)
    return i == len(breaks) or breaks[i] > right


def natural_dones(rows, breaks):
    # Whole private logs are bounded, but do not rescan long terminal runs for
    # each heartbeat. Gaps, withdrawals or another load break the causal chain.
    out = []
    for i, (_, clock, load, state) in enumerate(rows):
        ok = False
        if i and state == "done":
            _, prev_clock, prev_load, prev_state = rows[i-1]
            ok = uninterrupted(breaks, rows[i-1][0], rows[i][0]) and prev_load == load and 0 < clock-prev_clock <= 1000 and (
                prev_state == "active" or (prev_state == "done" and out[-1]))
        out.append(ok)
    return out


def local_done_at(e, event, lines, proven):
    n, clock, load, state = event
    i = bisect_left(lines, n)-1
    return i >= 0 and state == "done" and proven[i] and uninterrupted(e.breaks, e.local[i][0], n) and e.local[i][2] == load and 0 <= clock-e.local[i][1] < 1000


def active_around(e, received, lines):
    n, clock, _, _ = received
    i = bisect_left(lines, n)
    if not 0 < i < len(lines):
        return False
    a, b = e.local[i-1:i+1]
    return uninterrupted(e.breaks, a[0], b[0]) and a[3] == b[3] == "active" and a[2] == b[2] and a[1] <= clock < b[1] and 0 < b[1]-a[1] <= 1000


def accept(host, guest, generation=None, native=None):
    by_link = {}
    for h in host:
        if h.link:
            check(h.link not in by_link, "host connection key reused")
            by_link[h.link] = h
    pairs = [(by_link[g.link], g) for g in guest if g.link in by_link and
             (generation is None or g.generation == generation)]
    check(len(pairs) == 1, "no unique mutual link; select a single guest connection")
    h, g = pairs[0]
    hl, gl = [v[0] for v in h.local], [v[0] for v in g.local]
    rl = [v[0] for v in g.remote]
    gterms = list(g.terminals.items())
    dones = natural_dones(h.local, h.breaks)
    proved = {}
    for j, (request, received) in enumerate(gterms):
        sent = h.terminals.get(request)
        if not sent or sent[2:] != received[2:] or not local_done_at(h, sent, hl, dones) or not active_around(g, received, gl):
            continue
        k = bisect_left(rl, received[0])
        if k == len(rl):
            continue
        display = g.remote[k]
        if (j+1 < len(gterms) and gterms[j+1][1][0] < display[0]) or display[2:4] != received[2:]:
            continue
        if 0 <= display[1]-received[1] < 1000 and display[4]:
            # Earliest matched poll is sufficient; never merge native evidence from different polls.
            proved.setdefault(sent[2], (sent, received))
    check(len(proved) == 1, "no unambiguous matched host DONE bracketed by the guest's own ACTIVE observations")
    successor = "not_verified_by_this_check"
    if native is not None:
        sent, received = next(iter(proved.values()))
        successor = {"host": native[0].verdict(h, sent, "host", uninterrupted),
                     "guest": native[1].verdict(g, received, "guest", uninterrupted)}
    return {"schema":1, "exact_package_runtime_matched":True, "mutual_connection_matched":True,
            "host_local_joe_done":True, "guest_received_host_done":True,
            "guest_spectator_row_emitted":True, "guest_local_joe":"active_around_receipt",
            "native_successor":successor,
            "shared_physical_attempt_verified":False,"guest_engine_apply_verified":False}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("host", type=Path);p.add_argument("guest", type=Path);p.add_argument("package", type=Path)
    p.add_argument("--archive-sha256", required=True)
    p.add_argument("--guest-connection", type=int, help="guest-local admission number if more than one link matches")
    p.add_argument("--native-successor", action="store_true",
                   help="separately check each local game for the later garage objective; not host causation")
    a = p.parse_args()
    try:
        token = archive_token(a.package, a.archive_sha256.lower())
        native = None
        if a.native_successor:
            from joe_spectator_native import NativeRows
            native = (NativeRows(), NativeRows())
        with a.host.open("rb") as f: host = trace(f, "host", token, native[0] if native else None)
        with a.guest.open("rb") as f: guest = trace(f, "guest", token, native[1] if native else None)
        print(json.dumps(accept(host, guest, a.guest_connection, native), sort_keys=True))
    except (OSError, ValueError, KeyError, RuntimeError, zipfile.BadZipFile):
        p.exit(1, "Joe spectator acceptance refused: check package, scope, closure and local evidence.\n")
if __name__ == "__main__":
    main()
