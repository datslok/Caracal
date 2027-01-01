"""Tests of tools/benchmark.py: python -I -B tools/test_benchmark.py"""

import os
import sys
import tempfile
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import benchmark  # noqa: E402
import tests_program  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent

# Examples built and run beside each other: one after another they took 26 s. A compiler each, so far below the eight
# a computer may be held to (compilers-at-once.txt).
EXAMPLES_AT_ONCE = 4


# An example of one piece of work a step, checked at 100 steps; the short run does 1.
def pretend_example(**changed):
    usual = {"name": "Pretend", "piece": "one step", "file": "pretend", "source": lambda root, size: "",
             "work": lambda size: size, "check": 100, "short": 1, "compiled": 101, "python": 101, "numpy": 101}
    return benchmark.Example(**{**usual, **changed})


# A program that prints what `answer` gives for its size, without starting anything.
def pretend(name, answer=lambda size: (2.5, 0.5), size=100):
    return benchmark.Program(name, lambda size: [name, str(size)], size), answer


def run_pretending(programs):
    answers = {program.name: answer for program, answer in programs}
    return lambda command: " ".join(repr(number) for number in answers[command[0]](int(command[1])))


class CaracalsProgramsTest(unittest.TestCase):
    # Each is the example itself with another size, so a changed example can't be timed as it was before.
    def source(self, name, size, part=""):
        example = next(example for example in benchmark.EXAMPLES if (example.file, example.part) == (name, part))
        return example.source(ROOT, size)

    def test_the_gas_is_the_examples_own_with_one_long_run(self):
        box = self.source("particle_box", 300)
        self.assertIn("step(mut self, dt: f64) :=", box)
        self.assertIn("for i in 1 .. 300 do", box)
        self.assertNotIn("gases :=", box)

    def test_the_throw_takes_the_steps_asked_for_and_still_prints_each_quarter_second(self):
        throw = self.source("projectile", 4000)
        self.assertIn("const dt := 0.00025 ", throw)
        self.assertIn("if step % 1000 == 0 then", throw)

    def test_the_drum_stops_at_the_size_asked_for_and_is_not_animated(self):
        drum = self.source("membrane", 128)
        self.assertIn("for size in [32, 64, 128] do", drum)
        self.assertNotIn("animate(", drum)

    # The example's row first, its exact cube as it is; the second row differs by the cube alone.
    def test_the_planets_fly_the_years_asked_for_with_the_exact_cube_and_the_fast_one(self):
        exact, fast = [example.source(ROOT, 30) for example in benchmark.EXAMPLES if example.file == "planets"]
        self.assertIn("while system.time < 30 do", exact)
        self.assertNotIn("animate(", exact)
        self.assertIn("gap.length()³", exact)
        self.assertIn("fastPower(gap.length(), 3)", fast)
        self.assertEqual(fast.replace("fastPower(gap.length(), 3)", "gap.length()³"), exact)

    def test_each_ball_bounces_as_the_example_does_from_a_height_of_its_own(self):
        balls = self.source("bounce", 50)
        self.assertIn("for ball in 1 .. 50 do\n", balls)
        self.assertIn("\n    heights := [10.0 + ball * 1e-6]", balls)
        self.assertIn("\n    while heights[last] * kept² >= 0.01 do heights.append(heights[last] * kept²)\n", balls)
        self.assertEqual(balls.count("print("), 1)

    def test_fibonacci_is_asked_for_one_number(self):
        fib = self.source("fib", 25)
        self.assertTrue(fib.endswith("\nprint(fib(25))\n"), fib)
        self.assertEqual(fib.count("print("), 1)

    def test_each_integral_is_the_examples_line_with_more_strips(self):
        circle, sine = self.source("integrate", 7000, "circle"), self.source("integrate", 7000, "sine")
        self.assertTrue(circle.endswith("\nprint(2 * integrate(x => √(1 - x²), -1, 1, 7000))\n"), circle)
        self.assertTrue(sine.endswith("\nprint(integrate(sin, 0, π, 7000))\n"), sine)
        self.assertEqual((circle.count("print("), sine.count("print(")), (1, 1))

    def test_the_wave_takes_the_steps_asked_for(self):
        wave = self.source("interference", 9)
        self.assertIn("const steps := 9\n", wave)
        self.assertNotIn("compare(", wave)
        self.assertNotIn("animateAll(", wave)
        self.assertIn("for step in 1 .. steps do e.step()", wave)
        self.assertNotIn("decimals =", wave)

    def test_an_example_without_the_text_to_change_is_told(self):
        for text in ["print(1)\n", "dt := 1\ndt := 1\n"]:
            with self.assertRaisesRegex(benchmark.BenchmarkProblem, "projectile.car .* dt := 1"):
                benchmark.replaced("projectile", text, {"dt := 1": "dt := 2"})


class AnswersTest(unittest.TestCase):
    def check(self, programs):
        with mock.patch.object(benchmark, "output_of", run_pretending(programs)):
            benchmark.check_answers(pretend_example(), [program for program, _ in programs])

    def test_answers_apart_by_rounding_alone_are_the_same(self):
        self.check([pretend("Caracal"), pretend("C++", lambda size: (2.5 * (1 + 1e-13), 0.5))])

    # As the little of a wave that is past a wall: a mistake may show nowhere else.
    def test_answers_next_to_nothing_must_be_the_same_too(self):
        with self.assertRaises(benchmark.BenchmarkProblem):
            self.check([pretend("Caracal", lambda size: (3e-15, 1.0)), pretend("C++", lambda size: (8e-16, 1.0))])

    def test_another_answer_is_told_with_both(self):
        for other in [(2.5001, 0.5), (2.5, 0.5001), (float("nan"), 0.5), (2.5,)]:
            with self.assertRaisesRegex(benchmark.BenchmarkProblem, "Pretend: C.* got .* Caracal 2.5 0.5"):
                self.check([pretend("Caracal"), pretend("C++", lambda size: other)])

    def test_every_program_is_asked_for_the_same_size(self):
        asked = []
        programs = [pretend(name, lambda size: asked.append(size) or (1.0, 1.0), size)
                    for name, size in [("Caracal", 100), ("Python", 7)]]
        self.check(programs)
        self.assertEqual(asked, [100, 100])


class TimesTest(unittest.TestCase):
    # 1000 pieces a step, 101 steps against 1: 100,000 pieces in half a millisecond are 5 ns each.
    def test_starting_the_program_is_left_out(self):
        example = pretend_example(work=lambda size: 1000 * size)
        self.assertAlmostEqual(benchmark.nanoseconds(example, long=0.0305, short=0.03, size=101), 5.0)

    # The drum's work grows with the cube of its size: (15² · 32 + 31² · 64) points, then 63² · 128 more.
    def test_the_drums_work_is_every_size_up_to_the_largest(self):
        self.assertEqual(benchmark.drum_work(32), 68704)
        self.assertEqual(benchmark.drum_work(64), 68704 + 508032)

    # fib(2) calls fib(1) and fib(0): three calls. fib(5) makes 15.
    def test_fibonaccis_work_is_its_calls(self):
        self.assertEqual([benchmark.fib_calls(n) for n in [0, 1, 2, 5]], [1, 1, 3, 15])

    # The programs take turns, so a slow moment of the machine doesn't fall on one alone.
    def test_the_quickest_of_the_rounds_counts_and_the_programs_take_turns(self):
        times = {("A", 101): [0.9, 0.3, 0.5], ("A", 1): [0.1, 0.2, 0.3],
                 ("B", 101): [0.6, 0.7, 0.8], ("B", 1): [0.4, 0.2, 0.3]}
        order = []

        def seconds(command):
            key = (command[0], int(command[1]))
            order.append(command[0])
            return times[key].pop(0)

        example = pretend_example(work=lambda size: 1000 * size)
        programs = [pretend(name, size=101)[0] for name in "AB"]
        rounds = []
        with mock.patch.object(benchmark, "seconds_of", seconds):
            timed = benchmark.time_programs(example, programs, rounds=3, tell_round=lambda: rounds.append(1))
        self.assertAlmostEqual(timed["A"], 2000.0)
        self.assertAlmostEqual(timed["B"], 4000.0)
        self.assertEqual(order, ["A", "A", "B", "B"] * 3)
        self.assertEqual(len(rounds), 3)


class TableTest(unittest.TestCase):
    def test_each_example_is_a_row_set_against_caracal(self):
        box = {"Caracal": 1.52, "C++, Clang": 1.49, "C++, GCC": 1.6, "Python with numpy": 34.4, "Python": 577.0}
        throw = {"Caracal": 0.7, "C++, Clang": 0.28, "C++, GCC": 0.7, "Python": 140.0}
        examples = [pretend_example(name="The box", piece="one particle, one step"), pretend_example(name="A throw")]
        self.assertEqual(benchmark.table(list(zip(examples, [box, throw]))), "\n".join([
            "| | What is timed | Caracal | C++, Clang | C++, GCC | Python with numpy | Python |",
            "|---|---|---|---|---|---|---|",
            "| The box | one particle, one step | 1.5 ns | 0.98 times | 1.1 times | 23 times | 380 times |",
            "| A throw | one step | 0.70 ns | 0.40 times | 1.0 times | | 200 times |",
        ]))


class ProgramsTest(unittest.TestCase):
    # The real programs, built and run at a small size: times are only worth comparing for the same work.
    def test_every_program_gets_caracals_answer(self):
        built = [path for path in (ROOT / "build" / preset / "caracal.exe" for preset in ("release", "debug"))
                 if path.exists()]
        if not built:
            self.skipTest("no caracal.exe is built")
        newest = max(built, key=lambda path: path.stat().st_mtime)

        def names_checked(example):
            with tempfile.TemporaryDirectory(prefix="caracal-benchmark-") as folder:
                programs = benchmark.example_programs(ROOT, newest, Path(folder), example)
                try:
                    benchmark.check_answers(example, programs)
                except benchmark.BenchmarkProblem as problem:
                    return str(problem)
            return [program.name for program in programs]

        wanted = [name for name in benchmark.COLUMNS if name != "Python with numpy" or benchmark.has_numpy()]
        with mock.patch.dict(os.environ, tests_program.environment()), ThreadPoolExecutor(EXAMPLES_AT_ONCE) as pool:
            for example, names in zip(benchmark.EXAMPLES, pool.map(names_checked, benchmark.EXAMPLES)):
                with self.subTest(example.name):
                    self.assertEqual(names, wanted)

    # Two rows may share a file, as the planets' do: one's programs must never be taken for the other's.
    def test_each_example_is_built_in_a_folder_of_its_own(self):
        folders = []

        def programs(root, caracal, folder, example):
            self.assertTrue(folder.is_dir())
            folders.append(folder)
            return []

        with mock.patch.object(benchmark, "example_programs", programs), \
                mock.patch.object(benchmark, "check_answers"), mock.patch.object(benchmark, "time_programs"), \
                tempfile.TemporaryDirectory(prefix="caracal-benchmark-") as folder:
            benchmark.timed_examples(ROOT, Path("caracal"), Path(folder), rounds=1)
        self.assertEqual(len(set(folders)), len(benchmark.EXAMPLES))

    # A part of an example's file is named to the C++ compiler and to Python alike.
    def test_a_part_is_asked_for_by_name(self):
        built = []
        with mock.patch.object(benchmark, "has_numpy", lambda: True), \
                mock.patch.object(benchmark, "output_of", lambda command: built.append(command)), \
                tempfile.TemporaryDirectory(prefix="caracal-benchmark-") as folder:
            programs = benchmark.example_programs(ROOT, Path("caracal"), Path(folder),
                                                  pretend_example(part="sine"))
            commands = {program.name: program.command(100) for program in programs}
        self.assertEqual(["-DPART=sine" in command for command in built], [False, True, True])
        self.assertEqual(commands["Python"][-2:], [100, "sine"])
        self.assertEqual(commands["Python with numpy"][-2:], [100, "sine"])

    def names_and_told(self, example, has_numpy):
        told = []
        with mock.patch.object(benchmark, "has_numpy", lambda: has_numpy), \
                mock.patch("builtins.print", lambda *words, **_: told.append(" ".join(map(str, words)))):
            programs = benchmark.example_programs(ROOT, Path("caracal"), Path("folder"), example)
        return [program.name for program in programs], "".join(told)

    def test_without_numpy_its_column_is_left_out_and_told(self):
        names, told = self.names_and_told(pretend_example(), has_numpy=False)
        self.assertNotIn("Python with numpy", names)
        self.assertIn("numpy", told)

    def test_with_numpy_nothing_is_told(self):
        names, told = self.names_and_told(pretend_example(), has_numpy=True)
        self.assertEqual(names, benchmark.COLUMNS)
        self.assertEqual(told, "")


if __name__ == "__main__":
    unittest.main()
