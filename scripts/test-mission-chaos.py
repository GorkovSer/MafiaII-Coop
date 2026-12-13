"""Actual local mission UDP through pinned relay; synthetic authority, never gameplay."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
HIDDEN = getattr(subprocess, "CREATE_NO_WINDOW", 0)


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as endpoint:
        endpoint.bind(("127.0.0.1", 0))
        return endpoint.getsockname()[1]


def shutdown_relay(info):
    with socket.create_connection(("127.0.0.1", info["rpc"]), timeout=2) as control:
        control.sendall(b'{"jsonrpc":"2.0","id":1,"method":"shutdown"}\n')
        control.recv(4096)


def evaluate_result(profile, seed, result, relay_exit, forced_cleanup, packets):
    if profile not in ("lan", "bad_wifi"):
        raise ValueError("Unsupported mission validation profile")
    # Parse one complete fixture report, never a numeric prefix (e.g. =10
    # matching =1) or markers assembled from unrelated/duplicate lines.
    reports = [line for line in result.stdout.splitlines() if line.startswith("PASS actual UDP:")]
    match = re.fullmatch(
        r"PASS actual UDP: max_payload=596 objectives=32 revision=49 inbound_full=([1-9][0-9]*) "
        r"relay_path=1 exchange_bound_ms=15000 reconnected=1 stale_scope_refused=([0-9]+) "
        r"journal_preserved=1 atomic_batch=1 batch_rollback=1 offline_batch=1 retired_batch=1 fresh_baseline=1 superseded_resync=1 coalesced_burst=1 resolved_after_rejoin=1; synthetic scope only", reports[0]) if len(reports) == 1 else None
    fixture_pass = result.returncode == 0 and match is not None and int(match.group(2)) >= 3
    malformed = any(not isinstance(row, dict) or ("verdict" in row and
                    (row.get("verdict") not in ("fwd", "drop") or row.get("dir") not in ("c2s", "s2c")))
                    for row in packets)
    packets = [row for row in packets if isinstance(row, dict) and "verdict" in row]
    forwarded = {direction: sum(row.get("dir") == direction and row["verdict"] == "fwd"
                               for row in packets) for direction in ("c2s", "s2c")}
    dropped = sum(row["verdict"] == "drop" for row in packets)
    # A configured impairment is not evidence that it affected this run.
    # Missing traffic/loss is inconclusive, and never exits with acceptance.
    status, reason = "passed", None
    if not fixture_pass:
        status, reason = "failed", "fixture_evidence_failed"
    elif relay_exit != 0 or forced_cleanup:
        status, reason = "failed", "relay_exit_or_cleanup_failed"
    elif malformed:
        status, reason = "failed", "malformed_packet_evidence"
    elif not all(forwarded.values()):
        status, reason = "inconclusive", "bidirectional_traffic_not_observed"
    elif profile == "bad_wifi" and not dropped:
        status, reason = "inconclusive", "loss_not_observed"
    return {"profile": profile, "seed": seed, "fixture_exit_code": result.returncode,
            "relay_exit_code": relay_exit, "forced_cleanup": forced_cleanup,
            "packets_seen": len(packets), "dropped": dropped, "forwarded": forwarded,
            "fixture_pass": fixture_pass, "status": status, "reason": reason,
            "recovery_pass": status == "passed", "gameplay_acceptance": False}


def run_case(upstream, fixture, profile, seed, directory):
    host_port, relay_port = free_port(), free_port()
    while relay_port == host_port:
        relay_port = free_port()
    prepared = subprocess.run(
        [sys.executable, str(ROOT / "scripts/coop_anything_chaos.py"), "--upstream", str(upstream),
         "--target", f"127.0.0.1:{host_port}", "--listen", str(relay_port),
         "--profile", profile, "--seed", str(seed), "--seconds", "60"],
        check=True, capture_output=True, text=True, timeout=45, creationflags=HIDDEN)
    ready = json.loads(prepared.stdout)
    if ready["status"] != "prepared" or ready["network_started"] is not False:
        raise ValueError("Unexpected preparation result")
    stage = Path(ready["directory"]).resolve()
    if (ROOT / "work").resolve() not in stage.parents:
        raise ValueError("Relay stage outside private workspace")
    plan = json.loads((stage / "plan.json").read_text(encoding="utf-8"))
    manifest = json.loads((ROOT / "dependencies/coop-anything.json").read_text(encoding="utf-8"))
    if plan["verified_files"] != manifest["files"] or plan["upstream_commit"] != manifest["commit"]:
        raise ValueError("Prepared pin does not match this checkout's dependency")
    for relative, wanted in manifest["files"].items():
        if hashlib.sha256((stage / Path(relative).name).read_bytes()).hexdigest() != wanted:
            raise ValueError("Prepared source changed before execution")
    command = [sys.executable, "-I", "-B", str(stage / "chaos.py"), "relay", "--target",
               f"127.0.0.1:{host_port}", "--bind", "127.0.0.1", "--listen", str(relay_port),
               "--profile", profile, "--seed", str(seed), "--seconds", "60", "--rpc-port", "0",
               "--log", str(stage / "packets.jsonl"), "--info-file", str(stage / "relay-info.json")]
    environment = os.environ.copy()
    environment.pop("COOPCHAOS_MUTANT", None)
    info = None
    forced_cleanup = False
    with (directory / "relay.out").open("w") as output, (directory / "relay.err").open("w") as errors:
        relay = subprocess.Popen(command, cwd=stage, env=environment, stdout=output,
                                 stderr=errors, creationflags=HIDDEN)
        try:
            deadline = time.monotonic() + 10
            while time.monotonic() < deadline:
                if (stage / "relay-info.json").exists():
                    try:
                        info = json.loads((stage / "relay-info.json").read_text())
                    except json.JSONDecodeError:
                        pass  # The bounded writer may still be completing the file.
                    else:
                        break
                if relay.poll() is not None:
                    raise RuntimeError("Relay exited before readiness")
                time.sleep(.05)
            if info is None:
                raise TimeoutError("Relay startup bound exceeded")
            result = subprocess.run([str(fixture), str(host_port), str(relay_port)],
                                    capture_output=True, text=True, timeout=60, creationflags=HIDDEN)
            (directory / "fixture.out").write_text(result.stdout, encoding="utf-8")
            (directory / "fixture.err").write_text(result.stderr, encoding="utf-8")
        finally:
            if relay.poll() is None and info is not None:
                try:
                    shutdown_relay(info)
                except (OSError, ValueError):
                    pass
            try:
                relay.wait(timeout=5)
            except subprocess.TimeoutExpired:
                # This exact child is our relay, which spawns no processes.
                # Never terminate anything by process name or touch Mafia.
                forced_cleanup = True
                relay.terminate()
                relay.wait(timeout=5)
    packets = [json.loads(line) for line in (stage / "packets.jsonl").read_text().splitlines()]
    return evaluate_result(profile, seed, result, relay.returncode, forced_cleanup, packets)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--upstream", required=True, type=Path)
    parser.add_argument("--fixture", required=True, type=Path)
    parser.add_argument("--profiles", nargs="+", choices=("lan", "bad_wifi"), default=["lan", "bad_wifi"])
    args = parser.parse_args()
    if len(set(args.profiles)) != len(args.profiles):
        parser.error("Select each profile at most once")
    fixture = args.fixture.resolve(strict=True)
    if (ROOT / "build").resolve() not in fixture.parents or not re.fullmatch(r"test_mission_enet(?:-O[02])?\.exe", fixture.name):
        parser.error("Select the compiled mission fixture under this checkout's build directory")
    (ROOT / "work").mkdir(exist_ok=True)
    directory = Path(tempfile.mkdtemp(prefix="mission-chaos-", dir=ROOT / "work"))
    results = []
    for profile in args.profiles:
        case = directory / profile
        case.mkdir()
        result = run_case(args.upstream.resolve(strict=True), fixture, profile, 1003, case)
        results.append(result)
        (directory / "summary.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
        print(json.dumps(result), flush=True)
        if not result["recovery_pass"]:
            raise SystemExit(1)


if __name__ == "__main__":
    main()
