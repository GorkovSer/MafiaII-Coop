"""Two isolated fixture processes on loopback, never a live Mafia client."""
import argparse
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
try:
    from joe_attempt_audit import audit
finally:
    sys.path.pop(0)


def synthetic():
    from test_joe_attempt_audit import START, STOP, frame, phase, follow_frame, route
    # A long interval crosses pipe-buffer sizes without involving personal data.
    body = START + frame(1) + frame(2) + phase(8) + frame(3)
    body += "".join(follow_frame(i) for i in range(4, 209))
    body += follow_frame(209, True, True) + follow_frame(210, True) + STOP
    return route(body)


def run(exe, private_log=None, guest_log=None, conflict=False):
    frames = None
    if guest_log and private_log:
        from joe_local_pair import pair
        summary, body, frames = pair(private_log, guest_log)
    elif guest_log or (conflict and private_log):
        raise ValueError("two separate recordings required for local conflict replay")
    elif private_log:
        with private_log.open("rb") as reader:
            summary, body = audit(reader, followup=True)
    else:
        summary, body = synthetic()
        if conflict:
            from test_joe_attempt_audit import START, STOP, frame, phase, run as synthetic_guest
            _, frames = synthetic_guest(START + frame(1) + frame(2) + phase(8) + frame(3) + STOP)
    if (not body or not summary["restore_covered_garage"] or
            summary["loads"] != [dict(mode=2, active=True, done=True, failed=False)]):
        raise ValueError("one continuously monitored Continue required")
    exe = str(exe.resolve(strict=True))
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    # Only the host receives the route. File-backed stdin avoids a
    # pipe deadlock while the host waits for a guest after two observations.
    with tempfile.TemporaryFile(mode="w+b") as stream:
        stream.write((body + "\n").encode("ascii"))
        stream.seek(0)
        with subprocess.Popen([exe, "--joe-host"], stdin=stream, stdout=subprocess.PIPE,
                              text=True, creationflags=flags) as host:
            match = re.fullmatch(r"loopback_port=(\d{1,5})\n", host.stdout.readline(64))
            if not match or not 1024 <= int(match[1]) <= 65535:
                raise ValueError("no local fixture port")
            role = "--joe-local-frames" if frames else "--joe-guest"
            feed = {"input": frames + "\n"} if frames else {"stdin": subprocess.DEVNULL}
            guest = subprocess.run([exe, role, match[1]], **feed,
                                   stdout=subprocess.PIPE, text=True, creationflags=flags,
                                   timeout=24, check=True)
            result = host.communicate(timeout=24)[0]
            expected = f"PASS host observations={summary['route_sample_count']} ack=3 scope=synthetic game=0\n"
            if host.returncode or result != expected:
                raise ValueError("incomplete host timeline")
            local = ["done_conflict", "done", "expired"] if frames else ["active"] * 3
            if guest.stdout.splitlines() != [
                f"host_observation revision=1 joe=active garage=unknown local_joe={local[0]} engine_apply=0",
                f"host_observation revision=2 joe=done garage=unknown local_joe={local[1]} engine_apply=0",
                f"host_observation revision=3 joe=done garage=active local_joe={local[2]} engine_apply=0",
                "PASS guest journal=3 hud=0 engine_apply=0",
            ]:
                raise ValueError("guest did not receive the exact three revisions")
            print(result + guest.stdout, end="")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fixture_exe", type=Path)
    parser.add_argument("--private-log", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--guest-log", type=Path, help="second isolated Continue; local Joe only")
    mode.add_argument("--synthetic-conflict", action="store_true")
    args = parser.parse_args()
    try:
        run(args.fixture_exe, args.private_log, args.guest_log, args.synthetic_conflict)
    except (ValueError, OSError, subprocess.SubprocessError, zipfile.BadZipFile) as exc:
        parser.exit(1, "Joe fixture rejected: " + (str(exc) if type(exc) is ValueError else "input or child error") + "\n")
