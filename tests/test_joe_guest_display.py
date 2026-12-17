"""Linux GCC fixture for the existing read-only Joe guest display API."""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
SOURCES = (
    "tests/test_joe_guest_display.c",
    "src/coop/joe_attempt.c", "src/coop/mission_pump.c",
    "src/coop/mission_state.c", "src/game/restore_chain.c",
    "src/game/quest_transition.c", "src/game/quest_observation.c",
    "src/game/quest_name.c",
)


class JoeGuestDisplayTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("gcc"), "portable display test requires GCC")
    def test_guest_display_requires_current_attempt_and_grant(self):
        # Discard unused host/transport functions; real read-only functions remain.
        for level in ("-O0", "-O2"):
            with self.subTest(level=level), tempfile.TemporaryDirectory() as directory:
                output = pathlib.Path(directory) / "joe-guest-display"
                command = [
                    "gcc", "-std=c11", "-Wall", "-Wextra", "-Werror", level,
                    "-ffunction-sections", "-fdata-sections",
                    *(str(ROOT / source) for source in SOURCES),
                    "-Wl,--gc-sections", "-o", str(output),
                ]
                built = subprocess.run(command, text=True, capture_output=True, timeout=60)
                self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                result = subprocess.run([str(output)], text=True, capture_output=True, timeout=10)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn("PASS Joe guest display", result.stdout)


if __name__ == "__main__":
    unittest.main()
