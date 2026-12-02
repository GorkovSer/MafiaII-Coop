"""Wrapper contracts with fixture sources, including one real owned timeout child.
No Mafia, UDP relay, external source execution or firewall changes.
"""
import argparse
import contextlib
import hashlib
import importlib.util
import io
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest import mock

REPO = Path(__file__).parents[1]
spec = importlib.util.spec_from_file_location("coop_anything_chaos", REPO / "scripts/coop_anything_chaos.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
ORIGINAL_GIT_READ = module.git_read


class WrapperTests(unittest.TestCase):
    def setUp(self):
        (REPO / "work").mkdir(exist_ok=True)
        self.temp = tempfile.TemporaryDirectory(prefix="chaos-fixture-", dir=REPO / "work")
        self.root = Path(self.temp.name)
        self.addCleanup(self.temp.cleanup)
        self.addCleanup(mock.patch.stopall)
        mock.patch.object(module, "ROOT", self.root).start()
        (self.root / "dependencies").mkdir()
        self.sources = {name: b"fixture only\n" for name in module.EXPECTED_FILES}
        self.sources["tools/chaos/chaos.py"] = b"raise SystemExit(0)\n"
        self.sources["tools/chaos/profiles.json"] = json.dumps({name: {"seed": 1003} for name in module.PROFILES}).encode()
        self.manifest = {"schema": 1, "repository": "https://github.com/cranebeaker/coop-anything.git",
                         "commit": "1" * 40, "files": {}}
        self.save_manifest()
        self.git = mock.patch.object(module, "git_read", side_effect=self.git_read).start()
        self.argv = ["--upstream", str(self.root), "--target", "127.0.0.1:28960", "--seconds", "1"]

    def save_manifest(self):
        self.manifest["files"] = {name: hashlib.sha256(data).hexdigest() for name, data in self.sources.items()}
        (self.root / "dependencies/coop-anything.json").write_text(json.dumps(self.manifest), encoding="utf-8")

    def git_read(self, upstream, *arguments):
        self.assertEqual(upstream, self.root)
        if arguments[0] == "rev-parse":
            return (self.manifest["commit"] + "\n").encode()
        self.assertEqual(arguments[:3], ("show", "--no-ext-diff", "--no-textconv"))
        return self.sources[arguments[3].split(":", 1)[1]]

    def invoke(self, *extra):
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            return module.main(self.argv + list(extra))

    def result(self):
        return json.loads(next((self.root / "work/coop-anything-chaos").glob("relay-*/result.json")).read_text())

    def test_pin_and_hashes(self):
        manifest, sources = module.load_sources(self.root)
        self.assertEqual(manifest, self.manifest)
        self.assertEqual(sources, self.sources)
        self.git.side_effect = lambda *_: b"2" * 40
        with self.assertRaisesRegex(ValueError, "HEAD"):
            module.load_sources(self.root)

    def test_corrupt_blob_and_manifest(self):
        self.sources["LICENSE"] += b"changed"
        with self.assertRaisesRegex(ValueError, "hash mismatch"):
            module.load_sources(self.root)
        self.manifest["repository"] = "https://invalid.example/repo"
        self.save_manifest()
        with self.assertRaisesRegex(ValueError, "manifest"):
            module.load_sources(self.root)

    def test_missing_and_extra_source(self):
        for change in ("missing", "extra"):
            self.save_manifest()
            path = self.root / "dependencies/coop-anything.json"
            value = json.loads(path.read_text())
            if change == "missing":
                del value["files"]["LICENSE"]
            else:
                value["files"]["../untrusted.py"] = "0" * 64
            path.write_text(json.dumps(value))
            with self.assertRaises(ValueError):
                module.load_sources(self.root)

    def test_invalid_ip_and_endpoint(self):
        for address in ("localhost", "::1", "01.2.3.4", "0.1.2.3", "0.0.0.0", "224.0.0.1", "240.1.1.1", "255.255.255.255"):
            with self.assertRaises(argparse.ArgumentTypeError):
                module.unicast_ipv4(address)
        for target in ("127.0.0.1:0", "127.0.0.1:65536", "127.0.0.1:abc", "127.0.0.1"):
            with self.assertRaises(argparse.ArgumentTypeError):
                module.target_ipv4(target)
        self.assertEqual(module.target_ipv4("127.0.0.1:65535"), ("127.0.0.1", 65535))

    def test_ranges_and_self_target(self):
        for options in (("--listen", "0"), ("--listen", "65536"), ("--seconds", "0"),
                        ("--seconds", "301"), ("--seed", "-1"), ("--seed", str(2**63)),
                        ("--listen", "28960"), ("--bind", "127.0.0.2", "--listen", "28960")):
            with self.assertRaises(ValueError):
                self.invoke(*options)
        self.git.assert_not_called()

    def test_prepare_never_launches(self):
        with mock.patch.object(module.subprocess, "run") as run:
            self.assertEqual(self.invoke(), 0)
            run.assert_not_called()
        stage = next((self.root / "work/coop-anything-chaos").glob("relay-*"))
        self.assertEqual({p.name for p in stage.iterdir()}, {"LICENSE", "chaos.py", "relay.py", "impair.py", "profiles.json", "plan.json"})
        self.assertFalse(json.loads((stage / "plan.json").read_text())["gameplay_acceptance"])
        self.assertEqual((stage / "LICENSE").read_bytes(), self.sources["LICENSE"])

    def test_missing_git_and_upstream(self):
        with mock.patch.object(module.subprocess, "run", side_effect=FileNotFoundError("git missing")):
            with self.assertRaises(FileNotFoundError):
                ORIGINAL_GIT_READ(self.root, "rev-parse", "HEAD")
        with self.assertRaises(FileNotFoundError):
            self.invoke("--upstream", str(self.root / "absent-clone"))
        self.git.assert_not_called()

    def test_unsupported_python_and_profile(self):
        with mock.patch.object(module.sys, "version_info", (3, 9, 0)):
            with self.assertRaises(ValueError):
                self.invoke()
        with self.assertRaises(SystemExit) as refusal:
            self.invoke("--profile", "unknown")
        self.assertEqual(refusal.exception.code, 2)
        self.git.assert_not_called()

    def test_execution_isolation_and_nonzero_result(self):
        with mock.patch.dict(os.environ, {"COOPCHAOS_MUTANT": "unexpected"}), mock.patch.object(
                module.subprocess, "run", return_value=subprocess.CompletedProcess([], 7)) as run:
            self.assertEqual(self.invoke("--run"), 7)
            command = run.call_args.args[0]
            self.assertEqual(command[1:3], ["-I", "-B"])
            self.assertNotIn("COOPCHAOS_MUTANT", run.call_args.kwargs["env"])
            self.assertEqual(run.call_args.kwargs["timeout"], 16)
            self.assertNotIn("shell", run.call_args.kwargs)
        self.assertEqual(self.result()["relay_exit_code"], 7)
        self.assertFalse(self.result()["gameplay_acceptance"])

    def test_spawn_failure_persists_refusal(self):
        with mock.patch.object(module.sys, "executable", str(self.root / "absent-interpreter.exe")):
            with self.assertRaises(OSError):
                self.invoke("--run")
        self.assertEqual(self.result()["status"], "relay_start_failed")
        self.assertIsNone(self.result()["relay_exit_code"])

    def test_actual_owned_timeout_is_reaped_and_recorded(self):
        self.sources["tools/chaos/chaos.py"] = b"import time\ntime.sleep(60)\n"
        self.save_manifest()
        original = subprocess.Popen
        children = []

        def launch(*args, **kwargs):
            child = original(*args, **kwargs)
            children.append(child)
            return child

        with mock.patch.object(module.subprocess, "Popen", side_effect=launch):
            with self.assertRaises(subprocess.TimeoutExpired):
                self.invoke("--run")
        self.assertEqual(len(children), 1)
        self.assertIsNotNone(children[0].poll())
        self.assertEqual(self.result()["status"], "relay_timed_out")
        self.assertIsNone(self.result()["relay_exit_code"])
        self.assertFalse(self.result()["gameplay_acceptance"])


if __name__ == "__main__":
    unittest.main()
