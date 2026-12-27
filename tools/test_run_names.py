"""Tests of tools/run_names.py: python -I -B tools/test_run_names.py"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import run_names  # noqa: E402


class RowNames(unittest.TestCase):
    # However the program is written: bare, by a path with either slash, with .exe, in capitals.
    def test_what_each_command_is_called(self):
        for command, name in [
                (["ninja", "-C", "build/release"], "Build"),
                (["C:\\msys64\\ucrt64\\bin\\Ninja.EXE", "-C", "build/debug"], "Build"),
                (["cmake", "--build", "build/release"], "Build"),
                (["g++", "-c", "a.cpp"], "Build"),
                (["build/release/tests.exe", "look"], "Tests"),
                (["build/release/compile_speed.exe"], "compile_speed"),
                (["python", "-I", "tools/plant.py", "p.txt"], "Planted bugs"),
                (["C:/x y/python.exe", "-I", "-X", "utf8", "C:\\x y\\tools\\run_checks.py"], "Checks"),
                (["python", "-I", "tools/random_programs.py", "--count", "3"], "Random programs"),
                (["python", "-I", "tools/update_messages.py"], "Messages"),
                (["python", "-I", "tools/blind_reader.py", "run", "lists", "abc"], "Blind reader")]:
            self.assertEqual(run_names.row_name(command), name, command)

    # A file only named isn't what runs, nor is a tool's quick test the tool.
    def test_a_script_only_named(self):
        for command in [["python", "-c", "tools/plant.py"], ["python", "-m", "plant.py"],
                        ["python", "tools/personal_check.py", "plant.py"], ["python", "tools/test_plant.py"]]:
            self.assertEqual(run_names.row_name(command), "python", command)


class HiddenCount(unittest.TestCase):
    # CMake passes on to Ninja what stands after its own --.
    def test_a_quiet_build(self):
        for command in [["ninja", "--quiet", "-C", "build/release"], ["C:/x/ninja.exe", "-C", "x", "--quiet"],
                        ["cmake", "--build", "build/release", "--", "--quiet"]]:
            self.assertTrue(run_names.hides_count(command), command)

    def test_others(self):
        for command in [["ninja", "-C", "build/release"], ["git", "fetch", "--quiet"],
                        ["python", "tools/x.py", "ninja", "--quiet"]]:
            self.assertFalse(run_names.hides_count(command), command)


if __name__ == "__main__":
    unittest.main(verbosity=1)
