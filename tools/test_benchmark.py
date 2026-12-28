"""Tests of tools/benchmark.py: python -I -B tools/test_benchmark.py"""

import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import benchmark  # noqa: E402
import tests_program  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent


# A program that prints what `answer` gives for its steps, without starting anything.
def pretend(name, answer=lambda steps: (2.5, 0.5), steps=100):
    return benchmark.Program(name, lambda steps: [name, str(steps)], steps), answer


def run_pretending(programs):
    answers = {program.name: answer for program, answer in programs}
    return lambda command: " ".join(repr(number) for number in answers[command[0]](int(command[1])))


class CaracalsBoxTest(unittest.TestCase):
    def test_the_gas_is_the_examples_own_with_one_long_run(self):
        example = "Gas := struct\n    time: f64\n\n# Four gases.\ngases := [fill(1)]\nprint(gases)\n"
        box = benchmark.caracal_box(example, 300)
        self.assertTrue(box.startswith("Gas := struct\n    time: f64\n"), box)
        self.assertIn("for i in 1 .. 300 do", box)
        self.assertNotIn("gases :=", box)

    def test_an_example_without_the_line_it_is_cut_at_is_told(self):
        with self.assertRaisesRegex(benchmark.BenchmarkProblem, "gases := "):
            benchmark.caracal_box("print(1)\n", 300)


class AnswersTest(unittest.TestCase):
    def check(self, programs):
        with mock.patch.object(benchmark, "output_of", run_pretending(programs)):
            benchmark.check_answers([program for program, _ in programs])

    def test_answers_apart_by_rounding_alone_are_the_same(self):
        self.check([pretend("Caracal"), pretend("C++", lambda steps: (2.5 * (1 + 1e-13), 0.5))])

    def test_another_answer_is_told_with_both(self):
        for other in [(2.5001, 0.5), (2.5, 0.5001), (float("nan"), 0.5), (2.5,)]:
            with self.assertRaisesRegex(benchmark.BenchmarkProblem, "got .* Caracal 2.5 0.5, after"):
                self.check([pretend("Caracal"), pretend("C++", lambda steps: other)])

    def test_every_program_is_asked_for_the_same_steps(self):
        asked = []
        programs = [pretend(name, lambda steps: asked.append(steps) or (1.0, 1.0), steps)
                    for name, steps in [("Caracal", 100), ("Python", 7)]]
        self.check(programs)
        self.assertEqual(asked, [benchmark.CHECK_STEPS] * 2)


class TimesTest(unittest.TestCase):
    # 1000 particles, 101 steps against 1: 100,000 particle steps in half a millisecond are 5 ns each.
    def test_starting_the_program_is_left_out(self):
        self.assertAlmostEqual(benchmark.nanoseconds(long=0.0305, short=0.03, steps=101), 5.0)

    # The programs take turns, so a slow moment of the machine doesn't fall on one alone.
    def test_the_quickest_of_the_rounds_counts_and_the_programs_take_turns(self):
        times = {("A", 101): [0.9, 0.3, 0.5], ("A", 1): [0.1, 0.2, 0.3],
                 ("B", 101): [0.6, 0.7, 0.8], ("B", 1): [0.4, 0.2, 0.3]}
        order = []

        def seconds(command):
            key = (command[0], int(command[1]))
            order.append(command[0])
            return times[key].pop(0)

        programs = [pretend(name, steps=101)[0] for name in "AB"]
        with mock.patch.object(benchmark, "seconds_of", seconds):
            timed = benchmark.time_programs(programs, rounds=3)
        self.assertAlmostEqual(timed["A"], 2000.0)
        self.assertAlmostEqual(timed["B"], 4000.0)
        self.assertEqual(order, ["A", "A", "B", "B"] * 3)


class TableTest(unittest.TestCase):
    def test_each_row_is_set_against_caracal(self):
        times = {"Caracal": 1.52, "C++, Clang": 1.49, "numpy": 34.4, "Python": 577.0}
        self.assertEqual(benchmark.table(times), "\n".join([
            "| | One particle, one step | Time against Caracal's |",
            "|---|---|---|",
            "| Caracal | 1.5 ns | |",
            "| C++, Clang | 1.5 ns | 0.98 times |",
            "| numpy | 34 ns | 23 times |",
            "| Python | 580 ns | 380 times |",
        ]))


class ProgramsTest(unittest.TestCase):
    # The real programs, built and run for a few steps: times are only worth comparing for the same work.
    def test_every_program_gets_caracals_answer(self):
        built = [path for path in (ROOT / "build" / preset / "caracal.exe" for preset in ("release", "debug"))
                 if path.exists()]
        if not built:
            self.skipTest("no caracal.exe is built")
        newest = max(built, key=lambda path: path.stat().st_mtime)
        with mock.patch.dict(os.environ, tests_program.environment()), \
                tempfile.TemporaryDirectory(prefix="caracal-benchmark-") as folder:
            programs = benchmark.box_programs(ROOT, newest, Path(folder))
            self.assertEqual([program.name for program in programs if program.name != "Python with numpy"],
                             ["Caracal", "C++, Clang", "C++, GCC", "Python"])
            benchmark.check_answers(programs)

    def test_without_numpy_its_row_is_left_out_and_told(self):
        told = []
        with mock.patch.object(benchmark, "has_numpy", lambda: False), \
                mock.patch.object(benchmark, "output_of", lambda command: ""), \
                mock.patch("builtins.print", lambda *words, **_: told.append(" ".join(map(str, words)))):
            with tempfile.TemporaryDirectory(prefix="caracal-benchmark-") as folder:
                programs = benchmark.box_programs(ROOT, Path("caracal"), Path(folder))
        self.assertNotIn("Python with numpy", [program.name for program in programs])
        self.assertIn("numpy", "".join(told))


if __name__ == "__main__":
    unittest.main()
