"""Tests of tools/random_programs.py and tools/random_lists.py: python -I -B tools/test_random_programs.py"""

import contextlib
import functools
import io
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import progress_lines  # noqa: E402
import random_lists  # noqa: E402
import random_programs  # noqa: E402
import run  # noqa: E402
from random_lists import Line  # noqa: E402

# Stands in for caracal, called as it is: `run <file> --set ...`. The programs these tests write are Python already;
# a line "wrong = 1" makes it print too much, "crash = 1" makes it fail.
STAND_IN = """
import sys
text = open(sys.argv[2], encoding="utf-8").read()
if "crash" in text:
    print("error: freed twice at line", len(text.splitlines()), file=sys.stderr)
    sys.exit(3)
exec(text.replace("wrong = 1", "print('more')"))
"""

# The lists of numbers each maker slices, and a slice's ends, those of a slice of a slice too.
NUMBER_PLACES = [["a", "b", "c"], ["a", "b", r"[gh]\[\d\]"], ["a", "b", r"s\.points", r"u\.points"]]
ENDS = r"(?:\[[^\[\]\n]*\.\.[^\[\]\n]*\])+"


def line(text, *body, kept=False):
    return Line(text, text, list(body), kept)


def texts(lines):
    return random_programs.program_text(lines, "caracal")


# A made program's text, made once however many tests read it.
@functools.cache
def made_text(seed):
    return random_programs.program_text(random_lists.make_program(seed), "caracal")


def write_stand_in(folder, text):
    path = Path(folder) / "stand_in.py"
    path.write_text(text, encoding="utf-8", newline="\n")
    return [sys.executable, "-I", str(path)]


class MakingTest(unittest.TestCase):
    def test_a_seed_always_makes_the_same_program(self):
        for seed in range(10):
            self.assertEqual(random_lists.make_program(seed), random_lists.make_program(seed))
        self.assertNotEqual(random_lists.make_program(0), random_lists.make_program(3))

    def test_the_three_kinds_take_turns(self):
        self.assertNotIn(" g :=", texts(random_lists.make_program(0)))
        self.assertIn("g := [[n, 2], [3]]", texts(random_lists.make_program(1)))
        self.assertIn("Ship := struct", texts(random_lists.make_program(2)))

    # A kind of statement never made would be tested by nothing, in silence.
    def test_every_kind_of_statement_is_made(self):
        for maker in random_lists.MAKERS:
            made = set()
            for seed in range(300):
                program = maker(seed)
                program.make()
                made |= program.made
            self.assertEqual(sorted(made), sorted(set(maker.KINDS)))

    # Each first line that may say `-> look` says it in some programs and not in others; the interface and the function
    # types asking for one are used.
    def test_written_looks_are_made_beside_worked_out_ones(self):
        firsts = {}
        for seed in range(2, 60, 3):
            made = made_text(seed)
            for name, written in re.findall(r"^(\w+)(?:\[.*?\])?\(.*?\)( -> look .*?)? :=", made, re.MULTILINE):
                firsts.setdefault(name, set()).add(bool(written))
            self.assertIn("track(self) -> look List[i64]\n", made)
            self.assertIn("pick: (List[i64], i64) -> look List[i64]", made)
        both = {name for name, kinds in firsts.items() if kinds == {True, False}}
        self.assertEqual(sorted(both), ["eitherPoints", "firstLong", "firstOf", "found", "grown", "itemsOf",
                                        "longerPair", "orMade", "pointsOf", "refitted", "rowOf", "shipOr", "taller"])

    # Each first line that may say `-> nothing` says it in some programs and not in others, in every maker; and each
    # function type giving nothing is given named and unnamed functions.
    def test_answers_are_dropped_in_every_way(self):
        takers = {"feed", "forEach", "handOver", "often", "visit", "eachShip", "handShip", "stepOne", "stepAll",
                  "stepWith", "fly"}
        shared = ["bump", "feed", "forEach", "handOver", "often", "stepAll", "stepOne", "stepWith", "tell",
                  "tossGrown", "tossKept", "tossLonger", "tossMade", "tossOr", "visit"]
        ships = ["eachShip", "fly", "handShip", "tossPoints", "tossShip"]
        for maker, expected in [(0, shared), (1, shared), (2, shared + ships)]:
            made = [made_text(seed).splitlines() for seed in range(maker, 1500, 3)]
            for name in expected:
                firsts = {") -> nothing :=" in text for lines in made for text in lines
                          if re.match(rf"{name}\W", text) and ":=" in text}
                self.assertEqual(firsts, {True, False}, name)
            for name in takers & set(expected):
                # `often` calls what takes no inputs, so only unnamed ones are given.
                given = {"=>" in text for lines in made for text in lines if re.match(rf" +{name}\(", text)}
                self.assertEqual(given, {True} if name == "often" else {True, False}, name)

    # Where a function's type says `mut`, a named function changing its input is given, one only looking, and unnamed
    # ones changing it, in every maker; a ship too in the holder's (function-values.md).
    def test_changing_function_types_are_given_changers_and_lookers(self):
        lists = {"stepOne": [", bump)", ", tell)", "xs => xs.append("],
                 "stepAll": [", bump)", ", tell)", "xs => xs.append("],
                 "stepWith": [", grow)", "(xs, m) => xs.append(m)"]}
        for maker in range(3):
            calls = [text.strip() for seed in range(maker, 3000, 3)
                     for text in made_text(seed).splitlines()]
            for name, wanted in [*lists.items(), *([("fly", [", pointsOf)", "ship => refit("])] if maker == 2 else [])]:
                given = [text for text in calls if text.startswith(f"{name}(")]
                for piece in wanted:
                    self.assertTrue(any(piece in text for text in given), (maker, name, piece))

    # A row is changed by its position, and through a function giving it back: replaced, grown, named, given on.
    # A slice given back and a whole row, both named with `slice`.
    def test_slices_have_their_type_written(self):
        lines = [text for seed in range(1, 600, 3)
                 for text in made_text(seed).splitlines()]
        for shape in [r"part\d*: slice List\[i64\] = mut part", r"row\d*: slice List\[i64\] = mut [gh]\[",
                      r"row\d*: slice List\[i64\] = mut rowIn\("]:
            self.assertTrue(any(re.match(" *" + shape, line) for line in lines), shape)

    # A row, a slice given back and a struct, each named only to look at.
    def test_looks_have_their_type_written(self):
        lines = [text for seed in range(600)
                 for text in made_text(seed).splitlines()]
        for shape in [r"row\d*: look List\[i64\] = [gh]\[", r"part\d*: look List\[i64\] = part",
                      r"seen\d*: look Ship = fleet\["]:
            self.assertTrue(any(re.match(" *" + shape, line) for line in lines), shape)

    def test_rows_given_back_are_changed(self):
        lines = [text for seed in range(1, 600, 3)
                 for text in made_text(seed).splitlines()]
        for shape in [r"rowIn\(.*\) = ", r"rowIn\(.*\)\.append\(", r"row\d* := mut rowIn\(",
                      r"row\d*: List\[i64\] = mut rowIn\(", r"stepOne\(rowIn\("]:
            self.assertTrue(any(re.match(" *" + shape, line) for line in lines), shape)
            self.assertTrue(any(re.match(" *" + shape.replace(r"rowIn\(.*\)", r"[gh]\[\d\]").replace(
                r"rowIn\(", r"[gh]\["), line) for line in lines), shape)

    # Each first line that may say `-> mut` says it in some programs and not in others, in every maker, `slice` where it
    # gives one; one that changes what a call of itself gives always says it, and so do interfaces and function types.
    def test_written_muts_are_made_beside_worked_out_ones(self):
        shared = {"rowIn": "List[i64]", "partIn": "slice List[i64]", "partOrAll": "slice List[i64]", "cellIn": "i64",
                  "itemIn": "T"}
        ships = {"shipIn": "Ship", "listIn": "List[i64]", "pileIn": "List[T]", "deck": "List[i64]",
                 "hold": "slice List[i64]"}
        for maker, expected in [(0, shared), (1, shared), (2, shared | ships)]:
            made = "".join(made_text(seed) for seed in range(maker, 60, 3))
            for name, given in expected.items():
                inputs = r"\((?:[^()\n]|\(.*?\))*\)"
                written = re.findall(rf"^ *{name}(?:\[T\])?{inputs}(.*?) :=", made, re.MULTILINE)
                self.assertEqual(set(written), {"", f" -> mut {given}"}, (maker, name))
            for always in ["deepRow(mut rows: List[List[i64]], i: i64, n: i64) -> mut List[i64] :=",
                           "pick: (mut List[List[i64]], i64) -> mut List[i64])",
                           "pick: (mut List[i64], i64) -> mut slice List[i64])",
                           "pick: (mut List[i64], i64) -> mut i64)"]:
                self.assertTrue(always in made, (maker, always))
        self.assertTrue("    deck(mut self) -> mut List[i64]\n" in made)

    # What is given back is written into, grown, replaced, looped over, named and given on; and each function type
    # giving it is given named and unnamed functions.
    def test_what_is_given_back_is_changed_in_every_way(self):
        lists = [r"partIn\(.*\) = \d", r"partIn\(.*\) = \[", r"for \w+ in mut partIn\(", r"\w+ := mut partOrAll\(",
                 r"\w+ := partIn\(", r"cellIn\(.*\) \+?= ", r"itemIn\(.*\) \+?= \d", r"\w+ := mut cellIn\(",
                 r"\w+ := cellIn\(", r"deepRow\(.*\)\.append\(", r"itemIn\(.*\)\.append\(", r"itemIn\(.*\) = \[",
                 r"partIn\(itemIn\(.*\) = ", r"growBy\(.*, itemIn\)", r"growBy\(.*=>", r"fillBy\(.*, partIn\)",
                 r"fillBy\(.*=> xs\[", r"setBy\(.*, cellIn\)", r"setBy\(.*=>"]
        ships = [r"shipIn\(.*\)\.points\.append\(", r"shipIn\(.*\)\.id = ", r"shipIn\(.*\) = Ship\(",
                 r"\w+ := mut shipIn\(", r"listIn\(p\)\.append\(", r"pileIn\(k\)\.append\(", r"addToDeck\(",
                 r".*\.deck\(\)\.append\(", r".*\.hold\(.*\) = "]
        for maker, wanted in [(0, lists), (1, lists), (2, lists + ships)]:
            made = "".join(made_text(seed) for seed in range(maker, 3000, 3))
            for shape in wanted:
                self.assertTrue(re.search(rf"(?m)^ +(?:if .* then )?{shape}", made), (maker, shape))

    # A slice of rows or ships: new ones or a whole list moved in, copied from the same list, traded, looped over, one
    # element changed, and copied to grow.
    def test_slices_of_rows_and_ships_are_changed_in_every_way(self):
        made = {maker: "".join(made_text(seed) for seed in range(maker, 3000, 3))
                for maker in (1, 2)}
        for maker, places in [(1, ["g", "h"]), (2, ["fleet", r"s\.rows", r"u\.rows"])]:
            for place in places:
                part = place + r"\[[^\[\]]*\.\.[^\[\]]*\]"
                for shape in [rf"{part} = \[", rf"{part} = more\d*$", rf"{part} = {part}\.copy\(\)", rf"{part}, {part} = ",
                              rf"for \w+ in mut {part}", rf"{part}\[\d\]\.?\S*\.append\(", rf"\w+ := {part}\.copy\(\)"]:
                    self.assertTrue(re.search(rf"(?m)^ +{shape}", made[maker]), (maker, shape))
        for maker, one, other in [(1, "g", "h"), (2, r"s\.rows", r"u\.rows")]:
            for shape in [rf"{one}\[.*\.\..*\] = {other}$", rf"{one}\[.*\.\..*\], {other}\[.*\.\..*\] = "]:
                self.assertTrue(re.search(rf"(?m)^ +{shape}", made[maker]), (maker, shape))

    # A slice of numbers in every maker, of a list and of one inside a grid or a ship: read, looped over, filled,
    # overwritten in each way, from an overlapping part of its own list too, one number changed, traded, copied to grow.
    def test_slices_of_numbers_are_used_in_every_way(self):
        ends = ENDS
        for maker, places in enumerate(NUMBER_PLACES):
            made = "".join(made_text(seed) for seed in range(maker, 3000 if maker else 1500, 3))
            other = f"(?:{'|'.join(places)})"
            for place in places:
                part = place + ends
                for shape in [rf"print\({part}, {part}\.len\(\), total\({part}\)\)", rf"for \w+ in {part}",
                              rf"for \w+ in mut {part}", rf"{part} = \d$", rf"{part} = \[", rf"{part} = more\d*$",
                              rf"{part} = {other}$", rf"{part} = {other}{ends}\.copy\(\)", rf"({place}){ends} = \1{ends}$",
                              rf"{part}\[\d\] \+?= ", rf"{part}\[last\] \+?= ", rf"({place}){ends}, \1{ends} = ",
                              rf"({place}){ends}, (?!\1){other}{ends} = ", rf"({place}){ends} = (?!\1){other}{ends}$",
                              rf"\w+ := {part}\.copy\(\)"]:
                    self.assertTrue(re.search(rf"(?m)^ +{shape}", made), (maker, shape))

    # An end left out or not, taken in or not, counted from the front or the back, in a variable, and a slice of a slice.
    def test_the_ends_of_a_slice_are_written_in_every_way(self):
        made = "".join(made_text(seed) for seed in range(0, 1500, 3))
        start, end = r"(?:\d|n|n [+-] \d)", r"(?:\d|n|n [+-] \d)"
        back = r"(?:last|last - \d|a\.len\(\) - \d)"
        for ends in [r"\.\.", rf"\.\. {end}", rf"\.\.< {end}", rf"\.\. {back}", rf"{start} \.\.", rf"{start} <\.\.",
                     rf"{start} \.\. {end}", rf"{start} \.\.< {end}", rf"{start} <\.\. {end}", rf"{start} <\.\.< {end}",
                     rf"{start} \.\. {back}", rf"{start} <\.\. {back}", rf"{back} \.\.", rf"{back} \.\. {back}",
                     rf"{back} \.\.< {back}", rf"{back} <\.\. {back}", rf"{back} <\.\.< {back}", r"n - 1 \.\. n - 2",
                     r"\d \.\.\]\[\d \.\. \d"]:
            self.assertTrue(re.search(rf"(?m)^ +.*\ba\[{ends}\]", made), ends)

    # A slice of numbers with a name, in every maker: to change or only to look, its type written or not, written into in
    # each way, a slice of it named too, and what lies beside it changed while it is looked at.
    def test_slices_of_numbers_are_named(self):
        for maker, places in enumerate(NUMBER_PLACES):
            made = "".join(made_text(seed) for seed in range(maker, 3000, 3))
            for place in places:
                part = place + ENDS
                for shape in [rf"part\d+ := mut {part}$", rf"part\d+: slice List\[i64\] = mut {part}$",
                              rf"part\d+ := {part}$", rf"part\d+: look List\[i64\] = {part}$"]:
                    self.assertTrue(re.search(rf"(?m)^ +{shape}", made), (maker, shape))
            for shape in [r"part\d+ = \d$", r"part\d+ = \[", r"part\d+ = more\d+$", rf"part\d+ = .*{ENDS}$",
                          r"part\d+\[last\] \+?= \d", r"for \w+ in mut part\d+ do$", r"inner\d+ := mut part\d+\[",
                          r"inner\d+ = ", rf"(part\d+) := (\w+(?:\.points|\[\d\])?){ENDS}\n +\2\[0\] = \d\n +print\(\1"]:
                self.assertTrue(re.search(rf"(?m)^ +{shape}", made), (maker, shape))

    # A name an `if` picked, on one line or in its branches: two slices, a slice or a whole list, to change or to look.
    def test_slices_are_picked_by_an_if(self):
        for maker in range(3):
            made = "".join(made_text(seed) for seed in range(maker, 3000, 3))
            shapes = [rf"pick\d+ := if .* then mut .*{ENDS} else mut .*{ENDS}$",
                      rf"pick\d+: slice List\[i64\] = if .* then mut .*{ENDS} else mut .*$",
                      rf"pick\d+ := if (?!.*mut ).*{ENDS}", rf"pick\d+ := mut .*{ENDS}$",
                      rf"pick\d+: slice List\[i64\] = mut .*{ENDS}$", rf"pick\d+ := (?!mut |if ).*{ENDS}$",
                      r"pick\d+ = \[", r"pick\d+ = \d$", r"pick\d+\[0\] \+= "]
            whole = [[], [r"[gh]\[\d\]"], [r"[su]\.points"]][maker]
            shapes += [rf"pick\d+: slice List\[i64\] = (?:if .* )?mut {place}$" for place in whole]
            for shape in shapes:
                self.assertTrue(re.search(rf"(?m)^ +{shape}", made), (maker, shape))

    # Each function that changes a slice says so in some programs and is worked out in others, and is given a slice, a
    # named one and a whole list; and two slices of one list, both changed or one only read.
    def test_slices_are_given_to_functions(self):
        for maker, places in enumerate(NUMBER_PLACES):
            made = "".join(made_text(seed) for seed in range(maker, 3000, 3))
            for name in ["climb", "addTo", "turnEnds", "swapFirsts"]:
                firsts = {"slice" in one for one in re.findall(rf"(?m)^{name}(?:\[T\])?\(.*?\) :=", made)}
                self.assertEqual(firsts, {True, False}, (maker, name))
            place = f"({'|'.join(places)})"
            for shape in [rf"climb\({place}{ENDS}, \d\)", r"climb\(part\d+, \d\)", rf"climb\({place}, \d\)",
                          rf"setAll\({place}{ENDS}, \d\)", rf"turnEnds\({place}{ENDS}\)",
                          rf"addTo\({place}{ENDS}, \1{ENDS}\)", rf"swapFirsts\({place}{ENDS}, \1{ENDS}\)",
                          rf"addTo\({place}{ENDS}, (?!\1){place}{ENDS}\)", rf"addTo\(part\d+, {place}{ENDS}\)"]:
                self.assertTrue(re.search(rf"(?m)^ +{shape}$", made), (maker, shape))

    # Of rows and ships too, where what is overwritten is freed.
    def test_slices_of_rows_and_ships_are_named_and_given(self):
        for maker, places in [(1, ["g", "h"]), (2, ["fleet", r"s\.rows", r"u\.rows"])]:
            made = "".join(made_text(seed) for seed in range(maker, 3000, 3))
            for place in places:
                for shape in [rf"rows\d+ := mut {place}{ENDS}$", rf"rows\d+: slice List\[\S+ = mut {place}{ENDS}$",
                              rf"rows\d+: look List\[\S+ = {place}{ENDS}$", rf"turnEnds\({place}{ENDS}\)",
                              rf"swapFirsts\({place}{ENDS}, {place}{ENDS}\)"]:
                    self.assertTrue(re.search(rf"(?m)^ +{shape}", made), (maker, shape))
            for shape in [r"rows\d+ = \[", r"rows\d+ = more\d+$", r"for \w+ in mut rows\d+ do$", r"turnEnds\(rows\d+\)",
                          r"rows\d+\[\d\]\.?\S*\.append\("]:
                self.assertTrue(re.search(rf"(?m)^ +{shape}", made), (maker, shape))
            picked = {1: r"\w", 2: r"[su]\.rows"}[maker]
            self.assertTrue(re.search(rf"(?m)^ +rows\d+ := if .* then mut {picked}{ENDS} else mut {picked}{ENDS}$",
                                      made), maker)

    # A Part may stop early, and be one of a Part, still writing into the list; a Part written in is copied first.
    def test_a_part_of_a_part_changes_its_list_in_python(self):
        lines = [Line("", text) for text in ["xs = [1, 2, 3, 4, 5]", "part = Part(xs, 1, 4)", "part[-1] = 9",
                                             "print(part, len(part), xs)", "inner = Part(part, 1, 3)", "inner[:] = [7, 8]",
                                             "print(inner, part, xs)", "Part(xs, 0, 3)[:] = Part(xs, 1, 4)", "print(xs)",
                                             "print(Part(xs, 2, 2), sum(Part(part, 1)))"]]
        self.assertEqual(random_programs.python_output(lines),
                         "[2, 3, 9] 3 [1, 2, 3, 9, 5]\n[7, 8] [2, 7, 8] [1, 2, 7, 8, 5]\n[2, 7, 8, 8, 5]\n[] 16\n")

    # Python copies a slice, so one given back is a Part, which writes into its list (random_programs.py).
    def test_a_part_changes_its_list_in_python(self):
        lines = [Line("", text) for text in ["xs = [1, 2, 3, 4]", "part = Part(xs, 2)", "part[0] += 5", "print(part, xs)",
                                             "fill(part, 9)", "print(xs, len(part))", "part[:] = [6, 7]",
                                             "xs[3] = 8", "print(part)", "print(Part(xs, 4))", "Part(xs, 1)[-1] = 0",
                                             "print(xs, part.copy())"]]
        self.assertEqual(random_programs.python_output(lines),
                         "[8, 4] [1, 2, 8, 4]\n[1, 2, 9, 9] 2\n[6, 8]\n[]\n[1, 2, 6, 0] [6, 0]\n")
        with self.assertRaises(random_programs.PythonRefused):
            random_programs.python_output([*lines, Line("", "part[:] = [1]")])

    # What each maker compares, in every way: printed, named, asked by an `if` that goes on or leaves and by a loop, picked
    # by, through an interface, in a chain; beside its own copy, a slice, one written and one a function made.
    def test_lists_are_compared_in_every_way(self):
        compared = [["a"], ["a", "g", r"g\[\d\]"], ["a", r"s\.points", r"s\.rows", "s", r"fleet\[\d\]", "fleet", "p", "k",
                                                   "stacks"]]
        for maker, places in enumerate(compared):
            made = "".join(made_text(seed) for seed in range(maker, 3000 if maker else 1500, 3))
            for place in places:
                for shape in [rf"{place} [!=]= {place}(?![\w.\[])", rf"{place} [!=]= {place}\.copy\(\)", rf"alike\({place}, "]:
                    self.assertTrue(re.search(rf"(?<![\w.]){shape}", made), (maker, shape))
            for shape in [r"print\(.* == .*, .* != .*\)$", r"same\d+ := .* == ", r"if [^()]* == .* then$",
                          r"if .* != .* then\n +return ", r"while .* != .* and k\d+ < 3 do$", r"print\(if .* == .* then ",
                          r"print\(.* == .* == .*\)$", rf"print\(.*{ENDS} == ", r".* == \[\d", r".* == \[\]",
                          r".* == made\w*\("]:
                self.assertTrue(re.search(rf"(?m)^ +{shape}", made), (maker, shape))

    # Two lists made apart are seldom equal, so a comparison always wrong one way could go unseen.
    def test_both_answers_come(self):
        for maker in range(3):
            # In this Python, as 50 of its own would take seconds to start.
            output = io.StringIO()
            with contextlib.redirect_stdout(output):
                for seed in range(maker, 150, 3):
                    made = random_programs.program_text(random_lists.make_program(seed), "python")
                    exec(random_programs.PRELUDE + made, {})
            printed = output.getvalue()
            for answer in ["true", "false"]:
                self.assertGreater(len(re.findall(rf"\b{answer}\b", printed)), 5, (maker, answer))

    # What each maker orders, in every way: by each sign, in a chain, inside a tuple; beside one with every number moved,
    # its own copy, a slice, and another list.
    def test_lists_are_ordered_in_every_way(self):
        ordered = [["a"], ["a", "g", r"g\[\d\]"], ["a", r"s\.points", r"s\.rows", "p", "fleet"]]
        fits = r"(?:fits|rowsFit|pairsFit)\("
        everything = ""
        for maker, places in enumerate(ordered):
            seeds = range(maker, 6000 if maker == 2 else 3000, 3)
            made = "\n".join(line for seed in seeds for line in made_text(seed).splitlines()
                             if re.search(rf"^ .*{fits}", line))
            everything += made + "\n"
            for place in places:
                for shape in [rf"{place} [<>]=? raised\w*\(", rf"{place} [<>]=? (?!raised)"]:
                    self.assertTrue(re.search(rf"\) and {shape}", made), (maker, shape))
            for shape in [*(rf"\) and a {sign} " for sign in ["<", "<=", ">", ">="]), r"\) and a <= a\.copy\(\)",
                          r"\) and raised\(a, .*\) <=? a <=? ", r"\) and raised\(a, .*\) >=? a >=? ",
                          r"\) and a [<>]=? \[\d", r"\) and \(a\.copy\(\), \d\) [<>]",
                          rf"\) and .*{ENDS} [<>]", rf"(?m)^ +print\({fits}",
                          rf"(?m)^ +ordered\d+ := {fits}", rf"(?m)^ +if {fits}.* then$", rf"(?m)^ +while {fits}.* do$",
                          rf"(?m)^ +print\(if {fits}"]:
                self.assertTrue(re.search(shape, made), (maker, shape))
        # Rare, and made by what every maker shares: about 1 in 1,000 programs with ships.
        self.assertGreater(len(re.findall(r"\) and \(a\.copy\(\), \d\) [<>]=? \(\[\d", everything)), 5)

    # An order asked only behind a test that is always false would be tested by nothing.
    def test_orders_are_asked_and_give_both_answers(self):
        def noted(plain, answers):
            def ordered(*asked):
                answers.append(plain(*asked))
                return answers[-1]
            return ordered

        for maker in range(3):
            answers = []
            with contextlib.redirect_stdout(io.StringIO()):
                for seed in range(maker, 300, 3):
                    made = random_programs.program_text(random_lists.make_program(seed), "python")
                    exec(random_programs.PRELUDE + "ordered = noted(ordered, answers)\n" + made,
                         {"noted": noted, "answers": answers})
            for answer in [True, False]:
                self.assertGreater(answers.count(answer), 10, (maker, answer))

    # Python's own `<` goes by the first difference, where Caracal asks every part, every length looked at first.
    def test_orders_ask_every_part_in_python(self):
        lines = [Line("", text) for text in [
            'print(ordered([1, 5], "<", [2, 0]), ordered([1, 5], "<", [2, 6]), ordered([1, 5], "<=", [1, 6]))',
            'print(ordered([1], "<", [2], "<", [3]), ordered([1], "<", [2], "<", [2]), ordered([3], ">", [2], ">=", [2]))',
            'print(ordered(Pair([[1], 5]), "<", Pair([[2], 6])), ordered([[1], [2]], ">", [[0], [2]]))',
            'print(ordered(Part([9, 1, 2], 1), "<", [2, 3]))']]
        self.assertEqual(random_programs.python_output(lines), "false true true\ntrue false true\ntrue false\ntrue\n")
        for asked in ['[9], "<", [1, 2]', '[], "<", []', '[[5], [1, 2]], "<", [[3], [9]]', '[0], "<", [-1], "<", [1, 2]',
                      'Pair([[], 1]), "<", Pair([[], 2])']:
            with self.assertRaisesRegex(random_programs.PythonRefused, "can't be ordered", msg=asked):
                random_programs.python_output([Line("", f"ordered({asked})")])

    # Python alone would ask whether two ships are the same one, and print True.
    def test_ships_and_stacks_compare_by_their_parts_in_python(self):
        lines = [Line("", text) for text in ["print(Ship(1, [2], [[3]]) == Ship(1, [2], [[3]]), Stack([1]) == Stack([1]))",
                                             "print(Ship(1, [2]) == Ship(0, [2]), Ship(1, [2]) == Ship(1, [3]))",
                                             "print(Ship(1, [2], [[3]]) != Ship(1, [2], [[4]]), Stack([1]) != Stack())"]]
        self.assertEqual(random_programs.python_output(lines), "true true\nfalse false\ntrue true\n")

    def test_unnamed_functions_are_lambdas_in_python(self):
        self.assertEqual(random_lists.in_python("visit(a, xs => xs.copy())"), "visit(a, lambda xs: xs.copy())")
        self.assertEqual(random_lists.in_python("often(2, () => made(n))"), "often(2, lambda: made(n))")
        self.assertEqual(random_lists.in_python("feed(2, (xs, m) => keepGrown(xs, m))"),
                         "feed(2, lambda xs, m: keepGrown(xs, m))")

    # A branch leaving the name out would make a program neither language takes.
    def test_every_branch_names_it(self):
        shapes = set()
        for seed in range(100):
            maker = random_lists.ListMaker(seed)
            maker.name_in_branches("a", lambda: maker.put("x := 1"))
            made = texts(maker.lines)
            self.assertEqual(len(re.findall(r"(?:if .* then|else)\n *x := 1\n", made)), made.count("x := 1"))
            self.assertEqual(len(re.findall(r"^ *else$", made, re.MULTILINE)),
                             len(re.findall(r"^ *if ", made, re.MULTILINE)))
            self.assertEqual(made.count("x := 1"), len(re.findall(r"^ *(?:el)?if ", made, re.MULTILINE)) + 1)
            shapes.add(("elif" in made, "    if" in made))
        self.assertEqual(len(shapes), 4)

    def test_python_runs_the_programs(self):
        for seed in range(6):
            self.assertIsInstance(random_programs.python_output(random_lists.make_program(seed)), str)

    # Seed 1612569 emptied `c` with `xs => xs.clear()`, then read `a[0]` of it after `a = b.copy()` (Dec 17 2026).
    def test_no_element_is_read_from_a_list_a_stepper_may_have_emptied(self):
        self.assertIsInstance(random_programs.python_output(random_lists.make_program(1612569)), str)
        lines = random_programs.program_text(random_lists.make_program(1612569), "caracal")
        self.assertNotRegex(lines, r"(?m)^\s*print\((?:\w\.len\(\) \+ )?\w\[0\]")

    def test_a_length_is_asked_as_python_does(self):
        for caracal, python in [("if xs.len() > 0 and ys.len() > n", "if len(xs) > 0 and len(ys) > n"),
                                ("print(u.rows[0].len(), made(n, [1])[1 ..].len())",
                                 "print(len(u.rows[0]), len(made(n, [1])[1 ..]))"),
                                ("[a.copy(), b][1].len() + (if c then a else b).len()",
                                 "len([a.copy(), b][1]) + len((if c then a else b))"),
                                ("f([xs.len(), rows[xs.len() - 1].len()])", "f([len(xs), len(rows[len(xs) - 1])])")]:
            self.assertEqual(random_lists.in_python(caracal), python)

    def test_a_quick_remove_is_a_function_in_python(self):
        for caracal, python in [("row = g.remove(last, keepOrder = false)", "row = quick(g, -1)"),
                                ("print(g[1].remove(0, keepOrder = false), u.points.remove(2, keepOrder = false))",
                                 "print(quick(g[1], 0), quick(u.points, 2))"),
                                ("g.remove(last) + g.remove(1)", "g.pop() + g.pop(1)")]:
            self.assertEqual(random_lists.in_python(caracal), python)

    def test_a_remove_by_condition_is_a_function_in_python(self):
        for caracal, python in [("a.removeWhere(x => x > 2)", "removeWhere(a, lambda x: x > 2)"),
                                ("print(g[1].removeWhere(row => row.len() == 0).len(), g)",
                                 "print(len(removeWhere(g[1], lambda row: len(row) == 0)), g)")]:
            self.assertEqual(random_lists.in_python(caracal), python)

    def test_blocks_are_indented_in_both_languages(self):
        lines = [Line("f(n: i64) :=", "def f(n):", [Line("a := 1", "a = 1")])]
        self.assertEqual(random_programs.program_text(lines, "caracal"), "f(n: i64) :=\n    a := 1\n")
        self.assertEqual(random_programs.program_text(lines, "python"), "def f(n):\n    a = 1\n")


class ComparingTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.runner = random_programs.Runner(write_stand_in(folder.name, STAND_IN), Path(folder.name))

    def test_the_same_output_is_no_failure(self):
        self.assertIsNone(self.runner.failure([line("print(1)")], "p"))

    def test_another_output_is_a_failure(self):
        failure = self.runner.failure([line("print(1)"), line("wrong = 1")], "p")
        self.assertEqual((failure.expected, failure.got), ("1\n", "1\nmore\n"))

    # The line numbers in a message change as lines are cut, so they don't make it another failure.
    def test_a_crash_is_the_same_failure_at_another_line(self):
        long = self.runner.failure([line("crash = 1"), line("print(1)")], "p")
        short = self.runner.failure([line("crash = 1")], "p")
        self.assertIn("exit code 3", long.what)
        self.assertIn("freed twice at line 2", long.got)
        self.assertEqual(long.what, short.what)

    def test_a_crash_and_another_output_are_not_the_same_failure(self):
        crash = self.runner.failure([line("crash = 1")], "p")
        other = self.runner.failure([line("wrong = 1")], "p")
        self.assertNotEqual(crash.what, other.what)

    # Cutting a name's first line adds "isn't defined" below the error looked for, which is no longer the same failure.
    def test_another_error_beside_the_first_is_another_failure(self):
        one = random_programs.what_failed(1, "error: `x1` is built in\n --> p.car:2:9\n")
        self.assertEqual(one, random_programs.what_failed(1, "error: `x2` is built in\n --> p.car:7:9\n"))
        self.assertNotEqual(one, random_programs.what_failed(
            1, "error: `x1` is built in\n --> p.car:2:9\n\nerror: `a` isn't defined\n"))

    # Fewer lists leak as lines are cut.
    def test_a_smaller_leak_is_the_same_failure(self):
        self.assertEqual(
            random_programs.what_failed(102, "caracal: never freed: 3 blocks, 96 bytes in all, each a List[i64]\n"),
            random_programs.what_failed(102, "caracal: never freed: 1 block, 64 bytes, a List[List[i64]]\n"))

    # `i8` is a type's name, fine only as a written type.
    def test_made_names_are_never_built_in(self):
        for seed in range(100):
            for made in random_programs.every_line(random_lists.make_program(seed)):
                self.assertNotRegex(made.caracal.replace(": u8 =", ""), r"\b[iuf](8|16|32)\b")

    def test_a_program_python_refuses_is_the_tools_own_mistake(self):
        with self.assertRaises(random_programs.PythonRefused):
            self.runner.failure([line("print(nothing)")], "p")

    def test_a_failing_program_is_cut_down(self):
        lines = [line("a = 1"), line("if a == 1:", line("b = 2"), line("wrong = 1")), line("print(a)")]
        failure = self.runner.failure(lines, "p")
        self.assertEqual(texts(self.runner.cut_down(lines, failure, "p")), "wrong = 1\n")

    # Without its last line this program prints too much instead of crashing.
    def test_cutting_keeps_to_the_failure_found(self):
        lines = [line("wrong = 1"), line("crash = 1")]
        failure = self.runner.failure(lines, "p")
        self.assertEqual(texts(self.runner.cut_down(lines, failure, "p")), "crash = 1\n")
        lines.reverse()
        self.assertEqual(texts(self.runner.cut_down(lines, failure, "p")), "crash = 1\n")

    def test_a_report_shows_the_program_and_both_outputs(self):
        lines = [line("a = 1"), line("print(5)"), line("wrong = 1")]
        report = self.runner.report(7, lines, self.runner.failure(lines, "p"))
        self.assertIn("--first 7 --count 1", report)
        self.assertIn("wrong = 1", report)
        self.assertNotIn("a = 1", report)
        self.assertIn("more", report)


class CuttingTest(unittest.TestCase):
    def test_what_the_failure_needs_stays(self):
        lines = [line("x"), line("if:", line("y"), line("z", line("w"))), line("v")]
        cut = random_programs.smallest(lines, lambda tried: "w" in texts(tried) and "x" in texts(tried))
        self.assertEqual(texts(cut), "x\nw\n")

    # A while loop without its counter would never end.
    def test_a_kept_line_goes_only_with_its_block(self):
        lines = [line("while:", line("count", kept=True), line("y"))]
        cut = random_programs.smallest(lines, lambda tried: "while" in texts(tried))
        self.assertEqual(texts(cut), "while:\n    count\n")

    def test_cutting_stops_at_its_limit(self):
        tried = []
        lines = [line(str(i)) for i in range(2000)]
        random_programs.smallest(lines, lambda candidate: tried.append(1) or False)
        self.assertEqual(len(tried), random_programs.MOST_CUTS)

    def test_the_lines_given_are_left_as_they_were(self):
        lines = [line("if:", line("x"), line("y"))]
        random_programs.smallest(lines, lambda tried: "x" in texts(tried))
        self.assertEqual(texts(lines), "if:\n    x\n    y\n")


class WhenNeededTest(unittest.TestCase):
    def test_a_change_to_how_memory_is_freed_needs_the_run(self):
        for path in ["src/check/moves.cpp", "src/lower/heap.cpp", "src/program/program.h", "src/runtime/list.cpp",
                     "tools/random_lists.py", "tools/random_programs.py"]:
            self.assertTrue(random_programs.is_needed(["README.md", path]), path)

    def test_other_changes_do_not(self):
        self.assertFalse(random_programs.is_needed(["README.md", "src/driver/run.cpp", "tools/plant.py"]))

    # On main, or when git fails, nothing is certain.
    def test_no_known_change_needs_the_run(self):
        self.assertTrue(random_programs.is_needed([]))

    def test_every_path_named_is_there(self):
        root = Path(__file__).resolve().parent.parent
        for path in random_programs.FREEING_PATHS:
            self.assertTrue((root / path).exists(), path)

    # A new commit tries new programs; the same commit the same ones.
    def test_the_first_seed_comes_from_the_commits(self):
        with tempfile.TemporaryDirectory() as folder:
            def git(*arguments):
                subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t", *arguments], cwd=folder, check=True,
                               capture_output=True, timeout=30)
            git("init", "-q", "-b", "main")
            self.assertEqual(random_programs.first_seed(folder, 100), 0)
            for commits in (1, 2):
                git("commit", "-q", "--allow-empty", "--no-verify", "-m", "one")
                self.assertEqual(random_programs.first_seed(folder, 100), commits * 100)


class RunTest(unittest.TestCase):
    def run_with(self, stand_in, count):
        with tempfile.TemporaryDirectory() as folder:
            printed = io.StringIO()
            with contextlib.redirect_stdout(printed):
                code = random_programs.run_programs(write_stand_in(folder, stand_in), 0, count)
            return code, printed.getvalue()

    # Two lines a program: each failure shown is cut down, and the made ones take hundreds of runs.
    def test_failures_fail_the_run_and_only_the_first_are_shown(self):
        with mock.patch.object(random_lists, "make_program", lambda seed: [line("a = 1"), line(f"print({seed})")]):
            code, printed = self.run_with("import sys; sys.exit('error: no')", 6)
        self.assertEqual(code, 1)
        self.assertIn("6 of 6", printed)
        self.assertEqual(printed.count("--count 1"), random_programs.MOST_SHOWN)
        self.assertLess(printed.index("--first 0 "), printed.index("--first 1 "))

    # Cutting the failures down is a part of its own: the programs' pace says nothing of how long it takes.
    def test_the_window_is_told_each_program_and_each_failure_cut(self):
        with (mock.patch.object(random_lists, "make_program", lambda seed: [line(f"print({seed})")]),
              mock.patch.dict("os.environ", {progress_lines.TOLD_VARIABLE: "1"})):
            _, printed = self.run_with("import sys; sys.exit('error: no')", 2)
        told = [message for message in map(run.message_in, printed.splitlines()) if message]
        cutting = {"total": 2, "step": "cutting the failures down"}
        self.assertEqual(told, [{"done": 1, "total": 2, "note": "1 failed"}, {"done": 2, "total": 2, "note": "2 failed"},
                                *[{"done": done, **cutting} for done in range(3)]])


# An old compiler failed 135 of 1000 programs on things already built (docs/MISTAKES.md).
class BuildFirstTest(unittest.TestCase):
    # The exit code, what was printed, and what was done, in order; `build` is the finished build, None past its time.
    def main_with(self, build, *arguments):
        done = []

        # The build's output isn't kept, so its steps show in the window.
        def run(command, _, keep_output=False):
            self.assertFalse(keep_output)
            done.append(command)
            return build

        def run_programs(caracal, *_):
            done.append(caracal)
            return 0

        printed = io.StringIO()
        with (mock.patch.object(sys, "argv", ["random_programs.py", *arguments]),
              mock.patch.object(random_programs.tests_program, "run", run),
              mock.patch.object(random_programs, "run_programs", run_programs),
              mock.patch.dict("os.environ"), contextlib.redirect_stdout(printed)):
            code = random_programs.main()
        return code, printed.getvalue(), done

    def test_the_compiler_is_built_before_its_programs_run(self):
        for preset in ["debug", "release"]:
            finished = subprocess.CompletedProcess([], 0)
            code, _, done = self.main_with(finished, "--build", preset)
            self.assertEqual(code, 0)
            self.assertEqual(len(done), 2)
            self.assertEqual(Path(done[0][2]), Path.cwd() / "build" / preset)
            self.assertEqual(done[0][-1], "caracal.exe")
            self.assertEqual(Path(done[1][0]), Path.cwd() / "build" / preset / "caracal.exe")

    def test_no_program_runs_after_a_failed_build(self):
        failed = subprocess.CompletedProcess([], 1)
        for build in [failed, None]:
            code, printed, done = self.main_with(build)
            self.assertEqual(code, 1)
            self.assertIn("the build failed", printed)
            self.assertEqual(len(done), 1)


if __name__ == "__main__":
    unittest.main()
