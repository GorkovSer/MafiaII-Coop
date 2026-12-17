import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zipfile

from joe_local_pair import approved_catalog, check_inputs, pair
from test_joe_attempt_audit import START, STOP, frame, phase, follow_frame, with_context

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
try:
    from audit_save_envelope import signed_djb2
finally:
    sys.path.pop(0)


def fake_save(candidate):
    body = struct.pack("<4sI32sI", b"GSAV", 24, b"test-only", candidate)
    return body + struct.pack("<II", signed_djb2(body), 4)


def fixture(root, files, number):
    directory = root / str(number)
    profile = directory / "profile-localappdata/2K Games"
    for name, data in files.items():
        target = profile / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    (directory / "launch-result.json").write_text(json.dumps(dict(
        waited_for_exit=True, launcher_exit=0, child_exit_code=0, original_profile_changed_files=0)))
    trace = (START + frame(1) + frame(2) + phase(8) + frame(3) + follow_frame(4) +
             (STOP if number == 2 else "") + follow_frame(5, True, True) + follow_frame(6, True) +
             (STOP if number == 1 else ""))
    target = directory / "probe.log"
    target.write_text(f"process_id={number}\n" +
                      with_context(trace).replace("ms=203 ", f"ms={201+number} "))
    return target


class LocalPairTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.files = {f"Mafia II/Saves/123/sav{n}.dat": fake_save(key)
                      for n, key in [(1, 17), (100, 18), (200, 19)]}
        self.package()
        self.host = fixture(self.root, self.files, 1)
        self.guest = fixture(self.root, self.files, 2)
        self.catalog = approved_catalog(self.root)

    def package(self):
        archive = self.root / "story-save.zip"
        with zipfile.ZipFile(archive, "w") as z:
            for name, data in self.files.items():
                z.writestr(name, data)
            for n in range(4):
                z.writestr(f"opaque-{n}", b"unused")
        (self.root / "story-save.json").write_text(json.dumps(dict(
            file=archive.name, schema=1, file_count=7, sha256=hashlib.sha256(archive.read_bytes()).hexdigest())))

    def test_two_loads_one_terminal_each(self):
        summary, host, guest = check_inputs(self.host, self.guest, self.catalog)
        self.assertEqual(len(host.splitlines()), 7)
        self.assertEqual(len(guest.splitlines()), 3)
        self.assertFalse(summary["world_verified"])
        self.assertFalse(summary["host_attempt_verified"])
        self.assertFalse(summary["engine_apply_verified"])
        with self.assertRaises(ValueError):
            check_inputs(self.guest, self.host, self.catalog)  # monitor stopped before garage
        with self.assertRaises((OSError, ValueError)):
            pair(self.host, self.guest)  # not within isolated sessions

    def test_reuse_and_disagreement(self):
        with self.assertRaises(ValueError):
            check_inputs(self.host, self.host, self.catalog)
        initial = self.guest.read_text()
        for changed in [self.host.read_text(), initial.replace("process_id=2", "process_id=1"),
                        initial.replace("ms=203 ", "ms=202 "), initial.replace("id=17 ", "id=18 "),
                        initial.replace("id=17 ", "id=20 "), initial.replace("phase=8 ", "phase=9 ")]:
            self.guest.write_text(changed)
            with self.assertRaises(ValueError):
                check_inputs(self.host, self.guest, self.catalog)

    def test_post_exit_input_and_status(self):
        result = self.guest.with_name("launch-result.json")
        valid = result.read_text()
        for field in ("original_profile_changed_files", "child_exit_code", "launcher_exit", "waited_for_exit"):
            result.write_text(json.dumps({**json.loads(valid), field: 1}))
            with self.assertRaises(ValueError):
                check_inputs(self.host, self.guest, self.catalog)
        result.write_text(valid)
        target = self.guest.parent / "profile-localappdata/2K Games" / next(iter(self.files))
        target.write_bytes(fake_save(22))
        with self.assertRaises(ValueError):
            check_inputs(self.host, self.guest, self.catalog)

    def test_ambiguous_input_and_archive_change(self):
        self.files[next(iter(self.files))] = fake_save(18)
        self.package()
        with self.assertRaises(ValueError):
            approved_catalog(self.root)
        (self.root / "story-save.zip").write_bytes(b"altered")
        with self.assertRaises(ValueError):
            approved_catalog(self.root)
