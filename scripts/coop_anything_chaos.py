"""Prepare pinned coop-anything UDP tooling; --run explicitly starts the relay.

This never starts Mafia, installs
software or changes game/session/firewall settings. A clean relay exit is not
a gameplay or synchronization PASS.
"""
from __future__ import annotations

import argparse
import hashlib
import ipaddress
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
EXPECTED_FILES = {
    "LICENSE", "tools/chaos/chaos.py", "tools/chaos/relay.py",
    "tools/chaos/impair.py", "tools/chaos/profiles.json",
}
PROFILES = ("lan", "good_wifi", "bad_wifi", "mobile_tether", "transatlantic", "hell")


def git_read(upstream: Path, *arguments: str) -> bytes:
    # Arguments are separate, never shell text; read committed blobs, not a
    # possibly modified checkout. Disable pager/text conversion/external diff.
    result = subprocess.run(
        ["git", "--no-pager", "-c", f"safe.directory={upstream.as_posix()}",
         "-C", str(upstream), *arguments],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30, check=False,
    )
    if result.returncode:
        raise ValueError("Cannot read the required local Git object; use a complete pinned clone")
    return result.stdout


def load_sources(upstream: Path) -> tuple[dict, dict[str, bytes]]:
    manifest = json.loads((ROOT / "dependencies/coop-anything.json").read_text(encoding="utf-8"))
    if not isinstance(manifest, dict) or not isinstance(manifest.get("files"), dict):
        raise ValueError("Unexpected coop-anything dependency manifest")
    commit = manifest.get("commit", "")
    if (manifest.get("schema") != 1 or
            manifest.get("repository") != "https://github.com/cranebeaker/coop-anything.git" or
            not isinstance(commit, str) or not re.fullmatch(r"[0-9a-f]{40}", commit) or
            set(manifest.get("files", {})) != EXPECTED_FILES):
        raise ValueError("Unexpected coop-anything dependency manifest")
    if git_read(upstream, "rev-parse", "--verify", "HEAD").decode("ascii").strip() != commit:
        raise ValueError("Upstream HEAD does not match the pinned commit; no source executed")
    sources = {}
    for relative in sorted(EXPECTED_FILES):
        expected = manifest["files"][relative]
        if not isinstance(expected, str) or not re.fullmatch(r"[0-9a-f]{64}", expected):
            raise ValueError("Invalid pinned file hash")
        content = git_read(upstream, "show", "--no-ext-diff", "--no-textconv", f"{commit}:{relative}")
        if hashlib.sha256(content).hexdigest() != expected:
            raise ValueError(f"Pinned source hash mismatch: {relative}")
        sources[relative] = content
    return manifest, sources


def unicast_ipv4(value: str) -> str:
    try:
        parsed = ipaddress.ip_address(value)
    except ValueError as error:
        raise argparse.ArgumentTypeError("Use a literal unicast IPv4") from error
    if parsed.version != 4 or parsed.packed[0] == 0 or parsed.packed[0] >= 224:
        raise argparse.ArgumentTypeError("Use a literal unicast IPv4")
    return str(parsed)


def target_ipv4(value: str) -> tuple[str, int]:
    address, separator, port = value.rpartition(":")
    try:
        number = int(port)
    except ValueError as error:
        raise argparse.ArgumentTypeError("Use host IPv4:port") from error
    if not separator or not 1 <= number <= 65535:
        raise argparse.ArgumentTypeError("Use host IPv4 and port 1..65535")
    return unicast_ipv4(address), number


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--upstream", type=Path, required=True, help="Complete, already downloaded pinned clone")
    parser.add_argument("--target", type=target_ipv4, required=True, help="Real ENet host IPv4:port")
    parser.add_argument("--bind", type=unicast_ipv4, default="127.0.0.1", help="Listener's local IPv4; use host Radmin IPv4 for two PCs")
    parser.add_argument("--listen", type=int, default=28961, help="Client-facing UDP port")
    parser.add_argument("--profile", choices=PROFILES, default="lan")
    parser.add_argument("--seed", type=int)
    parser.add_argument("--seconds", type=int, default=60, help="Bounded relay lifetime, 1..300 seconds")
    parser.add_argument("--run", action="store_true", help="Explicitly start UDP relay; omitted means prepare only")
    args = parser.parse_args(argv)
    if sys.version_info < (3, 10):
        raise ValueError("Python 3.10+ required; no interpreter is installed by this tool")
    if not 1 <= args.listen <= 65535 or not 1 <= args.seconds <= 300:
        raise ValueError("Listen port must be 1..65535 and duration 1..300 seconds")
    if args.seed is not None and not 0 <= args.seed <= (1 << 63) - 1:
        raise ValueError("Seed must be 0..2^63-1")
    host, port = args.target
    if port == args.listen and (host == args.bind or (
            ipaddress.ip_address(host).is_loopback and ipaddress.ip_address(args.bind).is_loopback)):
        raise ValueError("Relay must not forward back to its own listen endpoint")
    manifest, sources = load_sources(args.upstream.resolve(strict=True))
    profiles = json.loads(sources["tools/chaos/profiles.json"].decode("utf-8"))
    seed = args.seed if args.seed is not None else profiles[args.profile]["seed"]
    base = (ROOT / "work/coop-anything-chaos").resolve()
    if ROOT not in base.parents:
        raise ValueError("Relay artifacts must remain under this workspace")
    base.mkdir(parents=True, exist_ok=True)
    stage = Path(tempfile.mkdtemp(prefix="relay-", dir=base))
    # A new directory contains exactly these reviewed sources, not arbitrary
    # modules from upstream's working tree. LICENSE accompanies every copy.
    for relative, content in sources.items():
        (stage / Path(relative).name).write_bytes(content)
    command = [sys.executable, "-I", "-B", str(stage / "chaos.py"), "relay",
               "--target", f"{host}:{port}", "--listen", str(args.listen),
               "--bind", args.bind, "--profile", args.profile, "--seed", str(seed),
               "--rpc-port", "0", "--seconds", str(args.seconds),
               "--log", str(stage / "packets.jsonl"), "--info-file", str(stage / "relay-info.json")]
    plan = {"schema": 1, "status": "prepared", "upstream_commit": manifest["commit"],
            "verified_files": manifest["files"], "profile": args.profile, "seed": seed,
            "client_endpoint": f"{args.bind}:{args.listen}", "host_endpoint": f"{host}:{port}",
            "duration_seconds": args.seconds, "command": command,
            "runtime_verified": False, "gameplay_acceptance": False}
    (stage / "plan.json").write_text(json.dumps(plan, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"status": "prepared", "directory": str(stage), "network_started": False}), flush=True)
    if not args.run:
        return 0
    # Mutation twins must not silently affect a real-client comparison.
    environment = os.environ.copy()
    environment.pop("COOPCHAOS_MUTANT", None)
    try:
        # run() kills and reaps its own child on TimeoutExpired. Do not mask
        # that refusal with a successful prepared-only result left on disk.
        result = subprocess.run(command, cwd=stage, env=environment,
                                timeout=args.seconds + 15, check=False)
    except (OSError, subprocess.TimeoutExpired) as error:
        outcome = {"status": "relay_timed_out" if isinstance(error, subprocess.TimeoutExpired) else "relay_start_failed",
                   "relay_exit_code": None, "launch_attempted": True,
                   "gameplay_acceptance": False}
        (stage / "result.json").write_text(json.dumps(outcome, indent=2) + "\n", encoding="utf-8")
        raise
    outcome = {"status": "relay_exited", "relay_exit_code": result.returncode,
               "gameplay_acceptance": False}
    (stage / "result.json").write_text(json.dumps(outcome, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(outcome), flush=True)
    return result.returncode


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"coop-anything adapter refused: {error}", file=sys.stderr)
        raise SystemExit(2)
