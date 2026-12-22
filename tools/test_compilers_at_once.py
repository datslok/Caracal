"""Tests of tools/compilers_at_once.cmake, each computer's own limit on compilers at once.

Run from the repo root: python -I -B tools/test_compilers_at_once.py (docs/architecture/build.md)
"""

import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))

import tests_program  # noqa: E402

LIMIT_FILE = "compilers-at-once.txt"

# A project of one custom command and no language, so configuring looks for no compiler and takes a moment.
PROJECT = f"""cmake_minimum_required(VERSION 3.28)
project(Small LANGUAGES NONE)
include({TOOLS.as_posix()}/compilers_at_once.cmake)
add_custom_command(OUTPUT made.txt COMMAND ${{CMAKE_COMMAND}} -E touch made.txt ${{IN_COMPILERS_POOL}})
add_custom_target(made ALL DEPENDS made.txt)
message(STATUS "compile=${{CMAKE_JOB_POOL_COMPILE}} link=${{CMAKE_JOB_POOL_LINK}}")
"""


class CompilersAtOnce(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        (self.folder / "CMakeLists.txt").write_text(PROJECT, encoding="utf-8")

    def write_limit(self, text):
        (self.folder / LIMIT_FILE).write_text(text, encoding="utf-8")

    def run_program(self, name, *arguments):
        environment = tests_program.environment()
        program = shutil.which(name, path=environment["PATH"])
        return subprocess.run([program, *arguments], cwd=self.folder, env=environment, capture_output=True, text=True,
                              timeout=60)

    def configure(self):
        return self.run_program("cmake", "-G", "Ninja", "-B", "build")

    def build(self):
        return self.run_program("ninja", "-C", "build")

    # The build files, as one text.
    def build_files(self):
        files = [self.folder / "build" / "CMakeFiles" / "rules.ninja", self.folder / "build" / "build.ninja"]
        return "\n".join(file.read_text(encoding="utf-8") for file in files)

    # The size of each pool they define.
    def pools(self):
        return dict(re.findall(r"^pool (\w+)\n\s+depth = (\d+)", self.build_files(), re.MULTILINE))

    # Compiling, linking and the custom commands that ask for it share one pool of that size.
    def test_the_files_number_is_the_limit(self):
        self.write_limit("4\n")
        done = self.configure()
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual(self.pools(), {"compilers": "4"})
        self.assertIn("compile=compilers link=compilers", done.stdout)
        self.assertIn("pool = compilers", self.build_files())
        self.assertEqual(self.build().returncode, 0)

    # A computer without the file has Ninja's own limit.
    def test_without_the_file_nothing_is_limited(self):
        done = self.configure()
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertEqual(self.pools(), {})
        self.assertIn("compile= link=", done.stdout)
        self.assertEqual(self.build().returncode, 0)

    # A changed number counts from the next build on, with no command to remember, and builds nothing again for it.
    def test_a_changed_number_counts_at_the_next_build(self):
        self.write_limit("4")
        self.configure()
        self.build()
        made = (self.folder / "build" / "made.txt").stat().st_mtime_ns
        self.write_limit("2")
        self.assertEqual(self.build().returncode, 0)
        self.assertEqual(self.pools(), {"compilers": "2"})
        self.assertEqual((self.folder / "build" / "made.txt").stat().st_mtime_ns, made)

    # The file taken away: Ninja's own limit again.
    def test_the_file_can_be_removed(self):
        self.write_limit("4")
        self.configure()
        (self.folder / LIMIT_FILE).unlink()
        done = self.build()
        self.assertEqual(done.returncode, 0, done.stdout)
        self.assertEqual(self.pools(), {})

    # Anything but a whole number from 1 stops the build, naming the file, rather than building without a limit.
    def test_a_wrong_number_is_refused(self):
        for text in ["", "0", "-2", "four", "4 6", "2.5"]:
            self.write_limit(text)
            done = self.configure()
            self.assertNotEqual(done.returncode, 0, text)
            self.assertIn(LIMIT_FILE, done.stderr)


# The compiler's own build.
class CaracalsBuild(unittest.TestCase):
    # The runtime's clang runs are custom commands, which CMake's limit on compiling doesn't reach.
    def test_every_clang_command_is_in_the_pool(self):
        text = (TOOLS.parent / "src" / "runtime" / "CMakeLists.txt").read_text(encoding="utf-8")
        commands = re.findall(r"add_custom_command\(\n.*?\n *\)\n", text, re.DOTALL)
        compiling = [command for command in commands if "${RUNTIME_CLANG}" in command]
        self.assertEqual(len(compiling), 2)
        for command in compiling:
            self.assertIn("${IN_COMPILERS_POOL}", command)

    # Set before the folders that compile, or their targets would miss it.
    def test_the_limit_is_set_before_anything_is_compiled(self):
        text = (TOOLS.parent / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertIn("include(tools/compilers_at_once.cmake)", text)
        self.assertLess(text.index("include(tools/compilers_at_once.cmake)"), text.index("add_subdirectory("))


if __name__ == "__main__":
    unittest.main(verbosity=1)
