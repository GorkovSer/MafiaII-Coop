"""Two isolated fixture processes on loopback, never a live Mafia client."""
import argparse
from pathlib import Path
import re
import subprocess
import sys
import tempfile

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


def run(exe, private_log=None):
    if private_log:
        with private_log.open("rb") as reader:
            summary, body = audit(reader, followup=True)
    else:
        summary, body = synthetic()
    if (not body or not summary["restore_covered_garage"] or
            summary["loads"] != [dict(mode=2, active=True, done=True, failed=False)]):
        raise ValueError("one continuously monitored Continue required")
    exe = str(exe.resolve(strict=True))
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    # Only the host receives normalized rows. File-backed stdin avoids a
    # pipe deadlock while the host waits for a guest after two observations.
    with tempfile.TemporaryFile(mode="w+b") as stream:
        stream.write((body + "\n").encode("ascii"))
        stream.seek(0)
        with subprocess.Popen([exe, "--joe-host"], stdin=stream, stdout=subprocess.PIPE,
                              text=True, creationflags=flags) as host:
            match = re.fullmatch(r"loopback_port=(\d{1,5})\n", host.stdout.readline(64))
            if not match or not 1024 <= int(match[1]) <= 65535:
                raise ValueError("no local fixture port")
            guest = subprocess.run([exe, "--joe-guest", match[1]], stdin=subprocess.DEVNULL,
                                   stdout=subprocess.PIPE, text=True, creationflags=flags,
                                   timeout=24, check=True)
            result = host.communicate(timeout=24)[0]
            expected = f"PASS host observations={summary['route_sample_count']} ack=3 scope=synthetic game=0\n"
            if host.returncode or result != expected:
                raise ValueError("incomplete host timeline")
            if guest.stdout.splitlines() != [
                "host_observation revision=1 joe=active garage=unknown local_joe=active engine_apply=0",
                "host_observation revision=2 joe=done garage=unknown local_joe=active engine_apply=0",
                "host_observation revision=3 joe=done garage=active local_joe=active engine_apply=0",
                "PASS guest journal=3 hud=0 engine_apply=0",
            ]:
                raise ValueError("guest did not receive the exact three revisions")
            print(result + guest.stdout, end="")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fixture_exe", type=Path)
    parser.add_argument("--private-log", type=Path)
    args = parser.parse_args()
    run(args.fixture_exe, args.private_log)
