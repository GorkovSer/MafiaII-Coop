"""Linux fixture for the same-actor Joe observer; no Windows/game/UDP claim."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which("gcc"), "GCC required for native reducer fixture")
class JoeLocalPreviewTest(unittest.TestCase):
    def test_ordered_local_only_observation(self):
        with tempfile.TemporaryDirectory() as folder:
            for level in ("-O0", "-O2"):
                with self.subTest(level=level):
                    exe = Path(folder) / "local-preview"
                    subprocess.run(["gcc", "-std=c11", "-Wall", "-Wextra", "-Werror", level,
                                    "tests/test_joe_local_preview.c", "src/game/joe_local_preview.c",
                                    "src/game/load_cycle.c", "src/game/quest_name.c",
                                    "-o", str(exe)], cwd=ROOT, check=True, timeout=45)
                    result = subprocess.run([str(exe)], capture_output=True, text=True, check=True, timeout=5)
                    self.assertIn("PASS Joe local observer", result.stdout)
