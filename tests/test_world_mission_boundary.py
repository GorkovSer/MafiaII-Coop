"""Portable GCC contract test, no socket/game/production authorization.

Compile only the receive path of the existing adapter. --gc-sections discards
its unreferenced ENet send path; the fixture calls no mocked ENet functions.
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
SOURCES = [
    "tests/test_world_mission_boundary.c",
    "src/net/world_sync.c",
    "src/coop/mission_enet.c",
    "src/coop/mission_inbox.c",
    "src/coop/mission_wire.c",
    "src/coop/mission_state.c",
]


class WorldMissionBoundaryTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("gcc"), "portable boundary test requires GCC")
    def test_world_ready_does_not_authorize_mission(self):
        for optimization in ("-O0", "-O2"):
            with self.subTest(optimization=optimization), tempfile.TemporaryDirectory() as directory:
                output = pathlib.Path(directory) / "world-mission-boundary"
                command = [
                    "gcc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                    optimization, "-ffunction-sections", "-fdata-sections",
                    "-I", str(ROOT / "third_party/enet/include"),
                    *(str(ROOT / source) for source in SOURCES),
                    "-Wl,--gc-sections", "-o", str(output),
                ]
                built = subprocess.run(command, text=True, capture_output=True, timeout=60)
                self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                result = subprocess.run([str(output)], text=True, capture_output=True, timeout=10)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn("PASS world READY != physical mission approval", result.stdout)


if __name__ == "__main__":
    unittest.main()
