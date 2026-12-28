"""Makes the random programs of tools/random_programs.py: lists, lists of lists, and structs and tuples holding lists,
moved, copied, swapped, changed and left early, each written in Caracal and in Python (docs/architecture/random-programs.md).

A new list feature adds its statements here: a method, and its name in KINDS, twice or more if it should come often.
"""

import contextlib
import random
import re
from dataclasses import dataclass, field

# Blocks inside blocks stop here, so a program ends.
DEEPEST_BLOCK = 5

# A grid or a fleet takes no more past this, so loops over it stay short.
MOST_ROWS = 7


# What ends a block's first line in Caracal; Python writes `:` (docs/design/syntax.md).
HEADER_ENDS = {"if": " then", "elif": " then", "else": "", "for": " do", "while": " do"}


# Where the value ending just before `end` begins: names, dots, and brackets with all they hold.
def value_start(text, end):
    at = end
    while at > 0:
        if text[at - 1] in ")]":
            depth = 0
            while True:
                at -= 1
                depth += (text[at] in ")]") - (text[at] in "([")
                if depth == 0:
                    break
            if at == 0 or not (text[at - 1].isalnum() or text[at - 1] in "_)]"):
                break
        elif text[at - 1].isalnum() or text[at - 1] in "_.":
            at -= 1
        else:
            break
    return at


# `xs.len()` as Python's `len(xs)`.
def python_lengths(caracal):
    while (dot := caracal.find(".len()")) >= 0:
        start = value_start(caracal, dot)
        caracal = f"{caracal[:start]}len({caracal[start:dot]}){caracal[dot + len('.len()'):]}"
    return caracal


# `xs.remove(i, keepOrder = false)` as `quick(xs, i)` (random_programs.py), the position a number or `last`.
def python_quick_removes(caracal):
    while taken := re.search(r"\.remove\((\w+), keepOrder = false\)", caracal):
        start = value_start(caracal, taken.start())
        position = "-1" if taken[1] == "last" else taken[1]
        caracal = f"{caracal[:start]}quick({caracal[start:taken.start()]}, {position}){caracal[taken.end():]}"
    return caracal


# `xs.removeWhere(f)` as `removeWhere(xs, f)` (random_programs.py).
def python_condition_removes(caracal):
    while (dot := caracal.find(".removeWhere(")) >= 0:
        start = value_start(caracal, dot)
        caracal = f"{caracal[:start]}removeWhere({caracal[start:dot]}, {caracal[dot + len('.removeWhere('):]}"
    return caracal


# An expression or a statement in Python: `mut` dropped, an `if` line's `then` a `:`, an unnamed function a lambda, and
# a length `len(xs)`.
def in_python(caracal):
    caracal = python_condition_removes(python_quick_removes(python_lengths(caracal)))
    caracal = caracal.replace(".remove(last)", ".pop()").replace(".remove(", ".pop(")
    caracal = re.sub(r"^(\s*while .*?) do ", r"\1: ", caracal)
    caracal = re.sub(r"^(\s*(?:el)?if .*?) then ", r"\1: ", caracal)
    caracal = re.sub(r"\(((?:\w+, \w+)?)\) => ", r"lambda \1: ", caracal.replace("mut ", "")).replace("lambda :", "lambda:")
    return re.sub(r"(\w+) => ", r"lambda \1: ", caracal)


# One line in both languages, and the block under it. A kept line is cut only with its whole block.
@dataclass
class Line:
    caracal: str
    python: str
    body: list = field(default_factory=list)
    kept: bool = False


# A slice of the list `x` in Caracal, and where it starts and stops in Python, worked out there as `x` may have any length
# from `needed` up.
@dataclass
class Slice:
    caracal: str
    x: str
    start: str
    stop: str
    needed: int

    # The same numbers, but a list of its own unless written into.
    @property
    def python(self):
        return f"{self.x}[{self.start}:{self.stop}]"

    # The list's own elements, for a name or a function (random_programs.py).
    @property
    def live(self):
        return f"Part({self.x}, {self.start}, {self.stop})"


# Something written in Caracal, or in both languages already, in both.
def in_both(written):
    return written if isinstance(written, tuple) else (written, in_python(written))


class Maker:
    KINDS = []

    def __init__(self, seed):
        self.random = random.Random(seed)
        self.lines = []
        self.depth = 0
        self.loops = 0
        self.names = 0
        self.made = set()

    # What Python writes differently is given; :=, mut and unnamed functions are handled here.
    def put(self, caracal, python=None, kept=False):
        if python is None:
            python = in_python(caracal.replace(":=", "="))
        line = Line(caracal, python, kept=kept)
        self.lines.append(line)
        return line

    # A name for a list that lies elsewhere, its type written or not (docs/design/plain-names.md); `slice` where it is
    # one, or keeps its size.
    def name_live(self, name, place, word=""):
        given = f": {word}List[i64] =" if self.chance(0.5) else " :="
        self.put(f"{name}{given} mut {place}", in_python(f"{name} = mut {place}"))

    # A name that only looks, its type written, `look` before it, or not.
    def name_look(self, name, place, kind="List[i64]"):
        given = f": look {kind} =" if self.chance(0.5) else " :="
        self.put(f"{name}{given} {place}", in_python(f"{name} = {place}"))

    # The lines put inside the `with` go in the new line's block.
    @contextlib.contextmanager
    def block(self, caracal, python=None):
        word = caracal.split(" ", 1)[0]
        if word in HEADER_ENDS:
            python = (in_python(caracal) if python is None else python) + ":"
            caracal += HEADER_ENDS[word]
        outer, self.lines = self.lines, self.put(caracal, python).body
        self.depth += 1
        yield
        self.depth -= 1
        self.lines = outer

    # A first line as the body works it out, or saying `-> look` or `-> mut`, which hold every input they allow: both are
    # made, so the rules of each are tried (returned-lists.md, given-back-to-change.md).
    def first_line(self, worked, written):
        return (written if self.chance(0.5) else worked) + " :="

    # Functions that only look at a list, one left out a default, one handing its rows on.
    def put_looking_functions(self):
        with self.block("total(xs: List[i64], more: i64 = 1) -> i64 :=", "def total(xs, more=1):"):
            self.put("added := more")
            with self.block("for x in xs"):
                self.put("added += x")
            self.put("return added")
        with self.block("totals(rows) -> i64 :=", "def totals(rows):"):
            self.put("added := 0")
            with self.block("for row in rows"):
                self.put("added += total(row) + total(row, rows.len())")
            self.put("return added")

    # Functions that change the caller's list, in size too, give it a new one, trade it
    # or move it out, one handing a row on.
    def put_changing_functions(self):
        with self.block("grow(mut xs: List[i64], n: i64) -> i64 :=", "def grow(xs, n):"):
            with self.block("if n == 5"):
                self.put("xs.clear()")
            self.put("xs.append(n)")
            with self.block("if xs.len() > 1"):
                self.put("xs[0] += xs[1]")
            with self.block("if n == 3"):
                self.put("xs = [n, xs[0]]", "xs[:] = [n, xs[0]]")
            with self.block("if n % 4 == 2"):
                self.put("own := [n]")
                self.put("own, xs = xs, own", "own[:], xs[:] = xs[:], own[:]")
                self.put("xs.append(own.len())")
            with self.block("if n == 7"):
                self.put("own := xs", "own = xs[:]")
                self.put("xs = [own.len()]", "xs[:] = [len(own)]")
                self.put("xs.append(own[0])")
            with self.block("if n == 4"):
                self.put("return grow(xs, n + 2)")
            self.put("return xs.len()")
        with self.block("addAll[T](mut xs: List[T], ys: List[T]) :=", "def addAll(xs, ys):"):
            with self.block("for y in ys"):
                self.put("xs.append(y)")
        # Python can't change a caller's number, so what this one does is written out at its calls.
        with self.block("take(mut xs: List[i64], mut n: i64) :=", "def take(xs, n):"):
            self.put("xs.append(n)", "pass")
            self.put("n = 0")
        with self.block("widen(mut rows: List[List[i64]], n: i64) :=", "def widen(rows, n):"):
            with self.block("if n == 5"):
                self.put("rows.clear()")
            with self.block(f"if rows.len() < {MOST_ROWS}"):
                self.put("rows.append([n, 1])")
            self.put("grow(rows[last], n)", "grow(rows[-1], n)")
            with self.block("if n % 3 == 1"):
                self.put("kept: List[List[i64]] = []", "kept = []")
                with self.block("for row in rows"):
                    self.put("kept.append([row.len(), n])")
                self.put("rows = kept", "rows[:] = kept")
            with self.block("if n % 4 == 3"):
                self.put("whole := rows", "whole = rows[:]")
                self.put("rows = [[whole.len()]]", "rows[:] = [[len(whole)]]")
                self.put("rows.append(whole[0].copy())", "rows.append(whole[0][:])")
            with self.block("if n % 2 == 0"):
                self.put("rows[0] = [n]")
            self.put("rows[0], rows[last] = rows[last], rows[0]", "rows[0], rows[-1] = rows[-1], rows[0]")
            with self.block("for row in mut rows"):
                self.put("row.append(rows.len())")
        self.put_slice_functions()

    # Functions changing a slice they are given, saying `slice` or worked out: one calling itself with the rest of it, one
    # reading another, one overwriting it, and two for a slice of anything, whose elements trade places.
    def put_slice_functions(self):
        with self.block(self.first_line("climb(mut xs, n: i64)", "climb(mut xs: slice List[i64], n: i64)"),
                        "def climb(xs, n):"):
            with self.block("if xs.len() > 0"):
                self.put("xs[0] += n")
                self.put("climb(xs[1 ..], n + 1)", "climb(Part(xs, 1), n + 1)")
        with self.block(self.first_line("addTo(mut xs, ys)", "addTo(mut xs: slice List[i64], ys: List[i64])"),
                        "def addTo(xs, ys):"):
            with self.block("for y in ys"):
                self.put("if xs.len() > 0 then xs[last] += y", "if len(xs) > 0: xs[-1] += y")
        self.put("setAll(mut xs: slice List[i64], n: i64) := xs = n", "def setAll(xs, n): fill(xs, n)")
        with self.block(self.first_line("turnEnds(mut xs)", "turnEnds[T](mut xs: slice List[T])"), "def turnEnds(xs):"):
            with self.block("if xs.len() > 0"):
                self.put("xs[0], xs[last] = xs[last], xs[0]", "xs[0], xs[-1] = xs[-1], xs[0]")
        with self.block(self.first_line("swapFirsts(mut xs, mut ys)",
                                        "swapFirsts[T](mut xs: slice List[T], mut ys: slice List[T])"),
                        "def swapFirsts(xs, ys):"):
            with self.block("if xs.len() > 0 and ys.len() > 0"):
                self.put("xs[0], ys[0] = ys[0], xs[0]")

    # Functions that give back a new list, left early from a loop over it, calling itself, and a list of such.
    def put_giving_functions(self):
        with self.block("made(n: i64) :=", "def made(n):"):
            with self.block("if n <= 0"):
                self.put("return []")
            self.put("xs := [n, n + 1]")
            with self.block("for x in xs"):
                with self.block("if x == 4"):
                    self.put("return xs")
                with self.block("if x == 6"):
                    self.put("return [x]")
            self.put("rest := made(n - 2)")
            self.put("rest.append(n)")
            self.put("return rest", kept=True)
        with self.block("madeRows(n: i64) -> List[List[i64]] :=", "def madeRows(n):"):
            self.put("rows := [made(n)]")
            self.put("rows.append(made(n + 1))")
            self.put("return rows", kept=True)

    # Functions that give back a list they were given, or maybe a new one: picked, by a call of itself or another,
    # its own handed over, changed first, and a row found by a loop. Those taking any type stay worked out, as does one
    # giving back what it gives for a list of its own: said `look`, that may be the list, which ends there.
    def put_returning_functions(self):
        self.put("longer(xs, ys) := if xs.len() > ys.len() then xs else ys",
                 "def longer(xs, ys): return xs if len(xs) > len(ys) else ys")
        with self.block("turned(xs, ys, n: i64) :=", "def turned(xs, ys, n):"):
            with self.block("if n <= 0"):
                self.put("return xs", kept=True)
            self.put("return turned(ys, xs, n - 1)", kept=True)
        with self.block(self.first_line("orMade(xs: List[i64], n: i64)", "orMade(xs: List[i64], n: i64) -> look List[i64]"),
                        "def orMade(xs, n):"):
            with self.block("if xs.len() > n"):
                self.put("return xs", kept=True)
            self.put("own := made(n)")
            with self.block("for x in own"):
                with self.block("if x == 4"):
                    self.put("return own")
                with self.block("if x == 6"):
                    self.put("return [x, n]")
            with self.block("if n % 3 == 1"):
                self.put("return orMade(xs, n - 1)")
            self.put("best := longer(own, xs)")
            self.put("return best", kept=True)
        # Calls itself before any `return` says an input comes back, with a list of its own.
        with self.block("early(xs: List[i64], n: i64) :=", "def early(xs, n):"):
            with self.block("if n <= 0"):
                self.put("return [n]")
            with self.block("if n > 1"):
                self.put("mine := [n, n]")
                self.put("return early(mine, n - 2)")
            self.put("return xs", kept=True)
        with self.block(self.first_line("grown(mut xs: List[i64], n: i64)",
                                        "grown(mut xs: List[i64], n: i64) -> look List[i64]"), "def grown(xs, n):"):
            self.put("grow(xs, n)")
            self.put("return xs", kept=True)
        self.put("rowAt(rows, i) := rows[i]", "def rowAt(rows, i): return rows[i]")
        with self.block(self.first_line("firstLong(rows: List[List[i64]], n: i64)",
                                        "firstLong(rows: List[List[i64]], n: i64) -> look List[i64]"),
                        "def firstLong(rows, n):"):
            with self.block("for row in rows"):
                with self.block("if row.len() >= n"):
                    self.put("return row")
            self.put("return [n]", kept=True)
        self.put_giving_to_change_functions()

    # Functions giving back what their `mut` input holds, to change where it lies: a row, a slice, a slice or the whole
    # list, a number, and anything; and one changing what a call of itself gives, so it is always written.
    def put_giving_to_change_functions(self):
        with self.block(self.first_line("rowIn(mut rows: List[List[i64]], i: i64, n: i64)",
                                        "rowIn(mut rows: List[List[i64]], i: i64, n: i64) -> mut List[i64]"),
                        "def rowIn(rows, i, n):"):
            with self.block("if n <= 6"):
                self.put("return rows[i]", kept=True)
            self.put("return rowIn(rows, i, n - 4)", kept=True)
        with self.block("deepRow(mut rows: List[List[i64]], i: i64, n: i64) -> mut List[i64] :=",
                        "def deepRow(rows, i, n):"):
            with self.block("if n <= 2"):
                self.put("return rows[i]", kept=True)
            self.put("deepRow(rows, i, n - 3).append(n)")
            self.put("return deepRow(rows, i, n - 3)", kept=True)
        self.put(self.first_line("partIn(mut xs: List[i64], n: i64)",
                                 "partIn(mut xs: List[i64], n: i64) -> mut slice List[i64]")
                 + " xs[n % (xs.len() + 1) ..]", "def partIn(xs, n): return Part(xs, n % (len(xs) + 1))")
        with self.block(self.first_line("partOrAll(mut xs: List[i64], n: i64)",
                                        "partOrAll(mut xs: List[i64], n: i64) -> mut slice List[i64]"),
                        "def partOrAll(xs, n):"):
            with self.block("if n % 3 == 0"):
                self.put("return xs", kept=True)
            self.put("return partIn(xs, n)", kept=True)
        self.put(self.first_line("cellIn(mut xs: List[i64], i: i64)", "cellIn(mut xs: List[i64], i: i64) -> mut i64")
                 + " xs[i]", "def cellIn(xs, i): return xs[i]")
        self.put(self.first_line("itemIn[T](mut xs: List[T], i: i64)", "itemIn[T](mut xs: List[T], i: i64) -> mut T")
                 + " xs[i]", "def itemIn(xs, i): return xs[i]")
        self.put_asking_to_change_functions()

    # Functions asked for one that gives back what it is given, to change: a row, a slice, a number.
    def put_asking_to_change_functions(self):
        with self.block(self.may_say_nothing("growBy(mut rows: List[List[i64]], i: i64, "
                                             "pick: (mut List[List[i64]], i64) -> mut List[i64])"),
                        "def growBy(rows, i, pick):"):
            self.put("pick(rows, i).append(i)")
            self.put("pick(rows, i)[0] += 1")
            with self.block("if rows.len() % 2 == 0"):
                self.put("kept := mut pick(rows, i)")
                self.put("kept = [kept.len(), i]", "kept[:] = [len(kept), i]")
        with self.block(self.may_say_nothing("fillBy(mut xs: List[i64], n: i64, "
                                             "pick: (mut List[i64], i64) -> mut slice List[i64])"),
                        "def fillBy(xs, n, pick):"):
            with self.block("for x in mut pick(xs, n)", "for i in range(len(pick(xs, n)))"):
                self.put("x += n", "pick(xs, n)[i] += n")
            self.put("part := mut pick(xs, n)")
            with self.block("if part.len() > 0"):
                self.put("part[0] = n")
        # Python can't change a number where it lies, so there `pick` gives its position.
        with self.block(self.may_say_nothing("setBy(mut xs: List[i64], i: i64, "
                                             "pick: (mut List[i64], i64) -> mut i64)"), "def setBy(xs, i, pick):"):
            self.put("pick(xs, i) = i", "xs[pick(xs, i)] = i")
            self.put("pick(xs, i) += xs.len()", "xs[pick(xs, i)] += len(xs)")

    # What may be given where a function's type says `-> mut`, in both languages.
    def row_picker(self):
        return self.random.choice(["itemIn", "(rows, j) => rows[j]", "(rows, j) => rowIn(rows, j, 9)",
                                   "(rows, j) => deepRow(rows, j, 4)", "(rows, j) => itemIn(rows, j)"])

    def part_picker(self):
        return self.random.choice([
            ("partIn", "partIn"), ("partOrAll", "partOrAll"), ("(xs, m) => xs", "lambda xs, m: xs"),
            ("(xs, m) => partIn(xs, m + 1)", "lambda xs, m: partIn(xs, m + 1)"),
            ("(xs, m) => xs[m % (xs.len() + 1) ..]", "lambda xs, m: Part(xs, m % (len(xs) + 1))")])

    def cell_picker(self):
        return self.random.choice([
            ("cellIn", "lambda xs, i: i"), ("itemIn", "lambda xs, i: i"), ("(xs, i) => xs[i]", "lambda xs, i: i"),
            ("(xs, i) => cellIn(xs, 0)", "lambda xs, i: 0"), ("(xs, i) => xs[last]", "lambda xs, i: -1")])

    # A list changed through a slice or a number a function gave back of it; `x` and `y` are lists.
    def change_part_given(self, x, y):
        n, m, i = self.digit(), self.digit(), self.digit() % 3
        kind = self.random.randrange(8)
        if kind == 0:
            self.put(f"partIn({x}, {n}) = {m}", f"fill(partIn({x}, {n}), {m})")
        elif kind == 1:
            # From 0, as 3 goes evenly into len + 1.
            with self.block(f"if {x}.len() == 2"):
                self.put(f"partIn({x}, 3) = [{n}, {m}]", f"partIn({x}, 3)[:] = [{n}, {m}]")
        elif kind == 2:
            part = self.new_name("part")
            self.name_live(part, f"{self.random.choice(['partOrAll', 'partIn'])}({x}, {n})", "slice ")
            self.put(f"if {x}.len() > 0 then {x}[0] = {m}")
            self.put(f"if {part}.len() > 0 then {part}[0] += {n}")
            self.put(f"{y}.append({part}.len())")
            self.put(f"print({part})")
        elif kind == 3:
            each, at = self.new_name("each"), self.new_name("at")
            call = f"{self.random.choice(['partIn', 'partIn', 'partOrAll'])}({x}, {n})"
            with self.block(f"for {each} in mut {call}", f"for {at} in range(len({call}))"):
                self.put(f"{each} += {m}", f"{call}[{at}] += {m}")
        elif kind == 4:
            part = self.new_name("part")
            self.name_look(part, f"{self.random.choice(['partOrAll', 'partIn'])}({x}, {n})")
            self.put(f"{y}.append({m})")
            self.put(f"print({part}, {part}.len())")
        elif kind == 5:
            caracal, python = self.part_picker()
            self.put(f"fillBy({x}, {n}, {caracal})", f"fillBy({x}, {n}, {python})")
        elif kind == 6:
            caracal, python = self.cell_picker()
            with self.block(f"if {x}.len() > {i}"):
                self.put(f"setBy({x}, {i}, {caracal})", f"setBy({x}, {i}, {python})")
        else:
            self.change_cell_given(x, i)
        self.put(f"print({x})")

    # A number of `x`: set, changed, named to change, or a copy that lets the list grow.
    def change_cell_given(self, x, i):
        n, cell, kind = self.digit(), self.new_name("cell"), self.random.randrange(3)
        with self.block(f"if {x}.len() > {i}"):
            if kind == 0:
                sign = self.random.choice(["=", "+="])
                self.put(f"{self.random.choice(['cellIn', 'itemIn'])}({x}, {i}) {sign} {n}", f"{x}[{i}] {sign} {n}")
            elif kind == 1:
                self.put(f"{cell} := mut cellIn({x}, {i})", "pass")
                self.put(f"{cell} += {n}", f"{x}[{i}] += {n}")
                self.put(f"print({cell})", f"print({x}[{i}])")
            else:
                self.put(f"{cell} := cellIn({x}, {i})")
                self.put(f"{x}.append({n})")
                self.put(f"cellIn({x}, {i}) = {n}", f"{x}[{i}] = {n}")
                self.put(f"print({cell})")

    # Row i of `rows`, there already, changed where a function gave it back.
    def change_row_given(self, rows, i):
        n, m = self.digit(), self.digit()
        kind = self.random.randrange(5)
        if kind == 0:
            self.put(f"deepRow({rows}, {i}, {n}).append({m})")
        elif kind == 1:
            self.put(f"itemIn({rows}, {i}).append({n})")
        elif kind == 2:
            self.put(f"itemIn({rows}, {i}) = [{n}, {m}]", f"itemIn({rows}, {i})[:] = [{n}, {m}]")
        elif kind == 3:
            self.put(f"partIn(itemIn({rows}, {i}), {n}) = {m}", f"fill(partIn(itemIn({rows}, {i}), {n}), {m})")
        else:
            self.put(f"growBy({rows}, {i}, {self.row_picker()})")
        self.put(f"print({rows})")

    # A list's own numbers, or a row in a list of lists made of two.
    def change_given_lists(self, x, y):
        if self.chance(0.6):
            self.change_part_given(x, y)
            return
        rows = self.new_name("rows")
        self.put(f"{rows} := [{x}.copy(), [{self.digit()}]]")
        self.change_row_given(rows, self.digit() % 2)

    # `count` elements of `x` from `first` on, which are there: its slice in Caracal, its ends written in several ways, and
    # in Python, where it holds the same rows or ships but is a list of its own.
    def slice_of(self, x, first, count):
        return f"{x}[{self.front_ends(first, count)}]", f"{x}[{first}:{first + count}]"

    # The ends of `count` elements from `first` on, each a number or worked out from `n`, which is 1. An empty slice's are
    # all from `n`, as written numbers would warn.
    def front_ends(self, first, count):
        def at(position):
            if count > 0 and self.chance(0.7):
                return f"{position}"
            return "n" if position == 1 else f"n + {position - 1}" if position > 1 else f"n - {1 - position}"

        end = first + count - 1
        ends = [f"{at(first)} .. {at(end)}", f"{at(first)} ..< {at(end + 1)}"]
        if first == 0:
            ends += [f".. {at(end)}", f"..< {at(end + 1)}"]
        else:
            ends += [f"{at(first - 1)} <.. {at(end)}", f"{at(first - 1)} <..< {at(end + 1)}"]
        return self.random.choice(ends)

    # The position `back` before the last of `x`.
    def from_last(self, x, back):
        if self.chance(0.3):
            return f"{x}.len() - {back + 1}"
        return f"last - {back}" if back else "last"

    # `count` numbers of `x`, counted from its front, in a slice of a slice too, or from its back.
    def counted_slice(self, x, count):
        if count > 0 and self.chance(0.3):
            return self.slice_from_last(x, count)
        first = self.digit() % 3
        return self.slice_from(x, first, count)

    def slice_from(self, x, first, count):
        outer = self.random.randrange(first + 1) if self.chance(0.2) else None
        inside = f"[{self.front_ends(first - (outer or 0), count)}]"
        written = x + inside if outer is None else f"{x}[{outer} ..]{inside}"
        return Slice(written, x, f"{first}", f"{first + count}", first + count)

    def slice_from_last(self, x, count):
        after = self.digit() % 2
        first = after + count - 1
        ends = [f"{self.from_last(x, first)} .. {self.from_last(x, after)}",
                f"{self.from_last(x, first + 1)} <.. {self.from_last(x, after)}"]
        if after == 0:
            ends.append(f"{self.from_last(x, first)} ..")
        else:
            ends += [f"{self.from_last(x, first)} ..< {self.from_last(x, after - 1)}",
                     f"{self.from_last(x, first + 1)} <..< {self.from_last(x, after - 1)}"]
        return Slice(f"{x}[{self.random.choice(ends)}]", x, f"len({x}) - {first + 1}", f"len({x}) - {after}", first + 2)

    # As many numbers as `x` holds from `first` on, but for up to two at its end.
    def open_slice(self, x):
        first, after = self.digit() % 3, self.random.choice([0, 0, 1, 2])
        starts = [f"{first} .."] + ([f"{first - 1} <.."] if first else [".."])
        end = f" {self.from_last(x, after)}" if after or self.chance(0.4) else ""
        return Slice(f"{x}[{self.random.choice(starts)}{end}]", x, f"{first}", f"len({x}) - {after}", first + after)

    def any_slice(self, x):
        return self.open_slice(x) if self.chance(0.4) else self.counted_slice(x, self.random.choice([0, 1, 2, 3]))

    # Numbers of `x` used through slices of it, three in a row so that each way comes often; `y` is another list.
    def use_numbers_slice(self, x, y):
        ways = [self.slice_read, self.slice_looped, self.slice_filled, self.slice_written, self.slice_written,
                self.slice_from_other, self.slice_shifted, self.slice_element, self.slice_traded,
                self.slice_traded_within, self.slice_grown]
        for way in self.random.sample(ways, 3):
            way(x, y)
            self.put(f"print({x}, {y})")

    # The slices' lists filled up first, so each slice is there.
    def have(self, *slices):
        for one in slices:
            self.fill_up(one.x, one.needed, self.new_number)

    def new_number(self):
        return f"{self.digit()}"

    def slice_read(self, x, y):
        part = self.any_slice(x)
        self.have(part)
        self.put(f"print({part.caracal}, {part.caracal}.len(), total({part.caracal}))",
                 f"print({part.python}, len({part.python}), total({part.python}))")

    def slice_looped(self, x, y):
        part, each, n = self.any_slice(x), self.new_name("each"), self.digit()
        self.have(part)
        if self.chance(0.5):
            with self.block(f"for {each} in {part.caracal}", f"for {each} in {part.python}"):
                self.put(f"print({each} + {n})")
            return
        with self.block(f"for {each} in mut {part.caracal}", f"for {each} in range({part.start}, {part.stop})"):
            self.put(f"{each} += {n}", f"{x}[{each}] += {n}")

    def slice_filled(self, x, y):
        part, n = self.any_slice(x), self.digit()
        self.have(part)
        self.put(f"{part.caracal} = {n}", f"{part.python} = [{n}] * len({part.python})")

    # New numbers, or a whole list moved in, one made for it or the other one, which then starts anew.
    def slice_written(self, x, y):
        if self.chance(0.4):
            self.move_other_into_slice(x, self.digit() % 3, self.new_number, y)
            return
        count = self.random.choice([0, 1, 2, 3])
        part, values = self.counted_slice(x, count), f"[{', '.join(self.new_number() for _ in range(count))}]"
        self.have(part)
        if self.chance(0.5):
            more = self.new_name("more")
            self.put(f"{more} := {values if count else f'made({count})'}")
            values = more
        self.put(f"{part.caracal} = {values}", f"{part.python} = {values}")

    # The other list's numbers copied over, with `.copy()` or without.
    def slice_from_other(self, x, y):
        count, copy = self.random.choice([0, 1, 2, 3]), self.random.choice(["", ".copy()"])
        part, source = self.counted_slice(x, count), self.counted_slice(y, count)
        self.have(part, source)
        self.put(f"{part.caracal} = {source.caracal}{copy}", f"{part.python} = {source.python}")

    # Numbers of the same list, the two slices mostly overlapping: a few, or all of them moved along, either way.
    def slice_shifted(self, x, y):
        if self.chance(0.6):
            count = self.random.choice([1, 2, 3])
            part, source = self.counted_slice(x, count), self.counted_slice(x, count)
        else:
            by = 1 + self.digit() % 2
            part = Slice(f"{x}[{by} ..]", x, f"{by}", f"len({x})", by)
            source = Slice(f"{x}[.. last - {by}]", x, "0", f"len({x}) - {by}", by)
            if self.chance(0.5):
                part, source = source, part
        self.have(part, source)
        self.put(f"{part.caracal} = {source.caracal}", f"{part.python} = {source.python}")

    def slice_element(self, x, y):
        count, sign, n = self.random.choice([1, 2, 3]), self.random.choice(["=", "+="]), self.digit()
        part, at = self.counted_slice(x, count), self.random.randrange(count)
        self.have(part)
        if self.chance(0.4):
            self.put(f"{part.caracal}[last] {sign} {n}", f"{x}[{part.stop} - 1] {sign} {n}")
        else:
            self.put(f"{part.caracal}[{at}] {sign} {n}", f"{x}[{part.start} + {at}] {sign} {n}")

    def slice_traded(self, x, y):
        count = self.random.choice([0, 1, 2, 3])
        self.trade_numbers(self.counted_slice(x, count), self.counted_slice(y, count))

    def slice_traded_within(self, x, y):
        self.trade_numbers(*self.two_apart(x))

    # Two slices of one list sharing nothing, in any order.
    def two_apart(self, x):
        first, count, between = self.digit() % 2, self.random.choice([1, 2, 3]), self.digit() % 2
        slices = [self.slice_from(x, first, count), self.slice_from(x, first + count + between, count)]
        return self.random.sample(slices, 2)

    def trade_numbers(self, one, two):
        self.have(one, two)
        self.put(f"{one.caracal}, {two.caracal} = {two.caracal}, {one.caracal}",
                 f"{one.python}, {two.python} = {two.python}, {one.python}")

    # A copy, a list of its own.
    def slice_grown(self, x, y):
        part, own = self.any_slice(x), self.new_name("own")
        self.have(part)
        self.put(f"{own} := {part.caracal}.copy()", f"{own} = {part.python}")
        self.put(f"{own}.append({self.digit()})")
        self.put(f"{own}[0] += {self.digit()}")
        self.put(f"print({own})")

    # Slices of `x` named, picked by an `if` and given to functions, three in a row; `y` is another list. Both are filled
    # up first, to more than any slice needs, as a list can't grow while a slice of it is named.
    def use_named_slice(self, x, y):
        ways = [self.name_to_change, self.name_to_change, self.name_to_look, self.pick_to_change, self.pick_to_change,
                self.pick_to_look, self.give_slice, self.give_slice, self.give_two_slices, self.give_two_slices]
        for way in self.random.sample(ways, 3):
            for one in (x, y):
                self.fill_up(one, 5, self.new_number)
            way(x, y)
            self.put(f"print({x}, {y})")

    # What stands after a name for a slice: its type or none, `word` being `slice` or `look`.
    def slice_type(self, word, kind="List[i64]"):
        return self.random.choice([" :=", f": {word} {kind} ="])

    def name_to_change(self, x, y):
        count, name = self.random.choice([1, 2, 3, None]), self.new_name("part")
        part = self.open_slice(x) if count is None else self.counted_slice(x, count)
        self.put(f"{name}{self.slice_type('slice')} mut {part.caracal}", f"{name} = {part.live}")
        for _ in range(2):
            self.change_named(name, count, x, y)
        if count and self.chance(0.5):
            inner, first = self.new_name("inner"), self.random.randrange(count)
            self.put(f"{inner} := mut {name}[{self.front_ends(first, count - first)}]",
                     f"{inner} = Part({name}, {first}, {count})")
            self.change_named(inner, count - first, x, y)
            self.put(f"print({inner})")
        self.put(f"{y}.append({name}.len())")
        self.put(f"print({name}, {x})")

    # `count` numbers of a list with a name, changed through it; None where only the run tells how many. `copy` is
    # `.copy()` where the name may be a part of `y`, which one call can't be given beside it.
    def change_named(self, name, count, x, y, copy=""):
        n, each = self.digit(), self.new_name("each")
        ways = ["filled", "each", "given", "given"] + ["list", "list", "moved", "slice", "last"] * (count is not None)
        way = self.random.choice(ways)
        if way == "filled":
            self.put(f"{name} = {n}", f"fill({name}, {n})")
        elif way == "each":
            with self.block(f"for {each} in mut {name}", f"for {each} in range(len({name}))"):
                self.put(f"{each} += {n}", f"{name}[{each}] += {n}")
        elif way == "given":
            source = self.any_slice(y)
            self.put(*self.random.choice([(f"climb({name}, {n})",), (f"turnEnds({name})",),
                                          (f"addTo({name}, {source.caracal}{copy})", f"addTo({name}, {source.python})")]))
        elif way == "last":
            self.put(f"{name}[last] += {n}", f"{name}[-1] += {n}")
        elif way == "slice":
            source = self.counted_slice(self.random.choice([x, y]), count)
            self.put(f"{name} = {source.caracal}", f"{name}[:] = {source.python}")
        else:
            self.write_named(name, count, self.new_number, way == "moved")

    # New elements written into a named slice, or a list of them moved in.
    def write_named(self, name, count, new, moved):
        values = f"[{', '.join(new() for _ in range(count))}]"
        if moved:
            more = self.new_name("more")
            self.put(f"{more} := {values}")
            values = more
        self.put(f"{name} = {values}", f"{name}[:] = {values}")

    # What is beside the slice, or another list, may change while the name is used; the slice itself after that.
    def name_to_look(self, x, y):
        part, name, n = self.any_slice(x), self.new_name("part"), self.digit()
        self.put(f"{name}{self.slice_type('look')} {part.caracal}", f"{name} = {part.live}")
        self.put(f"{y}.append({n})" if part.start == "0" or not part.start.isdigit() else f"{x}[0] = {n}")
        self.put(f"print({name}, {name}.len(), total({name}))")
        self.put(f"{x}.append({n})")

    # Slices of either list, all as long, or whole lists too, which only a name saying `slice` may overwrite. A whole
    # variable can't be named, only an element or a field.
    def pick_to_change(self, x, y):
        count, name, n = self.random.choice([1, 2, 3]), self.new_name("pick"), self.digit()
        given = self.slice_type("slice")
        wholes = [one for one in (x, y) if not one.isalpha()] if given != " :=" and self.chance(0.5) else []

        def side():
            if wholes and self.chance(0.5):
                return f"mut {self.random.choice(wholes)}"
            part = self.counted_slice(self.random.choice([x, y]), count)
            return f"mut {part.caracal}", part.live

        self.name_picked(x, name, side, given)
        self.put(f"{name}[0] += {n}")
        self.change_named(name, None if wholes else count, x, y, ".copy()")
        self.put(f"print({name}, {x}, {y})")

    # A new list among them has no type to say, as it is no look.
    def pick_to_look(self, x, y):
        name, n, given = self.new_name("pick"), self.digit(), self.slice_type("look")

        def side():
            if given == " :=" and self.chance(0.2):
                return f"[{n}, 1]"
            part = self.any_slice(self.random.choice([x, y]))
            return part.caracal, part.live

        self.name_picked(y, name, side, given)
        self.put(f"print({name}, {name}.len(), total({name}))")
        self.put(f"{x}.append({n})")

    def give_slice(self, x, y):
        part, source, n = self.any_slice(x), self.any_slice(y), self.digit()
        self.put(*self.random.choice([
            (f"climb({part.caracal}, {n})", f"climb({part.live}, {n})"), (f"climb({x}, {n})",),
            (f"setAll({part.caracal}, {n})", f"setAll({part.live}, {n})"),
            (f"turnEnds({part.caracal})", f"turnEnds({part.live})"),
            (f"addTo({part.caracal}, {source.caracal})", f"addTo({part.live}, {source.live})"),
            (f"swapFirsts({part.caracal}, {source.caracal})", f"swapFirsts({part.live}, {source.live})")]))

    # Of one list, sharing no position; the first may have a name.
    def give_two_slices(self, x, y):
        one, two = self.two_apart(x)
        self.have(one, two)
        first, live = one.caracal, one.live
        if self.chance(0.3):
            first = live = self.new_name("part")
            self.put(f"{first} := mut {one.caracal}", f"{first} = {one.live}")
        function = self.random.choice(["addTo", "swapFirsts"])
        self.put(f"{function}({first}, {two.caracal})", f"{function}({live}, {two.live})")

    # A slice of `x`, a list of rows or of ships, named, picked by an `if` or given to a function: what is overwritten is
    # freed, and what is traded isn't. `kind` is the list's type, the rest as for change_slice.
    def name_elements(self, x, kind, new, grow, other=None):
        for one in filter(None, (x, other)):
            self.fill_up(one, 4, new)
        first, count = self.digit() % 2, self.random.choice([1, 2])
        part, name = self.elements(x, first, count), self.new_name("rows")
        way = self.random.choice(["named", "named", "look", "turned", "swapped"] + ["picked"] * (other is not None))
        if way == "turned":
            self.put(f"turnEnds({part.caracal})", f"turnEnds({part.live})")
        elif way == "swapped":
            two = self.elements(other, first, count) if other and self.chance(0.5) else self.elements(x, first + count, 1)
            self.put(f"swapFirsts({part.caracal}, {two.caracal})", f"swapFirsts({part.live}, {two.live})")
        elif way == "look":
            self.put(f"{name}{self.slice_type('look', kind)} {part.caracal}", f"{name} = {part.live}")
            self.put(grow(f"{x}[{0 if first else count}]"))
            self.put(f"print({name}, {name}.len())")
        else:
            given = self.slice_type("slice", kind)
            if way == "picked":
                def side():
                    one = self.elements(self.random.choice([x, other]), self.digit() % 3, count)
                    return f"mut {one.caracal}", one.live

                self.name_picked(x, name, side, given)
            else:
                self.put(f"{name}{given} mut {part.caracal}", f"{name} = {part.live}")
            for _ in range(2):
                self.change_named_elements(name, count, new, grow)
            self.put(f"print({name})")
        # Changed once more, so an element two places hold shows in both.
        self.put(grow(f"{x}[{first}]"))
        self.put(f"print({x}{f', {other}' if other else ''})")

    def elements(self, x, first, count):
        return Slice(self.slice_of(x, first, count)[0], x, f"{first}", f"{first + count}", first + count)

    def change_named_elements(self, name, count, new, grow):
        way = self.random.choice(["list", "moved", "each", "element", "turned"])
        if way == "each":
            each = self.new_name("each")
            with self.block(f"for {each} in mut {name}", f"for {each} in {name}"):
                self.put(grow(each))
        elif way == "element":
            self.put(grow(f"{name}[{self.random.randrange(count)}]"))
        elif way == "turned":
            self.put(f"turnEnds({name})")
        else:
            self.write_named(name, count, new, way == "moved")

    # A slice of `x`, a list of rows or of ships, changed: its old elements are freed or moved on, once each. `new` writes
    # a new element, `grow` a line changing one, and `other`, if any, is a list like `x`.
    def change_slice(self, x, new, grow, other=None):
        first, count = self.digit() % 2, self.random.choice([1, 2, 2])
        part, python = self.slice_of(x, first, count)
        kind = self.random.choice(["written", "moved", "copied", "traded", "each", "element", "grown"])
        needed = first + count + (kind in ("copied", "traded"))
        self.fill_up(x, needed, new)
        if kind == "written":
            values = f"[{', '.join(new() for _ in range(count))}]"
            self.put(f"{part} = {values}", f"{python} = {values}")
        elif kind == "moved":
            self.move_into_slice(x, first, count, new, other)
        elif kind == "copied":
            source, copied = self.slice_of(x, first + 1, count)
            self.put(f"{part} = {source}.copy()", f"{python} = [each.copy() for each in {copied}]")
        elif kind == "traded":
            self.trade_slices(x, first, count, new, other)
        elif kind == "each":
            each = self.new_name("each")
            with self.block(f"for {each} in mut {part}", f"for {each} in {python}"):
                self.put(grow(each))
        elif kind == "element":
            at = self.random.randrange(count)
            line = grow(f"{part}[{at}]")
            self.put(line, line.replace(part, python))
        else:
            own = self.new_name("own")
            self.put(f"{own} := {part}.copy()", f"{own} = [each.copy() for each in {python}]")
            self.put(f"{own}.append({new()})")
            self.put(grow(f"{own}[0]"))
            self.put(f"print({own})")
        # Changed once more, so an element two lists hold shows in both.
        self.put(grow(f"{x}[{first}]"))
        self.put(f"print({x}{f', {other}' if other else ''})")

    # New ones added until `x` holds `needed`, a number or how many another list holds.
    def fill_up(self, x, needed, new):
        with self.block(f"while {x}.len() < {needed}"):
            self.put(f"{x}.append({new()})", kept=True)

    # A whole list moved in, one made for it or the other one, which then starts anew.
    def move_into_slice(self, x, first, count, new, other):
        if other is None or self.chance(0.5):
            more = self.new_name("more")
            part, python = self.slice_of(x, first, count)
            self.put(f"{more} := [{', '.join(new() for _ in range(count))}]")
            self.put(f"{part} = {more}", f"{python} = {more}")
        else:
            self.move_other_into_slice(x, first, new, other)

    def move_other_into_slice(self, x, first, new, other):
        self.fill_up(x, f"{first} + {other}.len()", new)
        self.put(f"{x}[{first} ..< {first} + {other}.len()] = {other}", f"{x}[{first}:{first} + len({other})] = {other}")
        self.put(f"{other} = [{new()}]")

    # With a slice of the other list, or with the element after it in its own, of which there is one.
    def trade_slices(self, x, first, count, new, other):
        if other is None or self.chance(0.5):
            (one, one_python), (two, two_python) = self.slice_of(x, first, 1), self.slice_of(x, first + count, 1)
            self.put(f"{one}, {two} = {two}, {one}", f"{one_python}, {two_python} = {two_python}, {one_python}")
            return
        start = self.digit() % 2
        (one, one_python), (two, two_python) = self.slice_of(x, first, count), self.slice_of(other, start, count)
        self.fill_up(other, start + count, new)
        self.put(f"{one}, {two} = {two}, {one}", f"{one_python}, {two_python} = {two_python}, {one_python}")

    # A row to write into a list of rows.
    def new_row(self):
        n = self.digit()
        return self.random.choice([f"[{n}, {n + 1}]", f"[{n}]", "a.copy()", "b.copy()"])

    # A line growing a row.
    def grow_row(self, row):
        return f"{row}.append({self.digit()})"

    # `-> nothing` written, or left out: an answer is then given, and dropped by what calls it.
    def may_say_nothing(self, start):
        return self.first_line(start, f"{start} -> nothing")

    # Functions keeping the list they are given: changed and given back, emptied into another, or stored.
    def put_keeping_functions(self):
        with self.block("keepGrown(keep xs: List[i64], n: i64) -> List[i64] :=", "def keepGrown(xs, n):"):
            with self.block("if n == 5"):
                self.put("return [n]")
            with self.block("if n % 3 == 1"):
                self.put("own := xs")
                self.put("own.append(n)")
                self.put("return own")
            self.put("grow(xs, n)")
            self.put("print(xs)")
            self.put("return xs", kept=True)
        with self.block("keepStored(keep xs: List[i64], n: i64) -> List[List[i64]] :=", "def keepStored(xs, n):"):
            with self.block("if n % 2 == 0"):
                self.put("return [[n]]")
            self.put("rows := [[n]]")
            self.put("rows.append(xs)")
            self.put("print(rows)")
            self.put("return rows", kept=True)

    # Functions taking one that gives nothing, for every row, once, n times, or handing a list over; and functions of
    # one line whose call gives an answer.
    def put_dropping_functions(self):
        with self.block(self.may_say_nothing("forEach(rows: List[List[i64]], act: List[i64] -> nothing)"),
                        "def forEach(rows, act):"):
            with self.block("for row in rows"):
                with self.block("if row.len() == 4"):
                    self.put("return")
                self.put("act(row)")
        self.put(self.may_say_nothing("visit[T](x: T, act: T -> nothing)") + " act(x)", "def visit(x, act): act(x)")
        with self.block(self.may_say_nothing("often(n: i64, act: () -> nothing)"), "def often(n, act):"):
            with self.block("for _ in 0 ..< n", "for _ in range(n)"):
                self.put("act()")
        with self.block(self.may_say_nothing("handOver(keep xs: List[i64], n: i64, act: (keep List[i64], i64) -> nothing)"),
                        "def handOver(xs, n, act):"):
            with self.block("if n == 4"):
                self.put("return")
            self.put("act(xs, n)")
        with self.block(self.may_say_nothing("feed(n: i64, act: (keep List[i64], i64) -> nothing)"),
                        "def feed(n, act):"):
            with self.block("for i in 0 ..< n", "for i in range(n)"):
                self.put("own := made(i)")
                self.put("own.append(n)")
                self.put("act(own, i)")
        self.put(self.may_say_nothing("tell(xs: List[i64])") + " print(xs.len(), xs)", "def tell(xs): print(len(xs), xs)")
        for start, call in [("tossMade(n: i64)", "madeRows(n)"),
                            ("tossLonger(xs: List[i64], ys: List[i64])", "longer(xs, ys)"),
                            ("tossOr(xs: List[i64], n: i64)", "orMade(xs, n)"),
                            ("tossGrown(mut xs: List[i64], n: i64)", "grown(xs, n)"),
                            ("tossKept(keep xs: List[i64], n: i64)", "keepGrown(xs, n)")]:
            inputs = re.sub(r": [\w\[\]]+|mut |keep ", "", start)
            self.put(f"{self.may_say_nothing(start)} {call}", f"def {inputs}: return {call}")
        self.put_stepping_functions()

    # Functions given one that may change what it is given, `mut` in its type, for one list, every row, or twice.
    def put_stepping_functions(self):
        with self.block(self.may_say_nothing("bump(mut xs: List[i64])"), "def bump(xs):"):
            with self.block("for x in mut xs", "for i in range(len(xs))"):
                self.put("x += 1", "xs[i] += 1")
        self.put(self.may_say_nothing("stepOne(mut xs: List[i64], step: mut List[i64] -> nothing)") + " step(xs)",
                 "def stepOne(xs, step): step(xs)")
        with self.block(self.may_say_nothing("stepAll(mut rows: List[List[i64]], step: mut List[i64] -> nothing)"),
                        "def stepAll(rows, step):"):
            with self.block("for row in mut rows", "for row in rows"):
                self.put("stepOne(row, step)")
        with self.block(self.may_say_nothing("stepWith(mut xs: List[i64], n: i64, "
                                             "step: (mut List[i64], i64) -> nothing)"),
                        "def stepWith(xs, n, step):"):
            self.put("step(xs, n)")
            with self.block("if n % 2 == 0"):
                self.put("step(xs, n + 1)")

    # What may be given where a function's type says `mut`: one that changes its input, or one that only looks.
    def stepper(self):
        n = self.digit()
        return self.random.choice(["bump", "tell", f"xs => xs.append({n})", f"xs => grow(xs, {n})",
                                   f"xs => addAll(xs, [{n}, 1])", "xs => xs.clear()", f"xs => tossGrown(xs, {n})"])

    def two_stepper(self):
        return self.random.choice(["grow", "tossGrown", "(xs, m) => xs.append(m)", "(xs, m) => grow(xs, m + 1)",
                                   "(xs, m) => tell(xs)"])

    # Lists changed through a function given; `x` and `y` are lists, `rows` a list of them or None.
    def step_lists(self, x, y, rows=None):
        n = self.digit()
        kind = self.random.randrange(3)
        if kind == 0:
            self.put(f"stepOne({x}, {self.stepper()})")
        elif kind == 1:
            self.put(f"stepWith({x}, {n}, {self.two_stepper()})")
        else:
            if rows is None:
                rows = self.new_name("rows")
                self.put(f"{rows} := [{y}.copy(), [{n}]]")
            self.put(f"stepAll({rows}, {self.stepper()})")
            self.put(f"print({rows})")
        self.put(f"print({x})")

    # What may be given where a list is only looked at, where one is handed over, or where a number is given.
    def looker(self):
        n = self.digit()
        return self.random.choice(["tell", "tell", f"xs => longer(xs, [{n}, 1])", f"xs => orMade(xs, {n})",
                                   "xs => xs.copy()", f"xs => keepGrown(xs.copy(), {n})",
                                   f"xs => longer(madeRows({n})[1], xs)", f"xs => tossOr(xs, {n})"])

    def keeper(self):
        return self.random.choice(["keepGrown", "keepStored", "tossKept", "orMade", "tossOr", "early",
                                   "(xs, m) => keepGrown(xs, m)", "(xs, m) => keepStored(xs, m + 1)",
                                   "(xs, m) => tossKept(xs, m)", "(xs, m) => longer(xs, [m])"])

    def giver(self):
        n = self.digit()
        return self.random.choice(["made", "madeRows", "tossMade", "m => made(m)", "m => tossMade(m + n)",
                                   f"m => longer(made(m), [{n}, n])"])

    # Answers nobody asked for, dropped: by a function's type, by a first line saying nothing, or on a line alone. `x`
    # and `y` are lists; `x` is made anew where it is handed over.
    def drop_answers(self, x, y):
        n = self.digit()
        kind = self.random.randrange(8)
        if kind == 0:
            self.put(f"visit({self.random.choice([x, y, f'made({n})'])}, {self.looker()})")
        elif kind == 1:
            self.put(f"forEach({self.random.choice([f'madeRows({n})', f'[{x}.copy(), {y}.copy(), [{n}]]'])}, {self.looker()})")
        elif kind == 2:
            self.put(f"visit({n}, {self.giver()})")
        elif kind == 3:
            call = self.random.choice([f"tossMade({n})", "made(n)", f"longer(made(n), [{n}, 1])",
                                       f"keepGrown([n, {n}], {n})", f"tossKept(made({n}), n)"])
            self.put(f"often({n % 4}, () => {call})")
        elif kind == 4:
            self.put(f"feed({n % 5}, {self.keeper()})")
        elif kind == 5:
            given = self.random.choice([f"{x}.copy()", f"made({n})", f"[{n}]"])
            self.put(f"handOver({given}, {self.digit()}, {self.keeper()})")
        elif kind == 6:
            self.put(self.random.choice([f"handOver({x}, {n}, {self.keeper()})", f"tossKept({x}, {n})",
                                         f"print(keepStored({x}, {n}))"]))
            self.put(f"{x} = [{n}, 1]", kept=True)
        else:
            self.put(self.random.choice([f"tossMade({n})", f"tossLonger({x}, {y})", f"tossOr({x}, {n})",
                                         f"tossGrown({x}, {n})", f"tossKept({x}.copy(), {n})",
                                         f"{x} = keepGrown({y}.copy(), {n})"]))

    # What one of `calls` gives, which may be what it was given: read at once, looped over, or held.
    def use_returned(self, measured, calls, changes, numbers=False):
        kind = self.random.choice(["print", "loop", "hold", "hold", "pick", "pick"])
        (call, python), back = in_both(self.random.choice(calls)), self.new_name("back")
        if kind == "print":
            other, other_python = in_both(self.random.choice(calls))
            self.put(f"print({call}, {other})", f"print({python}, {other_python})")
        elif kind == "loop" and numbers:
            x = self.new_name("x")
            with self.block(f"for {x} in {call}"):
                self.put(f"if {x} == {self.digit()} then {self.random.choice(['break', 'continue', self.give()])}")
                self.put(f"print({x})")
        else:
            if kind == "pick":
                self.name_picked(measured, back, lambda: self.random.choice(calls))
            else:
                self.put(f"{back} := {call}", f"{back} = {python}")
            self.hold(measured, back, changes)

    # Read again after changes to what it surely isn't, `apart`; those to what it may be come after its last use, as a
    # plain name keeps its value (docs/design/plain-names.md).
    def hold(self, measured, back, changes, apart=()):
        # Left out, what the call made is freed where it was named.
        if self.chance(0.1):
            return
        self.put(f"print({back})")
        for change in apart:
            self.put(change)
        if self.chance(0.2):
            self.leave_on(measured)
        self.put(f"print({back})")
        for change in self.random.sample(changes, self.random.randint(0, len(changes))):
            self.put(change)

    # An interface asking for `==`, and a function for any type having it.
    def put_comparing_functions(self):
        with self.block("Alike := interface", "if True:"):
            self.put("(a: ThisType) == (b: ThisType) -> bool", "pass")
        self.put("alike[T: Alike](one: T, other: T) -> bool := one == other", "def alike(one, other): return one == other")

    # Two values of one type compared with `==` and `!=`: `places` have that type, `others` may take it from beside them.
    # Often one with itself or its copy, as two made apart are seldom equal. `measured` is a list an early exit asks
    # about; `loops` says that both sides are there however a loop's body changes them.
    def compare_values(self, measured, places, others, loops=True):
        def sides(others=others):
            place = in_both(self.random.choice(places))
            if self.chance(0.4):
                return place, self.random.choice([place, tuple(f"{one}.copy()" for one in place)])
            return place, in_both(self.random.choice(others))

        def compared(sign):
            (one, one_python), (other, other_python) = sides()
            return f"{one} {sign} {other}", f"{one_python} {sign} {other_python}"

        way = self.random.choice(["alike", "alike", "chain"] + ["ask"] * 7)
        if way == "alike":
            # `[]` beside a list doesn't take its type in a call yet (ROADMAP.md, phase 6).
            typed = [other for other in others if "[]" not in other]
            (one, one_python), (other, other_python) = sides(typed)
            self.put(f"print(alike({one}, {other}))", f"print(alike({one_python}, {other_python}))")
        elif way == "chain":
            # `!=` doesn't chain.
            (first, first_python), (same, python) = in_both(self.random.choice(others)), compared("==")
            self.put(f"print({first} == {same})", f"print({first_python} == {python})")
        else:
            self.use_answer(measured, "same", compared(self.random.choice(["==", "==", "!="])), compared("!="), loops)

    # A question answered true or false, in both languages, used in one of the ways one can be; `second` is printed
    # beside it, or asked by a loop. A name for the answer starts with `name`.
    def use_answer(self, measured, name, question, second, loops):
        (asked, python), (again, again_python) = question, second
        ways = ["print", "print", "name", "leave", "pick"]
        if self.depth < DEEPEST_BLOCK:
            ways += ["branch"] + ["loop"] * loops
        way = self.random.choice(ways)
        if way == "print":
            self.put(f"print({asked}, {again})", f"print({python}, {again_python})")
        elif way == "name":
            name = self.new_name(name)
            self.put(f"{name} := {asked}", f"{name} = {python}")
            self.put(f"print({name})")
        elif way == "leave":
            with self.block(f"if {asked}", f"if {python}"):
                self.put(self.random.choice(["break", "continue", self.give()]) if self.loops else self.give())
        elif way == "pick":
            n = self.digit()
            self.put(f"print(if {asked} then {measured} else [{n}, n])", f"print({measured} if {python} else [{n}, n])")
        elif way == "branch":
            with self.block(f"if {asked}", f"if {python}"):
                self.some_statements(2)
        else:
            k = self.new_name("k")
            self.put(f"{k} := 0")
            with self.loop(f"while {again} and {k} < 3", f"while {again_python} and {k} < 3"):
                self.put(f"{k} += 1", kept=True)
                self.some_statements(3)

    # What asks whether two lists can be ordered, as `<` stops the program for two lengths or two empty lists
    # (docs/design/comparisons.md), and gives a list with every number moved, so that both answers come.
    def put_ordering_functions(self):
        self.put("fits(xs, ys) -> bool := xs.len() > 0 and xs.len() == ys.len()",
                 "def fits(xs, ys): return len(xs) > 0 and len(xs) == len(ys)")
        with self.block("rowsFit(rows: List[List[i64]], others: List[List[i64]]) -> bool :=",
                        "def rowsFit(rows, others):"):
            self.put("if not fits(rows, others) then return false", "if not fits(rows, others): return False")
            with self.block("for i in 0 ..< rows.len()", "for i in range(len(rows))"):
                self.put("if not fits(rows[i], others[i]) then return false",
                         "if not fits(rows[i], others[i]): return False")
            self.put("return true", "return True", kept=True)
        with self.block("raised(xs: List[i64], n: i64) -> List[i64] :=", "def raised(xs, n):"):
            self.put("more: List[i64] = []", "more = []")
            with self.block("for x in xs"):
                self.put("more.append(x + n)")
            self.put("return more", kept=True)
        with self.block("raisedRows(rows: List[List[i64]], n: i64) -> List[List[i64]] :=", "def raisedRows(rows, n):"):
            self.put("more: List[List[i64]] = []", "more = []")
            with self.block("for row in rows"):
                self.put("more.append(raised(row, n))")
            self.put("return more", kept=True)

    # Two or three values of one type ordered, each asked only once `fits` says it can be. The other is often the first
    # with its numbers moved by `raised`, or its copy, as two made apart seldom have one length. `signs` are those the
    # type has, `tuples` says that a value may go in a tuple beside a number.
    def order_values(self, measured, places, others, fits, raised, loops=True, signs=("<", "<=", ">", ">="), tuples=True):
        def moved(value, by):
            return tuple(f"{raised}({one}, {by})" for one in value)

        def question():
            place, sign, by = in_both(self.random.choice(places)), self.random.choice(signs), self.random.randint(-1, 2)
            other = self.random.choice([moved(place, by), moved(place, by), tuple(f"{one}.copy()" for one in place),
                                        in_both(self.random.choice(others))])
            asked, python = (f"{fits}({one}, {two})" for one, two in zip(place, other))
            if self.chance(0.25):
                before = self.random.choice([one for one in signs if one[0] == sign[0]])
                first = moved(place, self.random.randint(-2, 1))
                return (f"{asked} and {first[0]} {before} {place[0]} {sign} {other[0]}",
                        f"{python} and ordered({first[1]}, '{before}', {place[1]}, '{sign}', {other[1]})")
            if tuples and self.chance(0.25):
                # A named list put in a tuple is moved there, so only one made or written here goes in without a copy.
                (one, one_python), (two, two_python), n, m = place, other, self.digit(), self.digit()
                kept = "" if two.startswith((raised, "[")) else ".copy()"
                place = f"({one}.copy(), {n})", f"Pair([{one_python}.copy(), {n}])"
                other = f"({two}{kept}, {m})", f"Pair([{two_python}{kept}, {m}])"
            return (f"{asked} and {place[0]} {sign} {other[0]}", f"{python} and ordered({place[1]}, '{sign}', {other[1]})")

        self.use_answer(measured, "ordered", question(), question(), loops)

    def order_numbers(self, x, y, loops=True):
        n = self.digit()
        places, others = [x, x, y, f"made({n})"], [x, y, f"made({n})", f"longer({x}, {y})", f"orMade({y}, {n})"]
        if self.chance(0.3):
            loops, part = False, self.any_slice(x)
            self.have(part)
            places += [(part.caracal, part.python)] * 3
            others += [(part.caracal, part.python)] * 2
        else:
            # Not beside a slice: where both lengths are seen while compiling, two that differ are an error.
            # Often, or a tuple holding a written list is hardly ever ordered.
            others += [f"[{n}, {n + 1}]", f"[{n}]"] * 3
        self.order_values(x, places, others, "fits", "raised", loops)

    def order_rows(self, g, h):
        n, loops = self.digit(), True
        places, others = [g, g, h, f"madeRows({n})"], [g, h, f"madeRows({n})", f"longer({g}, {h})"]
        if self.chance(0.3):
            loops, count = False, self.random.choice([1, 2])
            self.fill_up(g, count, self.new_row)
            places += [self.slice_of(g, 0, count)] * 3
        else:
            others += [f"[[{n}, {n + 1}], [{n}]]", f"[[{n}]]"]
        self.order_values("a", places, others, "rowsFit", "raisedRows", loops)

    # Lists of numbers: `x` and `y`, slices of `x`, written ones and ones a function made.
    def compare_numbers(self, x, y, loops=True):
        n = self.digit()
        places = [x, x, y, f"made({n})"]
        others = [x, y, f"[{n}, {n + 1}]", f"[{n}]", "[]", f"made({n})", f"longer({x}, [{n}, 1])", f"orMade({y}, {n})",
                  f"madeRows({n})[0]"]
        if self.chance(0.3):
            loops, part = False, self.any_slice(x)
            self.have(part)
            places += [(part.caracal, part.python)] * 3
            others += [(part.caracal, part.python)] * 2
        self.compare_values(x, places, others, loops)

    # Lists of rows, two that may take more rows.
    def compare_rows(self, g, h):
        n, loops = self.digit(), True
        places = [g, g, h, f"madeRows({n})"]
        others = [g, h, f"[[{n}, {n + 1}], [{n}]]", f"[[{n}], a.copy()]", "[]", "[[]]", f"madeRows({n})",
                  f"longer({g}, {h})"]
        if self.chance(0.3):
            loops, count = False, self.random.choice([0, 1, 2])
            self.fill_up(g, count, self.new_row)
            part = self.slice_of(g, 0, count)
            places += [part] * 3
            others += [part] * 2
        self.compare_values("a", places, others, loops)

    def new_name(self, start):
        self.names += 1
        return f"{start}{self.names}"

    def digit(self):
        return self.random.randrange(9)

    def chance(self, share):
        return self.random.random() < share

    def taken(self, x, position):
        quick = ", keepOrder = false" if self.chance(0.4) else ""
        return f"{x}.remove({position}{quick})"

    # Every number of `x` a condition holds for: some, all or none.
    def taken_where(self, x):
        n = self.digit()
        condition = self.random.choice([f"x => x % 3 == {n % 3}", f"x => x > {n}", f"x => x == {n}", "x => x >= 0"])
        return f"{x}.removeWhere({condition})"

    # Dropped, printed beside its list, kept and changed, asked its length, or looped over.
    def take_numbers_where(self, x, other):
        gone, n = self.new_name("gone"), self.digit()
        kind = self.random.choice(["drop", "print", "keep", "length", "loop", "into"])
        if kind == "drop":
            self.put(self.taken_where(x))
        elif kind == "print":
            self.put(f"print({self.taken_where(x)}, {x})")
        elif kind == "keep":
            self.put(f"{gone} := {self.taken_where(x)}")
            self.put(f"{gone}.append({n})")
            self.put(f"print({gone}, {x})")
        elif kind == "length":
            self.put(f"print({x}.len(), {self.taken_where(x)}.len(), {x}.len())")
        elif kind == "loop":
            with self.block(f"for {gone} in {self.taken_where(x)}"):
                self.put(f"print({gone})")
        else:
            with self.block(f"if {x}.len() < 9"):
                self.put(f"{other} = {self.taken_where(x)}")

    # Numbers out of `x`: its last, one between two reads of its first, one into another list, and all but a few.
    def take_numbers_out(self, x, other):
        with self.block(f"if {x}.len() > 1"):
            self.put(self.random.choice([
                f"print({self.taken(x, 'last')}, {x})",
                f"print({x}[0] + {self.taken(x, 0)} * 10 + {x}[0] * 100, {x})",
                f"{other}.append({self.taken(x, 1)})",
                f"while {x}.len() > {1 + self.digit() % 3} do {self.taken(x, 0)}",
                self.taken(x, self.random.choice([0, 1, "last"])),
            ]))

    def statements(self, count):
        for _ in range(count):
            kind = self.random.choice(self.KINDS)
            self.made.add(kind)
            getattr(self, kind)()

    def some_statements(self, most):
        self.statements(self.random.randint(1, most))

    # The branches, loops and early exits every maker mixes its own statements into. `measured` is the list whose
    # length they ask about.

    def branch_on(self, measured):
        if self.depth >= DEEPEST_BLOCK:
            self.put(f"print({self.digit()})")
            return
        with self.block(f"if {measured}.len() % 2 == {self.digit() % 2}"):
            self.some_statements(3)
        if self.chance(0.5):
            with self.block("else"):
                self.some_statements(3)

    # An `if` each branch of which names the same thing by `name_one`, some by an `if` inside.
    def name_in_branches(self, measured, name_one):
        def branch():
            if self.depth < DEEPEST_BLOCK and self.chance(0.25):
                self.name_in_branches(measured, name_one)
            else:
                name_one()

        with self.block(f"if {measured}.len() % 2 == {self.digit() % 2}"):
            branch()
        if self.chance(0.3):
            with self.block(f"elif {measured}.len() > {self.digit() % 5}"):
                branch()
        with self.block("else"):
            branch()

    # `if c then a else b` in both languages, each side given by `value`, in Caracal or in both, or a choice itself.
    def choice(self, measured, value, inside=0):
        def side():
            if inside < 2 and self.chance(0.25):
                caracal, python = self.choice(measured, value, inside + 1)
                return f"({caracal})", f"({python})"
            return in_both(value())

        (first, python_first), (second, python_second) = side(), side()
        asked = f"{measured}.len() % 2 == {self.digit() % 2}"
        return (f"if {asked} then {first} else {second}",
                f"{python_first} if {in_python(asked)} else {python_second}")

    # The name given one of what `value` gives, on one line or by an `if`'s branches; `given` holds its type, if written.
    def name_picked(self, measured, name, value, given=" :="):
        def name_one(caracal, python):
            self.put(f"{name}{given} {caracal}", f"{name} = {python}")

        if self.chance(0.5):
            name_one(*self.choice(measured, value))
        else:
            self.name_in_branches(measured, lambda: name_one(*in_both(value())))

    # With no name, a choice only looks at its lists.
    def look_at_choice(self, measured, value):
        caracal, python = self.choice(measured, value)
        kind = self.random.choice(["print", "len", "copy", "loop"])
        if kind == "print":
            self.put(f"print({caracal})", f"print({python})")
        elif kind == "len":
            self.put(f"print(({caracal}).len())", f"print(len({python}))")
        elif kind == "copy":
            self.put(f"print(({caracal}).copy())", f"print(({python}).copy())")
        else:
            x = self.new_name("x")
            with self.block(f"for {x} in {caracal}", f"for {x} in ({python})"):
                self.put(f"if {x} == {self.digit()} then {self.random.choice(['break', 'continue', self.give()])}")
                self.put(f"print({x})")

    # Given to what `keeps` it, a line's start and end, a choice moves the list picked; `lists` are then made anew.
    def move_choice(self, measured, lists, value, keeps):
        caracal, python = self.choice(measured, value)
        start, end = keeps
        self.put(f"{start}{caracal}{end}", f"{start}{python}{end}")
        for one in lists:
            self.put(f"{one} = [{self.digit()}]")

    def count_up(self):
        if self.depth >= DEEPEST_BLOCK:
            self.put(f"print({self.digit()})")
            return
        item, rounds = self.new_name("item"), self.digit() % 4
        # Times n, so the compiler can't work the rounds out.
        with self.loop(f"for {item} in 0 ..< {rounds} * n", f"for {item} in range({rounds} * n)"):
            self.put(f"print({item})")
            self.some_statements(4)

    def loop_while(self, measured):
        if self.depth >= DEEPEST_BLOCK:
            self.put(f"print({self.digit()})")
            return
        k = self.new_name("k")
        self.put(f"{k} := 0")
        with self.loop(f"while {k} < 3 and {measured}.len() < 5"):
            self.put(f"{k} += 1", kept=True)
            self.some_statements(4)

    @contextlib.contextmanager
    def loop(self, caracal, python=None):
        self.loops += 1
        with self.block(caracal, python):
            yield
        self.loops -= 1

    def leave_on(self, measured):
        with self.block(f"if {measured}.len() == {self.digit() % 4}"):
            self.put(self.random.choice(["break", "continue", self.give()]) if self.loops else self.give())

    # What the program's function gives back, here or at its end: one of its lists, emptied where it was, or a new one.
    def give(self):
        return f"return {self.random.choice([*self.GIVEN, *self.GIVEN, '[]', f'{self.GIVEN[0]}.copy()'])}"

    def put_end(self):
        self.put(f"return {self.random.choice(self.GIVEN)}", kept=True)


# Three lists of whole numbers.
class ListMaker(Maker):
    GIVEN = ["a", "b", "c"]
    KINDS = ["new", "new", "copy", "move", "move", "swap", "turn", "append", "take_out", "take_out", "take_where", "take_where", "show", "show", "read", "local", "picked",
             "choose", "keep_choice", "pass_on", "pass_on", "give_to_change", "give_to_change", "returned", "returned",
             "returned", "drop", "drop", "drop", "branch", "branch", "count_up", "repeat", "leave", "step", "step",
             "change_given", "change_given", "use_slice", "use_slice", "use_slice", "use_slice", "name_slice",
             "name_slice", "name_slice", "name_slice", "compare", "compare", "compare", "order", "order", "order"]

    def make(self):
        self.put_comparing_functions()
        self.put_looking_functions()
        self.put_changing_functions()
        self.put_giving_functions()
        self.put_returning_functions()
        self.put_ordering_functions()
        self.put_keeping_functions()
        self.put_dropping_functions()
        with self.block("f(n: i64) :=", "def f(n):"):
            self.put("a := [n, 2]")
            self.put("b := [3]")
            self.put("c := [4, 5, 6]")
            self.statements(12)
            self.put_end()
        self.put("print(f(1))", kept=True)
        return self.lines

    def any_list(self):
        return self.random.choice("abc")

    def give_to_change(self):
        x, y = self.two_lists()
        self.put(self.random.choice([
            f"grow({x}, {self.digit()})",
            f"if {x}.len() > 0 then print({x}[0] + grow({x}, {self.digit()}), {x})",
            f"{x}.append(grow({x}, {self.digit()}) + grow({y}, 1))",
        ]))

    def two_lists(self):
        return self.random.sample("abc", 2)

    def step(self):
        self.step_lists(*self.two_lists())

    def change_given(self):
        self.change_given_lists(*self.two_lists())

    def use_slice(self):
        self.use_numbers_slice(*self.two_lists())

    def name_slice(self):
        self.use_named_slice(*self.two_lists())

    def compare(self):
        self.compare_numbers(*self.two_lists())

    def order(self):
        self.order_numbers(*self.two_lists())

    def new(self):
        n = self.digit()
        self.put(f"{self.any_list()} = {self.random.choice([f'[{n}, {n + 1}]', f'made({n + 1})'])}")

    def copy(self):
        x, y = self.two_lists()
        self.put(f"{x} = {y}.copy()")

    def move(self):
        x, y = self.two_lists()
        self.put(f"{x} = {y}")
        self.put(f"{y} = [{self.digit()}]")

    def swap(self):
        x, y = self.two_lists()
        self.put(f"{x}, {y} = {y}, {x}")

    def turn(self):
        self.put("a, b, c = b, c, a")

    def append(self):
        self.put(f"{self.any_list()}.append({self.digit()})")

    def show(self):
        self.put(f"print({self.any_list()})")

    def take_out(self):
        self.take_numbers_out(*self.two_lists())

    def take_where(self):
        self.take_numbers_where(*self.two_lists())

    # Any list may be empty: a stepper may have cleared it (`xs => xs.clear()`).
    def read(self):
        x = self.any_list()
        self.put(f"if {x}.len() > 0 then print({x}.len() + {x}[0])")

    # Given to a function that only looks: a variable, a list with no name, and several at once.
    def pass_on(self):
        (x, y), n = self.two_lists(), self.digit()
        self.put(self.random.choice([
            f"print(total({x}), {x})",
            f"print(total({x}.copy(), {n}), total([{n}, 1]))",
            f"print(total(made({n})), made({n}), madeRows({n}).len())",
            f"print(totals([{x}.copy(), {y}.copy()]), total({y}, total({x})))",
            f"{y} = [total({x}), total({x}, {n})]",
        ]))

    # The third list is in none of the calls, so it may change in any way.
    def returned(self):
        x, y, z = self.random.sample("abc", 3)
        n = self.digit()
        changes = [f"if {x}.len() > 0 then {x}[0] = {n}", f"if {y}.len() > 0 then {y}[0] += 1", f"{z}.append({n})",
                   f"{z} = [{n}]", f"grow({z}, {n})"]
        if self.chance(0.2):
            back = self.new_name("back")
            self.put(f"{back} := grown({x}, {n})")
            self.hold(z, back, changes)
            return
        calls = [f"longer({x}, {y})", f"longer({x}, [{n}, 1])", f"longer(made({n}), {y})", f"orMade({x}, {n})",
                 f"turned({x}, {y}, {n % 4})", f"longer({x}, orMade({y}, {n}))", f"orMade(longer({x}, {y}), {n})",
                 f"early({x}, {n})", f"longer(madeRows({n})[0], {x})", f"orMade(madeRows({n})[1], {n})"]
        if self.chance(0.2):
            self.put(f"{self.any_list()} = {self.random.choice(calls)}.copy()")
            return
        self.use_returned(z, calls, changes, numbers=True)

    def drop(self):
        self.drop_answers(*self.two_lists())

    def local(self):
        x, y = self.two_lists()
        t = self.new_name("t")
        self.put(f"{t} := {x}.copy()")
        self.put(f"{t}.append({self.digit()})")
        self.put(f"{y} = {t}")

    # Every branch has a list of its own, so it changes and moves after the `if`.
    def picked(self):
        x, y = self.two_lists()
        t, n = self.new_name("t"), self.digit()
        self.name_picked(x, t, lambda: self.random.choice([x, f"{y}.copy()", f"[{n}]"]))
        self.put(f"{x} = [{n}, 2]")
        if self.chance(0.3):
            self.leave_on(y)
        self.put(f"{t}.append({n})")
        self.put(self.random.choice([f"print({t})", f"{y} = {t}"]))

    def choose(self):
        x, y = self.two_lists()
        n = self.digit()
        self.look_at_choice(x, lambda: self.random.choice([x, y, "a", f"[{n}, 1]"]))

    def keep_choice(self):
        x, y = self.two_lists()
        z, n = self.any_list(), self.digit()
        self.move_choice(y, [one for one in (x, y) if one != z],
                         lambda: self.random.choice([x, y, f"{z}.copy()", f"[{n}, 1]"]), (f"{z} = ", ""))

    def branch(self):
        self.branch_on(self.any_list())

    def repeat(self):
        self.loop_while(self.any_list())

    def leave(self):
        self.leave_on(self.any_list())


# Two lists of lists, g and h, and two lists moved in and out of them, a and b.
class GridMaker(Maker):
    GIVEN = ["g", "h"]
    KINDS = ["move_row_in", "move_row_in", "append_literal", "set_row", "set_row", "copy_row", "trade_cells", "look_at_row",
             "change_row", "two_rows", "rows_apart", "each_two_rows", "pick_row", "pick_row", "change_picked_row", "append_to_row",
             "long_row", "waiting_grid", "waiting_branches", "waiting_branches", "each_row", "change_each_row", "copy",
             "move", "swap", "swap_rows", "swap_rows", "clear", "take_out", "take_out", "take_where", "take_where", "new", "show", "show", "show_aligned", "change_list",
             "cell", "row_in_literal", "read_literal",
             "choose", "keep_choice", "pass_on", "pass_on", "give_to_change", "give_to_change", "returned_row",
             "returned_row", "returned_row", "returned_grid", "returned_grid", "drop", "drop", "drop", "branch",
             "count_up", "repeat", "leave", "step", "step", "change_given", "change_given", "change_given",
             "change_given", "change_rows_slice", "change_rows_slice", "change_rows_slice", "change_rows_slice",
             "use_slice", "use_slice", "use_slice", "use_slice", "name_slice", "name_slice", "name_slice",
             "name_slice", "name_rows_slice", "name_rows_slice", "name_rows_slice", "name_rows_slice", "compare",
             "compare", "compare", "compare", "compare", "compare", "order", "order", "order", "order", "order"]

    def make(self):
        self.put_comparing_functions()
        self.put_looking_functions()
        self.put_changing_functions()
        self.put_giving_functions()
        self.put_returning_functions()
        self.put_ordering_functions()
        self.put_keeping_functions()
        self.put_dropping_functions()
        self.put("trade(mut a: i64, mut b: i64) := a, b = b, a", "pass")
        with self.block("f(n: i64) :=", "def f(n):"):
            self.put("g := [[n, 2], [3]]")
            self.put("h: List[List[i64]] = []", "h = []")
            self.put("a := [4, 5, 6]")
            self.put("b := [7]")
            self.statements(14)
            self.put_end()
        self.put("print(f(1))", kept=True)
        return self.lines

    def grid(self):
        return self.random.choice("gh")

    def row(self):
        return self.random.choice("ab")

    # A grid's rows too, and the grid itself.
    def drop(self):
        g, n, i = self.grid(), self.digit(), self.digit() % 3
        if self.chance(0.5):
            self.drop_answers(*self.random.sample("ab", 2))
        elif self.chance(0.5):
            self.put(f"forEach({g}, {self.looker()})")
        elif self.chance(0.5):
            self.put(f"visit({g}, " + self.random.choice([
                "rows => rows.copy()", f"rows => longer(rows, [[{n}]])", "totals", f"rows => firstLong(rows, {n % 4})",
                f"rows => forEach(rows, {self.looker()})"]) + ")")
        else:
            with self.with_row(g, i):
                self.put(self.random.choice([f"handOver({g}[{i}].copy(), {n}, {self.keeper()})",
                                             f"visit({g}[{i}], {self.looker()})", f"tossGrown({g}[{i}], {n})",
                                             f"tossLonger({g}[{i}], {g}[0])"]))

    # Rows changed through a function given: one, every row of a grid, or a list beside it.
    def step(self):
        g, i = self.grid(), self.digit() % 3
        kind = self.random.randrange(3)
        if kind == 0:
            self.step_lists(*self.random.sample("ab", 2), rows=g)
        elif kind == 1:
            self.put(f"stepAll({g}, {self.stepper()})")
            self.put(f"print({g})")
        else:
            with self.with_row(g, i):
                self.put(f"stepOne({self.row_to_change(g, i)}, {self.stepper()})")
            self.put(f"print({g})")

    # A row, a list beside the grid, or a row's numbers, changed where a function gave them back.
    def change_given(self):
        g, i = self.grid(), self.digit() % 3
        if self.chance(0.3):
            self.change_part_given(*self.random.sample("ab", 2))
            return
        with self.with_row(g, i):
            if self.chance(0.6):
                self.change_row_given(g, i)
            else:
                self.change_part_given(f"{g}[{i}]", self.row())

    # Row i to change, by its position or given back by a function.
    def row_to_change(self, grid, i):
        return f"rowIn({grid}, {i}, {self.digit()})" if self.chance(0.5) else f"{grid}[{i}]"

    # The block runs only if row i is there.
    def with_row(self, grid, i):
        return self.block(f"if {grid}.len() > {i}")

    def use_slice(self):
        self.slice_row_or_list(self.use_numbers_slice)

    def name_slice(self):
        self.slice_row_or_list(self.use_named_slice)

    # Of a row, or of a list beside the grid. A row can't be moved out, so it is never the other list.
    def slice_row_or_list(self, use):
        g, i = self.grid(), self.digit() % 3
        if self.chance(0.4):
            use(*self.random.sample("ab", 2))
            return
        with self.with_row(g, i):
            use(f"{g}[{i}]", self.row())

    # Grids, or a row and a list beside them.
    def compare(self):
        g, i = self.grid(), self.digit() % 3
        if self.chance(0.5):
            self.compare_rows(*self.random.sample("gh", 2))
        elif self.chance(0.3):
            self.compare_numbers(*self.random.sample("ab", 2))
        else:
            with self.with_row(g, i):
                self.compare_numbers(f"{g}[{i}]", self.row(), loops=False)

    def order(self):
        g, i = self.grid(), self.digit() % 3
        if self.chance(0.5):
            self.order_rows(*self.random.sample("gh", 2))
        elif self.chance(0.3):
            self.order_numbers(*self.random.sample("ab", 2))
        else:
            with self.with_row(g, i):
                self.order_numbers(f"{g}[{i}]", self.row(), loops=False)

    def name_rows_slice(self):
        g, h = self.random.sample("gh", 2)
        self.name_elements(g, "List[List[i64]]", self.new_row, self.grow_row, h)

    def change_rows_slice(self):
        g, h = self.random.sample("gh", 2)
        self.change_slice(g, self.new_row, self.grow_row, h)

    def move_row_in(self):
        g, a = self.grid(), self.row()
        with self.block(f"if {g}.len() < {MOST_ROWS}"):
            self.put(f"{g}.append({a})")
            self.put(f"{a} = [{self.digit()}]")

    def append_literal(self):
        g, n = self.grid(), self.digit()
        with self.block(f"if {g}.len() < {MOST_ROWS}"):
            self.put(f"{g}.append({self.random.choice([f'[{n}, {n}]', '[]', f'{self.row()}.copy()'])})")

    def set_row(self):
        g, a, i, n = self.grid(), self.row(), self.digit() % 3, self.digit()
        with self.with_row(g, i):
            row = self.row_to_change(g, i)
            self.put(f"{row} = {a}", f"{row}[:] = {a}" if row.startswith("rowIn") else None)
            self.put(f"{a} = [{n}, {n + 1}]")
            self.put(f"{self.row_to_change(g, i)}.append({n})")

    def copy_row(self):
        g, h = self.random.sample("gh", 2)
        a, i = self.row(), self.digit() % 3
        with self.with_row(g, i):
            self.put(self.random.choice([
                f"{g}[0] = {g}[{i}].copy()",
                f"{a} = {g}[{i}].copy()",
                f"{g} = [{g}[{i}].copy(), {a}.copy()]",
                f"{h} = [{a}.copy(), {g}[{i}].copy()]",
            ]))

    # A position as a number, or as a variable, which only the run compares with another.
    def position(self, i):
        if self.chance(0.5):
            return i
        at = self.new_name("at")
        self.put(f"{at} := {i}", f"{at} = {i}")
        return at

    def look_at_row(self):
        g, i, row = self.grid(), self.digit() % 3, self.new_name("row")
        with self.with_row(g, i):
            # Changed while it is read later, only a live name will do (docs/design/plain-names.md).
            live = "mut " if i == 0 or self.chance(0.5) else ""
            self.put(f"{row} := {live}{g}[{self.position(i)}]")
            self.put(f"print({row}, {row}.len())")
            self.put(f"{g}[{self.position(0)}].append({self.digit()})")
            self.put(f"print({row})")

    def change_row(self):
        g, i, n, row = self.grid(), self.digit() % 3, self.digit(), self.new_name("row")
        with self.with_row(g, i):
            if self.chance(0.3):
                self.fill_row(row, self.row_to_change(g, i), n)
                return
            self.name_live(row, self.row_to_change(g, i))
            self.put(f"{row}.append({n})")
            self.put(f"{row}[0] = {n + 1}")
            if self.chance(0.5):
                # A look given another list changes the grid; in Python that takes [:].
                self.put(f"{row} = [{n}, {n}]", f"{row}[:] = [{n}, {n}]")
                self.put(f"{row}.append({n})")
            self.put(f"print({row}[last])", f"print({row}[-1])")

    # A whole row named with `slice` or not: its size stays, so `=` does the same either way.
    def fill_row(self, row, place, n):
        self.name_live(row, place, "slice ")
        with self.block(f"if {row}.len() > 0"):
            self.put(f"{row}[0] += {n}")
        with self.block(f"if {row}.len() == 2"):
            self.put(f"{row} = [{n}, {n + 1}]", f"{row}[:] = [{n}, {n + 1}]")
        self.put(f"print({row})")

    # After the `if` the row is read only, as a branch may have one of its own.
    # A call changing two numbers of one grid; Python only runs it where they are two.
    def trade_cells(self):
        g, i, j = self.grid(), self.digit() % 3, self.digit() % 3
        with self.with_row(g, max(i, j)):
            with self.block(f"if {g}[{i}].len() > 1 and {g}[{j}].len() > 0"):
                self.put(f"trade({g}[{i}][1], {g}[{j}][0])", f"{g}[{i}][1], {g}[{j}][0] = {g}[{j}][0], {g}[{i}][1]")

    # Two names, for one row when i is j.
    def two_rows(self):
        g, i, j, n = self.grid(), self.digit() % 3, self.digit() % 3, self.digit()
        one, other = self.new_name("row"), self.new_name("row")
        with self.with_row(g, max(i, j)):
            self.name_live(one, f"{g}[{self.position(i)}]")
            live = "mut " if i == j or self.chance(0.5) else ""
            self.put(f"{other} := {live}{g}[{self.position(j)}]")
            self.put(f"{one}.append({other}.len())")
            if self.chance(0.4):
                self.put(f"{one} = [{n}]", f"{one}[:] = [{n}]")
            self.put(f"print({other}, {one})")

    # One call given two rows, or one and a number in the other: which they are only the run tells.
    def rows_apart(self):
        g, at = self.grid(), self.new_name("at")
        i, j = self.random.sample(range(3), 2)
        with self.with_row(g, max(i, j)):
            self.put(f"{at} := {i}", f"{at} = {i}")
            one = f"{g}[{at}]"
            if self.chance(0.4):
                row = self.new_name("row")
                self.put(f"{row} := mut {one}", f"{row} = {one}")
                one = row
            self.put(f"addAll({one}, {g}[{j}])")
            with self.block(f"if {g}[{j}].len() > 0"):
                self.put(f"take({one}, {g}[{j}][0])", f"{one}.append({g}[{j}][0]); {g}[{j}][0] = 0")
            self.put(f"print({g}[{i}], {g}[{j}])")

    def each_two_rows(self):
        g, one, other = self.grid(), self.new_name("row"), self.new_name("row")
        with self.block(f"for {one} in mut {g}"):
            with self.block(f"for {other} in mut {g}"):
                self.put(f"{other}.append({one}.len())")
                self.put(f"{one}[0] += 1")

    def pick_row(self):
        g, h, a, i, n = self.grid(), self.grid(), self.row(), self.digit() % 3, self.digit()
        row, made = self.new_name("row"), self.new_name("made")

        def name_one():
            kind = self.random.choice(["look", "look", "change", "own", "move", "made", "unnamed"])
            if kind == "look":
                self.name_look(row, self.random.choice([f"{g}[{i}]", f"{h}[0]"]))
            elif kind == "change":
                self.put(f"{row} := mut {h}[0]")
                self.put(f"{row}.append({n})")
            elif kind == "own":
                self.put(f"{row} := [{n}, 2]")
                self.put(f"{row}.append({n})")
            elif kind == "move":
                self.put(f"{row} := {a}")
            elif kind == "made":
                self.put(f"{made} := [[{n}], {a}.copy()]")
                self.put(f"{row} := {made}[1]")
            else:
                self.put(f"{row} := [[{n}], {a}.copy()][1]")

        with self.block(f"if {g}.len() > {i} and {h}.len() > 0"):
            if self.chance(0.5):
                self.name_in_branches(self.grid(), name_one)
            else:
                self.name_picked(self.grid(), row, lambda: self.random.choice([
                    f"{g}[{i}]", f"{h}[0]", f"mut {h}[0]", f"[{n}, 2]", a, f"[[{n}], {a}.copy()][1]"]))
            self.put(f"{a} = [{n}]")
            # Left out, what a branch made is freed where it was named.
            if self.chance(0.9):
                self.read_picked(row)

    def read_picked(self, row):
        self.put(f"print({row}, {row}.len())")
        if self.chance(0.3):
            self.leave_on(row)
        if self.chance(0.5):
            x = self.new_name("x")
            with self.block(f"for {x} in {row}"):
                self.put(f"if {x} == {self.digit()} then {self.random.choice(['break', 'continue', self.give()])}")
                self.put(f"print({x})")
            self.put(f"print({row})")

    def change_picked_row(self):
        g, h, i, n, row = self.grid(), self.grid(), self.digit() % 3, self.digit(), self.new_name("row")
        with self.block(f"if {g}.len() > {i} and {h}.len() > 0"):
            self.name_picked(self.grid(), row, lambda: self.random.choice([
                f"mut {g}[{i}]", f"mut {g}[0]", f"mut {h}[0]"]))
            for _ in range(self.random.choice([1, 9])):
                self.put(f"{row}.append({n})")
            if self.chance(0.4):
                self.put(f"{row} = [{n}, {n}]", f"{row}[:] = [{n}, {n}]")
            self.put(f"{row}[0] += {n}")
            self.put(f"print({row})")

    # A row moved out is a list of its own, changed, dropped or moved into the other grid.
    def take_out(self):
        (g, h), i, n = self.random.sample("gh", 2), self.digit() % 3, self.digit()
        row = self.new_name("row")
        with self.with_row(g, i):
            kind = self.random.choice(["own", "own", "drop", "into", "cells"])
            if kind == "own":
                self.put(f"{row} := {self.taken(g, self.random.choice([i, 'last']))}")
                self.put(f"{row}.append({n})")
                self.put(f"print({row}, {g})")
            elif kind == "drop":
                self.put(self.taken(g, i))
            elif kind == "into":
                with self.block(f"if {h}.len() < {MOST_ROWS}"):
                    self.put(f"{h}.append({self.taken(g, i)})")
            else:
                self.take_numbers_out(f"{g}[{i}]", self.row())

    # Rows moved out by their length: dropped, kept and changed, or the other grid's from then on.
    def take_where(self):
        (g, h), i, n = self.random.sample("gh", 2), self.digit() % 3, self.digit()
        if self.chance(0.4):
            with self.with_row(g, i):
                self.take_numbers_where(f"{g}[{i}]", self.row())
            return
        gone = self.new_name("gone")
        taken = f"{g}.removeWhere(row => {self.random.choice([f'row.len() > {n % 4}', 'row.len() == 0', 'row.len() % 2 == 1'])})"
        kind = self.random.choice(["drop", "keep", "keep", "into"])
        if kind == "drop":
            self.put(taken)
        elif kind == "keep":
            self.put(f"{gone} := {taken}")
            with self.block(f"if {gone}.len() > 0"):
                self.put(f"{gone}[0].append({n})")
            self.put(f"print({gone}, {g})")
        else:
            self.put(f"{h} = {taken}")

    def append_to_row(self):
        g, i = self.grid(), self.digit() % 3
        with self.with_row(g, i):
            # Nine outgrow a row's first room.
            for _ in range(self.random.choice([1, 9])):
                self.put(f"{g}[{i}].append({self.digit()})")
            if self.chance(0.3):
                self.put(f"{g}[{i}].shrinkToFit()", "pass")
            if self.chance(0.3):
                self.put(f"{g}[{i}].clear()")

    # Past 50 numbers a printed row is cut to its ends. Printed at once, as few of these rows last.
    def long_row(self):
        g, row, item = self.grid(), self.new_name("long"), self.new_name("item")
        with self.block(f"if {g}.len() < {MOST_ROWS}"):
            self.put(f"{row} := [{self.digit()}]")
            with self.block(f"for {item} in 0 ..< 60", f"for {item} in range(60)"):
                self.put(f"{row}.append({item} * {self.digit()})")
            self.put(f"{g}.append({row})")
            self.put(f"print({g})")
            self.put(f"print({g}, aligned = true)", f"print_aligned({g})")

    # Rows given before the grid's type is known, then settled by a decimal, a grid, or nothing.
    def waiting_grid(self):
        w, n = self.new_name("w"), self.digit()
        decimal = self.chance(0.5)
        numbers = f"[{n}.0, 2.0]" if decimal else f"[{n}, 2]"
        self.put(*self.random.choice([(f"{w} := []",), (f"{w} := [[]]",), (f"{w} := [[{n}, 2]]", f"{w} = [{numbers}]")]))
        self.put(f"{w}.append([{n}, 2])", f"{w}.append({numbers})")
        self.put(f"{w}[0] = [{n}, 2]", f"{w}[0] = {numbers}")
        if self.chance(0.3):
            self.put(f"{w} = [[{n}, 2], []]", f"{w} = [{numbers}, []]")
        # Changed inside a row, which is no read: the grid waits on.
        number = f"{n}.0" if decimal else f"{n}"
        if self.chance(0.5):
            self.put(f"{w}[0][1] = {n}", f"{w}[0][1] = {number}")
            self.put(f"{w}[last].append({n})", f"{w}[-1].append({number})")
        if self.chance(0.3):
            self.put(f"{w}[0].clear()")
            self.put(f"{w}[0].append({n})", f"{w}[0].append({number})")
        if decimal:
            self.put(*self.random.choice([(f"{w}.append([0.5])",), (f"{w}[0][0] = 0.5",), (f"{w}[0].append(0.5)",)]))
        self.put(f"print({w})")
        # Left out, the grid is freed where it was last used.
        if not decimal and self.chance(0.6):
            self.put(f"{self.grid()} = {w}")

    # Lists named in every branch of an `if` before their type is known, settled by one of them, a line after the `if`,
    # or nothing. In Python the numbers are written as what they become.
    def waiting_branches(self):
        w, n = self.new_name("w"), self.digit()
        rows, settles = self.chance(0.4), self.random.choice(["decimal", "decimal", "whole", "narrow"])
        decimal, kinds = settles == "decimal", set()
        # A typed number the list is settled by; a u8's bytes lie closer than those of the i64s written before it.
        typed = {"decimal": f"{n}.5", "whole": "n", "narrow": self.new_name("narrow")}[settles]
        if settles == "narrow":
            self.put(f"{typed}: u8 = {n}", f"{typed} = {n}")

        def number(value):
            return f"{value}.0" if decimal else f"{value}"

        def put_list(start, values, end):
            self.put(f"{start}[{', '.join(values)}]{end}",
                     f"{start.replace(':=', '=')}[{', '.join(number(value) for value in values)}]{end}")

        def name_one():
            kind = self.random.choice(["empty", "written", "appended", "settled"])
            kinds.add(kind)
            if kind == "empty":
                self.put(f"{w} := []")
            elif kind == "written":
                put_list(f"{w} := [" if rows else f"{w} := ", [f"{n}", "2"], "]" if rows else "")
            elif kind == "appended":
                self.put(f"{w} := []")
                if rows:
                    put_list(f"{w}.append(", [f"{n}"], ")")
                    self.put(f"{w}[0].append(3)", f"{w}[0].append({number(3)})")
                else:
                    self.put(f"{w}.append({n})", f"{w}.append({number(n)})")
            else:
                self.put(f"{w} := [[{typed}]]" if rows else f"{w} := [{typed}]")

        self.name_in_branches(self.row(), name_one)
        # Python's numbers are decimals already, so a decimal list is always settled here at the latest.
        if decimal or self.chance(0.6):
            self.put(f"{w}.append([{typed}])" if rows else f"{w}.append({typed})")
        elif kinds == {"empty"}:
            self.put(f"{w}.append([1])" if rows else f"{w}.append(1)")
        self.put(f"print({w}, {w}.len())")
        if settles == "whole" and self.chance(0.6):
            self.put(f"{self.grid() if rows else self.row()} = {w}")

    def each_row(self):
        row, x = self.new_name("row"), self.new_name("x")
        with self.block(f"for {row} in {self.grid()}"):
            self.put(f"print({row}.len())")
            with self.block(f"for {x} in {row}"):
                self.put(f"if {x} == {self.digit()} then {self.random.choice(['break', 'continue', self.give()])}")
                self.put(f"print({x})")

    def change_each_row(self):
        row = self.new_name("row")
        with self.block(f"for {row} in mut {self.grid()}"):
            self.put(f"{row}.append({row}.len())")
            if self.chance(0.4):
                a = self.row()
                self.put(f"{row} = {a}.copy()", f"{row}[:] = {a}.copy()")

    def copy(self):
        g, h = self.random.sample("gh", 2)
        self.put(f"{g} = {h}.copy()", f"{g} = [list(row) for row in {h}]")

    def move(self):
        g, h = self.random.sample("gh", 2)
        self.put(f"{g} = {h}")
        self.put(f"{h} = [[{self.digit()}]]")

    def swap(self):
        self.put("g, h = h, g")

    # Rows of one grid or two, the same one when i is j, and a variable's list, traded where they lie.
    def swap_rows(self):
        g, h, a, n = self.grid(), self.grid(), self.row(), self.digit()
        i, j = self.digit() % 3, self.digit() % 3
        with self.with_row(g, i):
            kind = self.random.choice(["rows", "rows", "variable", "look", "beside", "replaced", "circle"])
            if kind == "variable":
                self.put(self.random.choice([f"{g}[{i}], {a} = {a}, {g}[{i}]", f"{a}, {g}[{i}] = {g}[{i}], {a}"]))
                self.put(f"{a}.append({n})")
                return
            with self.with_row(h, j + 1):
                if kind == "look" and (g, i) != (h, j):
                    row = self.new_name("row")
                    self.put(f"{row} := mut {g}[{i}]", "pass")
                    self.put(f"{row}, {h}[{j}] = {h}[{j}], {row}", f"{g}[{i}], {h}[{j}] = {h}[{j}], {g}[{i}]")
                elif kind == "beside":
                    k = self.new_name("k")
                    self.put(f"{k} := {j}")
                    # Python would take the new k on the left.
                    self.put(f"{k}, {h}[{k}], {a}, {h}[{k} + 1] = {a}.len(), {h}[{k} + 1], [{n}], {h}[{k}]",
                             f"{k}, {h}[{j}], {a}, {h}[{j + 1}] = len({a}), {h}[{j + 1}], [{n}], {h}[{j}]")
                    self.put(f"print({k})")
                elif kind == "circle" and (g, i) != (h, j + 1):
                    # The first two may be one row, as numbers end the same there; a variable between them may not.
                    k = self.new_name("k")
                    self.put(f"{k} := {j}")
                    places = [f"{g}[{i}]", f"{h}[{k}]", f"{h}[{k} + 1]"]
                    if (g, i) != (h, j):
                        places.append(a)
                        self.random.shuffle(places)
                    self.put(f"{', '.join(places)} = {', '.join(places[1:] + places[:1])}")
                    self.put(f"print({a})")
                elif kind == "replaced" and (g, i) != (h, j):
                    self.put(f"{g}[{i}], {h}[{j}] = [{n}, {n}], {a}")
                    self.put(f"{a} = [{n}]")
                elif (g, i) != (h, j):
                    self.put(f"{g}[{i}], {h}[{j}] = {h}[{j}], {g}[{i}]")
                else:
                    # Written alike it is told; a position only the running program knows is fine.
                    k = self.new_name("k")
                    self.put(f"{k} := {j}")
                    self.put(f"{g}[{i}], {h}[{k}] = {h}[{k}], {g}[{i}]")
                self.put(f"print({g})")

    def clear(self):
        self.put(f"{self.grid()}.clear()")

    def new(self):
        n = self.digit()
        self.put(f"{self.grid()} = {self.random.choice([f'[[{n}], [{n}, 2], []]', '[]', f'madeRows({n})'])}")

    def show(self):
        g, a = self.grid(), self.row()
        self.put(f"print({self.random.choice([g, g, a, f'{g}, {a}'])})")

    def show_aligned(self):
        g = self.grid()
        self.put(f"print({g}, aligned = true)", f"print_aligned({g})")

    def change_list(self):
        a, b = self.random.sample("ab", 2)
        self.put(self.random.choice([f"{a}.append({self.digit()})", f"{a}, {b} = {b}, {a}", f"{a} = {b}.copy()"]))

    def cell(self):
        g, i = self.grid(), self.digit() % 3
        with self.block(f"if {g}.len() > {i} and {g}[{i}].len() > 0"):
            self.put(f"{g}[{i}][0] += {self.digit()}")
            self.put(f"print({g}[{i}][last])", f"print({g}[{i}][-1])")

    def row_in_literal(self):
        a, t, n = self.row(), self.new_name("t"), self.digit()
        self.put(f"{t} := [{a}, [{n}]]")
        self.put(f"{a} = [{n}]")
        # Left out, the new grid is freed where it was made.
        if self.chance(0.6):
            self.put(f"{self.grid()} = {t}")

    # Given to a function that only looks: a grid, a row, a row's look and one that goes with the call.
    def pass_on(self):
        g, a, i, t = self.grid(), self.row(), self.digit() % 3, self.new_name("t")
        with self.with_row(g, i):
            self.put(f"{t} := {g}[{i}]")
            self.put(self.random.choice([
                f"print(total({g}[{i}]), totals({g}), {g})",
                f"print(total({t}), total({a}, total({t})))",
                f"print(totals({g}.copy()), totals([{a}.copy(), [{i}]]))",
                f"{a} = [total({t}), {i}]",
            ]))

    # Given to a function that changes it: a grid, a row, and a row's look.
    def give_to_change(self):
        g, a, i, n, t = self.grid(), self.row(), self.digit() % 3, self.digit(), self.new_name("t")
        with self.with_row(g, i):
            self.put(f"{t} := mut {g}[{i}]")
            self.put(self.random.choice([
                f"grow({t}, {n})",
                f"{t}.append(grow({a}, {n}))",
                f"print(grow({g}[{i}], {n}) + grow({a}, {i}), {t}[0])",
                f"{a}.append(grow({t}, {n}))",
            ]))
            self.put(f"print({t}, {g})")
            self.put(f"widen({g}, {n})")
            self.put(f"print({g}[0], {g}.len())")

    # A row given back by a call given its grid, or the row itself.
    def returned_row(self):
        g, h, i, n = self.grid(), self.grid(), self.digit() % 3, self.digit()
        a, b = self.random.sample("ab", 2)
        changes = [f"if {g}[{i}].len() > 0 then {g}[{i}][0] = {n}", f"if {a}.len() > 0 then {a}[0] += 1", f"{b}.append({n})",
                   f"{b} = [{n}]"]
        with self.block(f"if {g}.len() > {i} and {h}.len() > 0"):
            if self.chance(0.2):
                back = self.new_name("back")
                self.put(f"{back} := grown({g}[{i}], {n})")
                self.hold(b, back, changes)
                return
            # Another row changed, which only the running program can tell by where it lies.
            if self.chance(0.2):
                back, at, other = self.new_name("back"), self.new_name("at"), (i + 1) % 3
                with self.block(f"if {g}.len() > {other} and {g}[{other}].len() > 0"):
                    self.put(f"{at} := {other}")
                    self.put(f"{back} := {self.random.choice(['rowAt({}, {})', 'longer({0}[{1}], {0}[{1}])']).format(g, i)}")
                    self.hold(b, back, changes, [f"{g}[{at}][0] = {n}", f"{g}[{at}][0] += {back}.len()"])
                return
            calls = [f"rowAt({g}, {i})", f"longer({g}[{i}], {a})", f"longer(rowAt({g}, {i}), rowAt({h}, 0))",
                     f"firstLong({g}, {n % 4})", f"firstLong(longer({g}, {h}), {n % 4})",
                     f"firstLong(madeRows({n}), {n % 4})", f"rowAt(madeRows({n}), 1)", f"orMade(rowAt({g}, {i}), {n})",
                     f"turned({a}, {g}[{i}], {n % 4})", f"rowAt(turned({g}, {h}, 2), {i})",
                     f"early({g}[{i}], {n})"]
            if self.chance(0.2):
                self.put(self.random.choice([f"addAll({b}, {self.random.choice(calls)})",
                                             f"{a} = {self.random.choice(calls)}.copy()",
                                             f"{g}[{i}] = {self.random.choice(calls)}.copy()"]))
                return
            self.use_returned(b, calls, changes, numbers=True)

    # A whole grid given back: its rows may change in size too, as the look is at the places they lie.
    def returned_grid(self):
        g, h, a, n = self.grid(), self.grid(), self.row(), self.digit()
        calls = [f"longer({g}, {h})", f"turned({g}, {h}, {n % 4})", f"longer({g}, madeRows({n}))",
                 f"longer(longer({g}, {h}), [[{n}]])"]
        if self.chance(0.2):
            self.put(f"{g} = {calls[0]}.copy()", f"{g} = [list(row) for row in {calls[0]}]")
            return
        self.use_returned(a, calls, [f"if {g}.len() > 0 then {g}[0].append({n})", f"{a}.append({n})",
                                     f"if {h}.len() > 0 then {h}[0].clear()"])

    def read_literal(self):
        a, b = self.random.sample("ab", 2)
        self.put(f"print([{a}.copy(), {b}.copy()][1].len(), [[{self.digit()}], {a}.copy()][0])")

    def choose(self):
        g, a, i, n = self.grid(), self.row(), self.digit() % 3, self.digit()
        with self.with_row(g, i):
            self.look_at_choice(g, lambda: self.random.choice([f"{g}[{i}]", f"{g}[0]", a, f"[{n}, 1]"]))

    def keep_choice(self):
        g, n = self.grid(), self.digit()
        with self.block(f"if {g}.len() < {MOST_ROWS}"):
            self.move_choice(g, ["a", "b"], lambda: self.random.choice(["a", "b", f"[{n}, 1]"]),
                             (f"{g}.append(", ")"))

    def branch(self):
        self.branch_on(self.grid())

    def repeat(self):
        self.loop_while(self.grid())

    def leave(self):
        self.leave_on(self.grid())


# Structs holding lists: two ships, s and u, large ones; a list of them, fleet; a tuple holding a list, p; and two lists
# moved in and out of them, a and b. In Python a Ship is the prologue's class (random_programs.py).
class HolderMaker(Maker):
    GIVEN = ["a", "b", "s.points", "u.points"]
    KINDS = ["change_points", "change_points", "take_out", "take_out", "take_where", "take_where", "change_rows", "set_field", "set_field", "take_field", "take_field",
             "take_row_list", "look_at_field", "change_by_look", "pick_points", "change_picked_points", "pick_ship",
             "each_point", "new", "copy", "move", "swap", "swap_in_fleet", "swap_in_fleet", "show", "show",
             "read", "launch", "launch", "change_fleet", "replace_in_fleet", "look_at_fleet", "two_ships", "each_ship",
             "each_two_ships", "copy_fleet",
             "pass_on", "pass_on", "clear_fleet", "change_pair", "unpack_pair", "copy_pair", "fresh", "local", "choose",
             "keep_choice", "give_to_change", "give_to_change", "give_ship", "give_ship", "give_two_ships", "branch",
             "scrap_ship", "scrap_ship",
             "count_up", "repeat", "leave", "use_stack", "use_stack", "use_stacks",
             "waiting_stack", "waiting_stack", "given_back", "given_back", "given_back", "returned_ship",
             "returned_ship", "returned_ship", "returned_points", "returned_points", "returned_points", "returned_pair",
             "returned_stack", "drop", "drop", "drop_ships", "drop_ships", "drop_ships",
             "step", "step", "change_given", "change_given", "change_given", "change_given",
             "change_ship_given", "change_ship_given",
             "change_fleet_slice", "change_fleet_slice", "change_fleet_slice", "change_rows_slice", "change_rows_slice",
             "use_slice", "use_slice", "use_slice", "use_slice", "name_slice", "name_slice", "name_slice",
             "name_slice", "name_fleet_slice", "name_fleet_slice", "name_fleet_slice", "name_rows_slice",
             "name_rows_slice", "name_rows_slice", "compare", "compare", "compare", "compare", "compare", "compare",
             "order", "order", "order", "order", "order", "order"]

    def make(self):
        self.put_comparing_functions()
        with self.block("Stack[T] := struct", "if True:"):
            self.put("items: List[T] = []", "pass")
            self.put("push(mut self, x: T) := self.items.append(x)", "pass")
            self.put("size(self) := self.items.len()", "pass")
        with self.block("HasTrack := interface", "if True:"):
            self.put("track(self) -> look List[i64]", "pass")
        with self.block("HasDeck := interface", "if True:"):
            self.put("deck(mut self) -> mut List[i64]", "pass")
            self.put("hold(mut self, n: i64) -> mut slice List[i64]", "pass")
        with self.block("Ship := struct", "if True:"):
            for field_line in ["implements HasTrack, HasDeck", "id: i64", "points: List[i64]", "rows: List[List[i64]] = []",
                               "check rows.len() < 99"]:
                self.put(field_line, "pass")
            self.put("weight(self) -> i64 := weigh(self)", "pass")
            self.put("load(mut self, n: i64) -> i64 := refit(self, n)", "pass")
            self.put(self.first_line("track(self)", "track(self) -> look List[i64]") + " self.points", "pass")
            self.put(self.first_line("deck(mut self)", "deck(mut self) -> mut List[i64]") + " self.points", "pass")
            self.put(self.first_line("hold(mut self, n: i64)", "hold(mut self, n: i64) -> mut slice List[i64]")
                     + " partIn(self.points, n)", "pass")
            # Methods using up their own ship: changed, then a part of it given back, or itself handed on.
            with self.block(self.first_line("scrap(keep self, n: i64)", "scrap(keep self, n: i64) -> List[i64]"),
                            "if True:"):
                self.put("self.points.append(n + self.rows.len())", "pass")
                self.put("return self.points", "pass")
            self.put("dock(keep self, mut ships: List[Ship]) := ships.append(self)", "pass")
        self.put_looking_functions()
        with self.block("allPoints(ships: List[Ship]) -> i64 :=", "def allPoints(ships):"):
            self.put("added := 0")
            with self.block("for ship in ships"):
                self.put("added += total(ship.points) + totals(ship.rows)")
            self.put("return added")
        self.put_changing_functions()
        self.put_giving_functions()
        with self.block("crew(mut ships: List[Ship], n: i64) :=", "def crew(ships, n):"):
            with self.block("if n == 5"):
                self.put("ships.clear()")
            with self.block(f"if ships.len() < {MOST_ROWS}"):
                self.put("ships.append(Ship(n, [n]))")
            self.put("grow(ships[0].points, n)")
            self.put("widen(ships[last].rows, n)", "widen(ships[-1].rows, n)")
            self.put("ships[0], ships[last] = ships[last], ships[0]", "ships[0], ships[-1] = ships[-1], ships[0]")
            with self.block("for ship in mut ships"):
                self.put("ship.points.append(ship.id)")
        self.put_ship_functions()
        self.put_stack_functions()
        self.put_holder_giving_functions()
        self.put_returning_functions()
        self.put_holder_returning_functions()
        self.put_ordering_functions()
        self.put_holder_ordering_functions()
        self.put_asking_functions()
        self.put_keeping_functions()
        self.put_dropping_functions()
        self.put_ship_dropping_functions()
        self.put(self.may_say_nothing("fly(mut ship: Ship, step: mut Ship -> nothing)") + " step(ship)",
                 "def fly(ship, step): step(ship)")
        with self.block("f(n: i64) :=", "def f(n):"):
            self.put("a := [n, 2]")
            self.put("b := [3]")
            self.put("s := Ship(n, [4, 5])")
            self.put("u := Ship(2, [], [[6], []])")
            self.put("fleet: List[Ship] = []", "fleet = []")
            self.put("p := ([7], n)", "p = Pair([[7], n])")
            self.put("k: Stack[i64] = Stack()", "k = Stack()")
            self.put("stacks := [Stack([n]), Stack([1, 2])]")
            self.statements(16)
            self.put_end()
        self.put("print(f(1))", kept=True)
        return self.lines

    # Functions given a whole ship, or the tuple: looked at, changed, replaced, traded, its lists and itself moved out.
    def put_ship_functions(self):
        with self.block("weigh(ship: Ship) -> i64 :=", "def weigh(ship):"):
            self.put("return ship.id + total(ship.points) + totals(ship.rows)")
        with self.block("refit(mut ship: Ship, n: i64) -> i64 :=", "def refit(ship, n):"):
            self.put("ship.points.append(n)")
            with self.block("if n == 5"):
                self.put("ship = Ship(n, [n])", "ship.become(Ship(n, [n]))")
            with self.block("if n == 3"):
                self.put("own := ship", "own = ship.taken()")
                self.put("ship = Ship(own.points.len(), [n], [own.points.copy()])",
                         "ship.become(Ship(len(own.points), [n], [own.points.copy()]))")
            with self.block("if n == 7"):
                self.put("ship.rows = [ship.points, [n]]")
                self.put("ship.points = []")
            with self.block("if n == 4"):
                self.put("return refit(ship, n + 3)")
            self.put("ship.id += grow(ship.points, n)")
            self.put("return ship.points.len()")
        with self.block("trade(mut one: Ship, mut two: Ship, n: i64) :=", "def trade(one, two, n):"):
            with self.block("if n % 2 == 0"):
                self.put("one, two = two, one", "kept = one.taken(); one.become(two); two.become(kept)")
            self.put("one.points, two.points = two.points, one.points")
            self.put("refit(one, n)")
        with self.block("unload(mut to: Ship, ship: Ship) :=", "def unload(to, ship):"):
            with self.block("for point in ship.points"):
                self.put("to.points.append(point + ship.id)")
        with self.block("push(mut pair: (List[i64], i64), n: i64) -> i64 :=", "def push(pair, n):"):
            with self.block("if n == 5"):
                self.put("pair = ([n], n)", "pair[:] = [[n], n]")
            self.put("pair[0].append(pair[1])")
            self.put("pair[1] = n")
            self.put("return grow(pair[0], n)")
        with self.block("sumOf(pair: (List[i64], i64)) -> i64 :=", "def sumOf(pair):"):
            self.put("return total(pair[0], pair[1])")

    # A struct with a blank, looked at, changed, emptied and traded, for any type.
    def put_stack_functions(self):
        with self.block("pour[T](mut to: Stack[T], source: Stack[T]) :=", "def pour(to, source):"):
            with self.block("for x in source.items"):
                self.put("to.push(x)")
        with self.block("stack[T](mut to: Stack[T], x: T, n: i64) -> i64 :=", "def stack(to, x, n):"):
            with self.block("if n == 3"):
                self.put("to = Stack()", "to.become(Stack())")
            with self.block("if n == 5"):
                self.put("own := to", "own = to.taken()")
                self.put("to = Stack([x])",
                         "to.become(Stack([x]))")
            self.put("to.push(x)")
            self.put("return to.size()")

    # Functions giving back a ship, a tuple holding a list, a stack its other `return` types, and a fleet.
    def put_holder_giving_functions(self):
        with self.block("madeShip(n: i64) :=", "def madeShip(n):"):
            self.put("ship := Ship(n, made(n))")
            self.put("other := Ship(0, [n], [made(2)])")
            with self.block("for x in ship.points"):
                with self.block("if x == 4"):
                    self.put("return ship")
                with self.block("if x == 6"):
                    self.put("return Ship(x, [x], [[n]])")
            with self.block("if n == 7"):
                self.put("return other")
            self.put("ship.rows.append(other.points)")
            self.put("return ship", kept=True)
        with self.block("madePair(n: i64) :=", "def madePair(n):"):
            with self.block("if n == 3"):
                self.put("return ([1, 2], n)", "return Pair([[1, 2], n])")
            self.put("xs := made(n)")
            self.put("return (xs, n)", "return Pair([xs, n])", kept=True)
        with self.block("madeStack(n: i64) :=", "def madeStack(n):"):
            with self.block("if n <= 0"):
                self.put("return Stack()")
            self.put("pile := madeStack(n - 2)")
            self.put("pile.items.append(n)", kept=True)
            self.put("return pile", kept=True)
        with self.block("madeFleet(n: i64) -> List[Ship] :=", "def madeFleet(n):"):
            self.put("return [madeShip(n), madeShip(n + 1)]", kept=True)

    # Functions that give back a ship, a tuple or a stack they were given, a part of one, or maybe one of their own.
    def put_holder_returning_functions(self):
        self.put("lighter(one, two) := if one.id < two.id then one else two",
                 "def lighter(one, two): return one if one.id < two.id else two")
        with self.block(self.first_line("shipOr(ship: Ship, n: i64)", "shipOr(ship: Ship, n: i64) -> look Ship"),
                        "def shipOr(ship, n):"):
            with self.block("if ship.id > n"):
                self.put("return ship", kept=True)
            self.put("own := madeShip(n)")
            with self.block("if n % 3 == 0"):
                self.put("return Ship(n, [n])")
            with self.block("if n % 3 == 1"):
                # Either may be the lighter, so its own is handed over on some calls only.
                self.put("own.id = ship.id - (n % 2)")
                self.put("return lighter(own, ship)")
            self.put("own.points.append(n)")
            self.put("return own", kept=True)
        with self.block("earlyShip(ship: Ship, n: i64) :=", "def earlyShip(ship, n):"):
            with self.block("if n <= 0"):
                self.put("return Ship(n, [n])")
            with self.block("if n > 1"):
                self.put("mine := Ship(n, [n, n], [[n]])")
                self.put("return earlyShip(mine, n - 2)")
            self.put("return ship", kept=True)
        with self.block(self.first_line("refitted(mut ship: Ship, n: i64)",
                                        "refitted(mut ship: Ship, n: i64) -> look Ship"), "def refitted(ship, n):"):
            self.put("refit(ship, n)")
            self.put("return ship", kept=True)
        with self.block(self.first_line("found(ships: List[Ship], n: i64)",
                                        "found(ships: List[Ship], n: i64) -> look Ship"), "def found(ships, n):"):
            with self.block("for ship in ships"):
                with self.block("if ship.id == n"):
                    self.put("return ship")
            with self.block("if n % 2 == 0"):
                self.put("return Ship(n, [n])")
            self.put("return ships[0]", kept=True)
        self.put(self.first_line("pointsOf(ship)", "pointsOf(ship: Ship) -> look List[i64]") + " ship.points",
                 "def pointsOf(ship): return ship.points")
        with self.block(self.first_line("eitherPoints(ship: Ship, n: i64)",
                                        "eitherPoints(ship: Ship, n: i64) -> look List[i64]"),
                        "def eitherPoints(ship, n):"):
            self.put("own := madeShip(n)")
            with self.block("if n % 3 == 0"):
                self.put("return longer(own.points, ship.points)")
            self.put("return if n > 4 then own.points else ship.points",
                     "return own.points if n > 4 else ship.points", kept=True)
        with self.block(self.first_line("rowOf(ship: Ship, n: i64)", "rowOf(ship: Ship, n: i64) -> look List[i64]"),
                        "def rowOf(ship, n):"):
            with self.block("for row in ship.rows"):
                with self.block("if row.len() > n"):
                    self.put("return row")
            self.put("return ship.points", kept=True)
        self.put(self.first_line("longerPair(p, q)",
                                 "longerPair(p: (List[i64], i64), q: (List[i64], i64)) -> look (List[i64], i64)")
                 + " if p[0].len() > q[0].len() then p else q",
                 "def longerPair(p, q): return p if len(p[0]) > len(q[0]) else q")
        self.put(self.first_line("firstOf(p)", "firstOf(p: (List[i64], i64)) -> look List[i64]") + " p[0]",
                 "def firstOf(p): return p[0]")
        self.put(self.first_line("taller[T](one: Stack[T], two: Stack[T])",
                                 "taller[T](one: Stack[T], two: Stack[T]) -> look Stack[T]")
                 + " if one.size() > two.size() then one else two",
                 "def taller(one, two): return one if one.size() > two.size() else two")
        self.put(self.first_line("itemsOf(pile)", "itemsOf(pile: Stack[i64]) -> look List[i64]") + " pile.items",
                 "def itemsOf(pile): return pile.items")
        self.put(self.first_line("shipIn(mut ships: List[Ship], i: i64)",
                                 "shipIn(mut ships: List[Ship], i: i64) -> mut Ship") + " ships[i]",
                 "def shipIn(ships, i): return ships[i]")
        self.put(self.first_line("listIn(mut p: (List[i64], i64))", "listIn(mut p: (List[i64], i64)) -> mut List[i64]")
                 + " p[0]", "def listIn(p): return p[0]")
        self.put(self.first_line("pileIn[T](mut pile: Stack[T])", "pileIn[T](mut pile: Stack[T]) -> mut List[T]")
                 + " pile.items", "def pileIn(pile): return pile.items")
        with self.block(self.may_say_nothing("addToDeck(mut t: HasDeck, n: i64)"), "def addToDeck(t, n):"):
            self.put("t.deck().append(n)")
            with self.block("for x in mut t.hold(n)", "for i in range(len(t.hold(n)))"):
                self.put("x += 1", "t.hold(n)[i] += 1")

    # Asked for a look by an interface and by function types, given named and unnamed functions; one asking for a new
    # list changes it.
    def put_asking_functions(self):
        self.put("trackOf(t: HasTrack) := t.track()", "def trackOf(t): return t.track()")
        with self.block("longestTrack[T: HasTrack](ts: List[T], n: i64) -> look List[i64] :=",
                        "def longestTrack(ts, n):"):
            with self.block("for t in ts"):
                with self.block("if t.track().len() > n"):
                    self.put("return t.track()")
            self.put("return [n]", kept=True)
        self.put("apply(pick: (List[i64], i64) -> look List[i64], xs: List[i64], n: i64) := pick(xs, n)",
                 "def apply(pick, xs, n): return pick(xs, n)")
        self.put("onShip(pick: (Ship, i64) -> look List[i64], ship: Ship, n: i64) := pick(ship, n)",
                 "def onShip(pick, ship, n): return pick(ship, n)")
        with self.block("owned(pick: (List[i64], i64) -> List[i64], xs: List[i64], n: i64) :=", "def owned(pick, xs, n):"):
            self.put("own := pick(xs, n)")
            self.put("own.append(n)")
            self.put("return own", kept=True)

    # The same for whole ships, handed over, a part of one given back, or only looked at.
    def put_ship_dropping_functions(self):
        with self.block("keepShip(keep ship: Ship, n: i64) -> Ship :=", "def keepShip(ship, n):"):
            with self.block("if n % 3 == 0"):
                self.put("return Ship(n, [n], [[n]])")
            self.put("refit(ship, n)")
            self.put("print(ship)")
            self.put("return ship", kept=True)
        with self.block("keepPoints(keep ship: Ship, n: i64) -> List[i64] :=", "def keepPoints(ship, n):"):
            with self.block("if n % 4 == 1"):
                self.put("ship.points = [n]")
            self.put("return ship.points", kept=True)
        with self.block(self.may_say_nothing("handShip(keep ship: Ship, n: i64, act: (keep Ship, i64) -> nothing)"),
                        "def handShip(ship, n, act):"):
            with self.block("if n == 4"):
                self.put("return")
            self.put("act(ship, n)")
        with self.block(self.may_say_nothing("eachShip(ships: List[Ship], act: Ship -> nothing)"),
                        "def eachShip(ships, act):"):
            with self.block("for ship in ships"):
                self.put("act(ship)")
        self.put(self.may_say_nothing("tossShip(n: i64)") + " madeShip(n)", "def tossShip(n): return madeShip(n)")
        self.put(self.may_say_nothing("tossPoints(ship: Ship)") + " pointsOf(ship)",
                 "def tossPoints(ship): return pointsOf(ship)")

    def ship_looker(self):
        n = self.digit()
        return self.random.choice(["pointsOf", "tossPoints", "weigh", f"ship => shipOr(ship, {n})",
                                   "ship => ship.copy()", "ship => pointsOf(ship.copy())", "ship => print(ship)", f"ship => rowOf(ship, {n % 4})",
                                   f"ship => keepPoints(ship.copy(), {n})", "ship => ship.track()"])

    def ship_keeper(self):
        return self.random.choice(["keepShip", "keepPoints", "shipOr", "rowOf", "(ship, m) => keepShip(ship, m)",
                                   "(ship, m) => keepPoints(ship, m)", "(ship, m) => tossPoints(ship)"])

    def drop(self):
        self.drop_answers(*self.random.sample(["a", "b", "s.points", "u.points"], 2))

    def use_slice(self):
        self.use_numbers_slice(*self.random.sample(["a", "b", "s.points", "u.points"], 2))

    def name_slice(self):
        self.use_named_slice(*self.random.sample(["a", "b", "s.points", "u.points"], 2))

    # Ships' lists, and ships, tuples and stacks holding lists, alone or in lists of their own.
    def compare(self):
        (s, u), n, a, i = self.random.sample("su", 2), self.digit(), self.row(), self.digit() % 3
        kind = self.random.randrange(8)
        ships = [u, f"madeShip({n})", f"Ship({n}, [{n}])", f"Ship({n}, {a}.copy(), [[{n}]])"]
        if kind == 0:
            self.compare_numbers(*self.random.sample(["a", "b", "s.points", "u.points"], 2))
        elif kind == 1:
            self.compare_rows(f"{s}.rows", f"{u}.rows")
        elif kind == 2:
            self.compare_values(a, [s, s, f"madeShip({n})"], ships)
        elif kind == 3:
            with self.in_fleet(i):
                self.compare_values(a, [f"fleet[{i}]"], ships, loops=False)
        elif kind == 4:
            self.compare_fleet(a, s, n)
        elif kind == 5:
            self.compare_values(a, ["p", "p", f"madePair({n})", self.without_names("p")],
                                [f"madePair({n})", self.without_names("p"), self.without_names(f"madePair({n})"), (f"([{n}], n)", f"Pair([[{n}], n])"),
                                 (f"([7], {n})", f"Pair([[7], {n}])"), (f"({a}.copy(), 2)", f"Pair([{a}.copy(), 2])")])
        elif kind == 6:
            self.compare_values(a, ["k", "k", f"madeStack({n})"],
                                [f"madeStack({n})", f"Stack([{n}])", f"Stack({a}.copy())",
                                 ("Stack[i64]()", "Stack()")])
        else:
            self.compare_values(a, ["stacks"], ["[k.copy()]", f"[Stack([{n}]), Stack([1, 2])]", "[]",
                                                f"[madeStack({n}), k.copy()]"])

    # The fleet is often empty, so half the times it takes ships first.
    def compare_fleet(self, a, s, n):
        loops, others = True, [f"madeFleet({n})", f"[{s}.copy()]", f"[Ship({n}, [{n}])]", "[]"]
        places = ["fleet", "fleet", f"madeFleet({n})"]
        if self.chance(0.5):
            loops, count = False, self.random.choice([1, 2])
            self.fill_up("fleet", count, self.new_ship)
            places += [self.slice_of("fleet", 0, count)] * 2
        self.compare_values(a, places, others, loops)

    # The tuple's, and a `<` for ships, which has no `<=`: that one would warn, as `==` asks more than it.
    def put_holder_ordering_functions(self):
        self.put("pairsFit(p: (List[i64], i64), q: (List[i64], i64)) -> bool := fits(p[0], q[0])",
                 "def pairsFit(p, q): return fits(p[0], q[0])")
        self.put("raisedPair(p: (List[i64], i64), n: i64) := (raised(p[0], n), p[1] + n)",
                 "def raisedPair(p, n): return Pair([raised(p[0], n), p[1] + n])")
        self.put("(ship: Ship) < (other: Ship) := total(ship.points) < total(other.points)", "pass")
        with self.block("raisedFleet(ships: List[Ship], n: i64) -> List[Ship] :=", "def raisedFleet(ships, n):"):
            self.put("more: List[Ship] = []", "more = []")
            with self.block("for ship in ships"):
                self.put("more.append(Ship(ship.id, [total(ship.points), n]))")
            self.put("return more", kept=True)

    # The same as `compare`, but for stacks, which have no `<`.
    def order(self):
        (s, u), n, a = self.random.sample("su", 2), self.digit(), self.row()
        kind = self.random.randrange(5)
        if kind == 0:
            self.order_numbers(*self.random.sample(["a", "b", "s.points", "u.points"], 2))
        elif kind == 1:
            self.order_rows(f"{s}.rows", f"{u}.rows")
        elif kind == 2:
            self.order_values(a, ["p", "p", f"madePair({n})"], ["p", f"madePair({n})", f"longerPair(p, madePair({n}))",
                                                                (f"([{n}], {n})", f"Pair([[{n}], {n}])")],
                              "pairsFit", "raisedPair", tuples=False)
        else:
            self.order_fleet(a, s, n)

    # The fleet is often empty, so it takes a ship first.
    def order_fleet(self, a, s, n):
        self.fill_up("fleet", 1, self.new_ship)
        places = ["fleet", "fleet", f"madeFleet({n})", self.slice_of("fleet", 0, 1)]
        self.order_values(a, places, [f"madeFleet({n})", f"[{s}.copy()]", "fleet"], "fits", "raisedFleet", loops=False,
                          signs=("<", ">"))

    # A ship's lists, or the ship itself, changed through a function given.
    def step(self):
        if self.chance(0.5):
            self.step_lists(*self.random.sample(["a", "b", "s.points", "u.points"], 2))
            return
        s, n = self.ship(), self.digit()
        self.put(f"fly({s}, " + self.random.choice([self.ship_looker(), f"ship => refit(ship, {n})",
                                                     f"ship => ship.points.append({n})", f"ship => ship.load({n})"]) + ")")
        self.put(f"print({s})")

    def change_given(self):
        self.change_given_lists(*self.random.sample(["a", "b", "s.points", "u.points"], 2))

    # A ship, or a list inside a ship, a tuple or a stack, changed where a function, a method or an interface gave it.
    def change_ship_given(self):
        s, n, m, i = self.ship(), self.digit(), self.digit(), self.digit() % 3
        kind = self.random.randrange(3)
        if kind == 0:
            self.put(*self.random.choice([
                (f"listIn(p).append({n})",), (f"listIn(p) = [{n}, {m}]", f"listIn(p)[:] = [{n}, {m}]"),
                (f"pileIn(k).append({n})",), (f"pileIn(k) = [{n}]", f"pileIn(k)[:] = [{n}]")]))
            self.put("print(p, k)")
            return
        if kind == 1:
            self.put(*self.random.choice([
                (f"{s}.deck().append({n})",), (f"{s}.deck() = [{n}, {m}]", f"{s}.deck()[:] = [{n}, {m}]"),
                (f"{s}.hold({n}) = {m}", f"fill({s}.hold({n}), {m})"), (f"addToDeck({s}, {n})",)]))
            self.put(f"print({s})")
            return
        with self.in_fleet(i):
            call = f"{self.random.choice(['shipIn', 'shipIn', 'itemIn'])}(fleet, {i})"
            change = self.random.randrange(5)
            if change == 0:
                self.put(f"{call}.points.append({n})")
            elif change == 1:
                self.put(f"{call}.id = {n}")
            elif change == 2:
                self.put(f"{call} = Ship({n}, [{m}])", f"{call}.become(Ship({n}, [{m}]))")
            elif change == 3:
                self.put(f"addToDeck({call}, {n})")
            else:
                kept = self.new_name("kept")
                self.put(f"{kept} := mut {call}")
                self.put(f"{kept}.points.append({n})")
                self.put(f"{kept}.rows = [{kept}.points.copy()]")
                self.put(f"print({kept})")
            self.put("print(fleet)")

    def drop_ships(self):
        s, n, i = self.ship(), self.digit(), self.digit() % 3
        kind = self.random.randrange(7)
        if kind == 0:
            self.put(f"visit({s}, {self.ship_looker()})")
        elif kind == 1:
            self.put(f"eachShip({self.random.choice(['fleet', f'madeFleet({n})'])}, {self.ship_looker()})")
        elif kind == 2:
            self.put(f"visit({n}, {self.random.choice(['madeShip', 'madePair', 'madeStack', 'tossShip', 'madeFleet', 'm => madeShip(m + n)'])})")
        elif kind == 3:
            self.put(f"handShip({self.random.choice([f'{s}.copy()', f'madeShip({n})'])}, {n}, {self.ship_keeper()})")
        elif kind == 4:
            self.put(f"handShip({s}, {n}, {self.ship_keeper()})")
            self.put(f"{s} = Ship({n}, [{n}])", kept=True)
        elif kind == 5:
            with self.in_fleet(i):
                self.put(self.random.choice([f"visit(fleet[{i}], {self.ship_looker()})", f"tossPoints(fleet[{i}])",
                                             f"handShip(fleet[{i}].copy(), {n}, {self.ship_keeper()})"]))
        else:
            self.put(self.random.choice([f"tossShip({n})", f"tossPoints({s})", "visit(p, firstOf)",
                                         f"visit(k, pile => taller(pile, Stack([{n}])))", "visit(k, itemsOf)",
                                         f"visit(p, q => longerPair(q, madePair({n})))",
                                         f"visit({s}, ship => visit(ship.points, {self.looker()}))"]))

    # The fleet is often empty, so half the statements do without it: its lines are left out.
    @contextlib.contextmanager
    def with_fleet_or_not(self, i):
        if self.chance(0.5):
            with self.in_fleet(i):
                yield lambda lines: lines
        else:
            yield lambda lines: [line for line in lines if "fleet" not in line]

    # A look at a whole ship lets its lists change in size, and be replaced.
    def returned_ship(self):
        (s, u), i, n = self.random.sample("su", 2), self.digit() % 3, self.digit()
        changes = [f"{s}.id = {n}", f"{s}.points.append({n})", f"{s}.points = [{n}]", f"{u}.rows = [[{n}]]",
                   f"fleet[{i}].points.append({n})", f"fleet[{i}].id = {n}", f"fleet[{i}].rows = []", f"k.push({n})"]
        with self.with_fleet_or_not(i) as usable:
            if self.chance(0.2):
                back = self.new_name("back")
                self.put(f"{back} := refitted({self.random.choice(usable([s, f'fleet[{i}]']))}, {n})")
                self.hold(self.row(), back, usable(changes))
                return
            calls = [f"lighter({s}, {u})", f"lighter({s}, fleet[{i}])", f"shipOr({s}, {n})", f"shipOr(fleet[{i}], {n})",
                     f"found(fleet, {n})", f"lighter(found(fleet, {n}), {u})", f"lighter(madeShip({n}), {s})",
                     f"found(madeFleet({n}), {n})", f"rowAt(fleet, {i})", f"turned({s}, {u}, {n % 4})",
                     f"shipOr({s}, 7)", f"earlyShip({s}, {n})", f"earlyShip({s}, 3)", f"earlyShip(fleet[{i}], {n % 2})"]
            if self.chance(0.2):
                kept = self.random.choice(usable([s, f"fleet[{i}]"]))
                self.put(f"{kept} = {self.random.choice(usable(calls))}.copy()")
                return
            self.use_returned(self.row(), usable(calls), usable(changes))

    # A look at a list inside lets the rest of the ship change, and the list's elements.
    def returned_points(self):
        (s, u), i, n = self.random.sample("su", 2), self.digit() % 3, self.digit()
        a, b = self.random.sample("ab", 2)
        with self.with_fleet_or_not(i) as usable:
            calls = usable([f"pointsOf({s})", f"{s}.track()", f"longer({s}.points, {u}.points)",
                            f"eitherPoints({s}, {n})",
                            f"rowOf({s}, {n % 4})", f"pointsOf(found(fleet, {n}))", f"pointsOf(lighter({s}, {u}))",
                            f"lighter({s}, {u}).points", f"longer({a}, fleet[{i}].points)",
                            f"longer(firstOf(p), {a})", f"pointsOf(madeShip({n}))",
                            f"longer(itemsOf(k), pointsOf({s}))", f"orMade(fleet[{i}].track(), {n})",
                            f"trackOf({s})", f"trackOf(fleet[{i}])", f"longestTrack(fleet, {n % 4})",
                            f"apply(orMade, {a}, {n})", f"apply((xs, m) => xs, {a}, {n})",
                            f"apply((xs, m) => [m, xs.len()], {s}.points, {n})", f"onShip(rowOf, {u}, {n % 4})",
                            f"longer(madeRows({n})[1], {a})", f"rowOf(madeFleet({n})[1], {n % 4})",
                            f"pointsOf(lighter(madeFleet({n})[0], {s}))", f"onShip(eitherPoints, {s}, {n})", f"onShip((ship, m) => ship.points, fleet[{i}], {n})"])
            if self.chance(0.2):
                self.put(self.random.choice([f"addAll({b}, {self.random.choice(calls)})",
                                             f"{s}.points = {self.random.choice(calls)}.copy()"]))
                return
            self.use_returned(b, calls, usable([
                f"{s}.id = {n}", f"fleet[{i}].id = {n}", f"if {s}.points.len() > 0 then {s}.points[0] = {n}", f"p[1] = {n}",
                f"if {a}.len() > 0 then {a}[0] += 1", f"{b}.append({n})", f"stacks = [Stack([{n}])]"]), numbers=True)

    def returned_pair(self):
        n = self.digit()
        calls = [f"longerPair(p, madePair({n}))", f"longerPair(madePair({n}), p)", f"turned(p, madePair({n}), {n % 4})",
                 *(self.without_names(pair) for pair in ["p", f"madePair({n})", f"longerPair(p, madePair({n}))"])]
        self.use_returned(self.row(), calls, [f"p[1] = {n}", f"p[0].append({n})", f"p[0] = [{n}]"])

    # `p.values()`: no name to drop here, but looked at, handed on and freed as with some (docs/design/tuples.md).
    @staticmethod
    def without_names(pair):
        return f"{pair}.values()", in_python(pair)

    def returned_stack(self):
        n = self.digit()
        with self.block("if stacks.len() > 0"):
            calls = [f"taller(k, madeStack({n}))", "taller(k, stacks[0])", f"taller(Stack([{n}, 1]), stacks[0])",
                     "rowAt(stacks, 0)"]
            self.use_returned(self.row(), calls, [f"k.push({n})", f"k.items = [{n}]", f"stacks[0].push({n})"])

    def given_back(self):
        n, s, a, name = self.digit(), self.ship(), self.row(), self.new_name("given")
        self.put(self.random.choice([
            f"{s} = madeShip({n})",
            f"{s}.points = madeShip({n}).points",
            f"print(madeShip({n}), madeShip({n}).points, madeShip({n}).rows.len())",
            f"{a} = madePair({n})[0]",
            f"{a}, _ = madePair({n})",
            f"p = madePair({n})",
            f"fleet.append(madeShip({n}))",
            f"fleet = madeFleet({n})",
            f"k = madeStack({n})",
            f"stacks.append(madeStack({n}))",
            f"print(madeStack({n}).size(), madeStack({n}), madePair({n}))",
            f"{a} = madeStack({n}).items",
            f"{a} = owned((xs, m) => [m, xs.len()], {a}, {n})",
            f"{s}.points = owned((xs, m) => xs.copy(), {s}.points, {n})",
            f"print(owned((xs, m) => [m], {a}, {n}), {a})",
        ]))
        if self.chance(0.3):
            self.put(f"{name} := madeShip({n})")
            self.put(f"{name}.points.append({n})")
            self.put(f"print({name})")

    def use_stack(self):
        n, a = self.digit(), self.row()
        choice = self.random.randrange(8)
        if choice == 0:
            self.put(f"k = Stack({a})")
            self.put(f"{a} = [{n}]")
        elif choice == 1:
            self.put(f"{a} = k.items")
            self.put(f"k.items = [{n}]" if self.chance(0.5) else "k = Stack()")
        elif choice == 2:
            t = self.new_name("t")
            self.put(f"{t} := k.copy()")
            self.put(f"{t}.push({n})")
            self.put(f"print({t}, k.size())")
        elif choice == 3:
            self.put(f"print(stack(k, {n}, {self.digit()}), k)")
        elif choice == 4:
            self.put(f"pour(k, Stack([{n}, 1]))" if self.chance(0.5) else f"pour(k, Stack({a}.copy()))")
            self.put("k.items.shrinkToFit()", "pass")
        elif choice == 5:
            self.put(f"print(Stack({a}.copy()).size(), Stack([{n}]).items, k)")
        elif choice == 6:
            with self.block(f"if k.items.len() > {self.digit()}"):
                self.put("k = Stack([])" if self.chance(0.5) else f"k = Stack([{n}])")
        else:
            self.put(f"k.push({n})")
            self.put(f"{self.ship()}.points = k.items.copy()")

    # One made before anything says what it holds, used while it waits, then settled in some way.
    def waiting_stack(self):
        n = self.digit()
        w = self.new_name("w")
        if self.chance(0.3):
            with self.block(f"if {n} > {self.digit()}"):
                self.put(f"{w} := Stack()")
                self.use_waiting(w)
            with self.block("else"):
                self.put(f"{w} := " + self.random.choice(["Stack()", "Stack([])", f"Stack([{n}])"]))
        elif self.chance(0.3):
            empty = self.new_name("e")
            self.put(f"{empty} := []")
            self.put(f"{w} := Stack({empty})")
            self.put(f"{empty} = [{n}]")
            self.put(f"print({empty})")
        else:
            self.put(f"{w} := " + self.random.choice(["Stack()", "Stack([])"]))
        self.use_waiting(w)
        settling = self.random.choice([
            f"{w}.push({n})",
            f"{w}.items.append({n})",
            f"{w}.items = [{n}, 1]",
            f"{w} = Stack([{n}])",
            f"pour({w}, k)",
            f"pour(k, {w})",
            f"print(stack({w}, {n}, {self.digit()}))",
            f"k = {w}.copy()",
        ])
        if self.chance(0.4):
            with self.block(f"while {w}.size() < {self.digit() % 4}"):
                self.put(f"{w}.push({n})")
        self.put(settling)
        self.put(f"print({w}, {w}.size())")
        if self.chance(0.3):
            self.put(f"stacks[0] = {w}" if self.chance(0.5) else f"k = {w}")

    def use_waiting(self, w):
        use = self.random.randrange(5)
        if use == 0:
            self.put(f"print({w}.size(), {w}.items.len(), {w})")
        elif use == 1:
            self.put(f"{w}.items.reserve({self.digit()})", "pass")
        elif use == 2:
            self.put(f"{w}.items.clear()")

    # Stacks held by a list: added, changed, traded, and looped over.
    def use_stacks(self):
        n, i = self.digit(), self.digit() % 3
        with self.block(f"if stacks.len() < {MOST_ROWS}"):
            self.put(self.random.choice(["stacks.append(k.copy())", "stacks.append(Stack())", f"stacks.append(Stack([{n}]))"]))
        with self.block(f"if stacks.len() > {i}"):
            self.put(self.random.choice([
                f"stacks[{i}].push({n})",
                f"stacks[{i}] = Stack()",
                f"print(stack(stacks[{i}], {n}, {self.digit()}))",
                f"pour(k, stacks[{i}])",
                f"k = stacks[{i}].copy()",
                f"stacks[0], stacks[1] = stacks[1], stacks[0]",
            ]))
        if self.chance(0.3):
            with self.block("for one in mut stacks"):
                self.put(f"one.push({n})")
        if self.chance(0.4):
            self.put("print(stacks)")

    def ship(self):
        return self.random.choice("su")

    def row(self):
        return self.random.choice("ab")

    def in_fleet(self, i):
        return self.block(f"if fleet.len() > {i}")

    # From a ship's list, or a whole ship out of the fleet, its lists going with it.
    def take_out(self):
        i, n, taken = self.digit() % 3, self.digit(), self.new_name("taken")
        if self.chance(0.5):
            self.take_numbers_out(f"{self.ship()}.points", self.row())
            return
        with self.in_fleet(i):
            if self.chance(0.3):
                self.put(self.taken("fleet", i))
                return
            self.put(f"{taken} := {self.taken('fleet', self.random.choice([i, 'last']))}")
            self.put(f"{taken}.points.append({n})")
            self.put(f"print({taken}.id, {taken}.points, fleet.len())")
            if self.chance(0.5):
                self.put(f"fleet.append({taken})")

    # Ships moved out by their number or their points, their lists going with them.
    def take_where(self):
        n, gone = self.digit(), self.new_name("gone")
        if self.chance(0.4):
            self.take_numbers_where(f"{self.ship()}.points", self.row())
            return
        taken = f"fleet.removeWhere(s => {self.random.choice([f's.id > {n}', f's.points.len() > {n % 4}', f's.id % 2 == {n % 2}'])})"
        if self.chance(0.3):
            self.put(taken)
            return
        self.put(f"{gone} := {taken}")
        with self.block(f"if {gone}.len() > 0"):
            self.put(f"{gone}[0].points.append({n})")
            self.put(f"print({gone}.len(), {gone}[0].id, {gone}[0].points, fleet.len())")
            if self.chance(0.5):
                self.put(f"fleet.append({gone}.remove(0))")

    def change_points(self):
        s, n = self.ship(), self.digit()
        for _ in range(self.random.choice([1, 1, 9])):
            self.put(f"{s}.points.append({n})")
        if self.chance(0.4):
            self.put(f"{s}.points[0] += {n}")
        if self.chance(0.2):
            self.put(f"{s}.points.shrinkToFit()", "pass")
        if self.chance(0.2):
            self.put(f"{s}.points.clear()")
        if self.chance(0.4):
            self.put(f"{s}.id = {n}")

    def change_rows(self):
        s, a, n = self.ship(), self.row(), self.digit()
        with self.block(f"if {s}.rows.len() < {MOST_ROWS}"):
            self.put(f"{s}.rows.append({self.random.choice([f'[{n}]', f'{a}.copy()', f'{s}.points.copy()'])})")
            self.put(f"{s}.rows[0].append({n})")

    def set_field(self):
        s, a, n = self.ship(), self.row(), self.digit()
        self.put(self.random.choice([f"{s}.points = {a}.copy()", f"{s}.points = [{n}]", f"{s}.points = []",
                                     f"{s}.points = made({n})", f"{s}.rows = madeRows({n})",
                                     f"{s}.points = {s}.points.copy()", f"{s}.rows = [{a}.copy(), []]"]))
        if self.chance(0.5):
            self.put(f"{s}.points = {a}")
            self.put(f"{a} = [{n}]")

    # The other fields are used while one is empty, and the ship once it is whole again, or never.
    def take_field(self):
        s, a, n = self.ship(), self.row(), self.digit()
        if self.chance(0.5):
            self.put(f"{a} = {s}.points")
            if self.chance(0.5):
                self.put(f"print({s}.id, {s}.rows)")
            self.put(f"{s}.points = [{n}]")
            return
        t, kept = self.new_name("t"), self.new_name("kept")
        self.put(f"{t} := {s}.copy()")
        self.put(f"{kept} := [[{n}]]")
        with self.block(f"if {t}.id < {n}"):
            self.put(f"{kept}.append({t}.points)")
            self.put(f"print({t}.id)")
        self.put(f"print({kept}, {t}.rows)")

    def take_row_list(self):
        s, t = self.ship(), self.new_name("t")
        self.put(f"{t} := [[{self.digit()}]]")
        self.put(f"{t} = {s}.rows")
        self.put(f"{s}.rows = []")
        self.put(f"print({t})")

    def look_at_field(self):
        s, points = self.ship(), self.new_name("points")
        changes = self.chance(0.5)
        self.put(f"{points} := {'mut ' if changes else ''}{s}.points")
        self.put(f"print({points}, {points}.len())")
        if changes:
            self.put(f"{s}.points.append({self.digit()})")
            self.put(f"print({points})")

    def change_by_look(self):
        s, n, points = self.ship(), self.digit(), self.new_name("points")
        self.name_live(points, f"{s}.points")
        self.put(f"{points}.append({n})")
        if self.chance(0.4):
            self.put(f"{points} = [{n}, {n}]", f"{points}[:] = [{n}, {n}]")
        self.put(f"print({points}[last])", f"print({points}[-1])")

    # After the `if` the list is read only, as a branch may have one of its own.
    def pick_points(self):
        a, n, points = self.row(), self.digit(), self.new_name("points")
        self.name_picked(self.row(), points, lambda: self.random.choice([
            "s.points", "u.points", "p[0]", f"{a}.copy()", f"Ship({n}, [{n}, 1]).points",
            f"[Ship({n}, {a}.copy())][0].points"]))
        self.put(f"print({points}, {points}.len())")
        if self.chance(0.3):
            self.leave_on(points)
        self.put(f"print({points})")

    # A Ship has a check, so each change also checks the ship picked.
    def change_picked_points(self):
        i, n, points = self.digit() % 3, self.digit(), self.new_name("points")
        with self.in_fleet(i):
            self.name_picked(self.row(), points, lambda: "mut " + self.random.choice([
                "s.points", "u.points", "p[0]", f"fleet[{i}].points"]))
            self.put(f"{points}.append({n})")
            if self.chance(0.4):
                self.put(f"{points} = [{n}, {n}]", f"{points}[:] = [{n}, {n}]")
            self.put(f"{points}[0] += {n}")
            self.put(f"print({points})")

    # A whole ship, and a list inside it picked again.
    def pick_ship(self):
        i, n, a = self.digit() % 3, self.digit(), self.row()
        seen, points = self.new_name("seen"), self.new_name("points")
        with self.in_fleet(i):
            self.name_picked("fleet", seen, lambda: self.random.choice([
                f"fleet[{i}]", "fleet[0]", "s.copy()", f"Ship({n}, {a}.copy())"]))
            self.put(f"print({seen})")
            # A ship neither side picks may change, which only the running program tells by its position.
            if self.chance(0.5):
                other, at = 3 - i if i > 0 else 1, self.new_name("at")
                with self.in_fleet(other):
                    self.put(f"{at} := {other}")
                    self.put(f"fleet[{at}].points.append({n})")
                    self.put(f"fleet[{at}].id += {seen}.points.len()")
                self.put(f"print({seen})")
            if self.chance(0.6):
                self.name_picked(a, points, lambda: self.random.choice([f"{seen}.points", "u.points", f"[{n}]"]))
                self.put(f"print({points})")

    def choose(self):
        a, n = self.row(), self.digit()
        self.look_at_choice(a, lambda: self.random.choice([
            "s.points", "u.points", "p[0]", a, f"[{n}, 1]", f"Ship({n}, [{n}, 1]).points"]))

    # Moved out of a ship or a list, into a ship.
    def keep_choice(self):
        a, n, s = self.row(), self.digit(), self.ship()
        other = "u" if s == "s" else "s"
        self.move_choice(a, [a, f"{other}.points"], lambda: self.random.choice([a, f"{other}.points", f"[{n}, 1]"]),
                         (f"{s}.points = ", ""))

    def each_point(self):
        point = self.new_name("point")
        with self.block(f"for {point} in {self.ship()}.points"):
            self.put(f"if {point} == {self.digit()} then {self.random.choice(['break', 'continue', self.give()])}")
            self.put(f"print({point})")

    def new(self):
        n, a = self.digit(), self.row()
        self.put(f"{self.ship()} = {self.random.choice([f'Ship({n}, [{n}])', f'Ship({n}, {a}.copy(), [[{n}], {a}.copy()])'])}")

    def copy(self):
        s, u = self.random.sample("su", 2)
        self.put(f"{s} = {u}.copy()")

    def move(self):
        s, u = self.random.sample("su", 2)
        self.put(f"{s} = {u}")
        self.put(f"{u} = Ship({self.digit()}, [{self.digit()}])")

    def swap(self):
        self.put("s, u = u, s")

    # Ships, and their fields, traded with one another, a variable's and a list.
    def swap_in_fleet(self):
        s, a, i, j = self.ship(), self.row(), self.digit() % 3, self.digit() % 2
        with self.in_fleet(i + j):
            trade = self.random.choice([(f"fleet[{i}]", s), (f"fleet[{i}].points", a),
                                        (f"fleet[{i}].points", f"{s}.points"), (f"fleet[{i}].rows", f"{s}.rows"),
                                        (f"{s}.points", a)])
            if j == 1 and self.chance(0.5):
                trade = self.random.choice([(f"fleet[{i}]", f"fleet[{i + 1}]"),
                                            (f"fleet[{i}].points", f"fleet[{i + 1}].points")])
            if self.chance(0.3):
                trade = self.random.choice([(f"fleet[{i}]", "s", "u"), (f"fleet[{i}].points", a, f"{s}.points")])
            places = self.random.sample(trade, len(trade))
            self.put(f"{', '.join(places)} = {', '.join(places[1:] + places[:1])}")
            self.put(f"print(fleet, {s}, {a})")

    def show(self):
        self.put(f"print({self.random.choice(['s', 'u', 'fleet', 'p', 's, u', 'a, b', 's.points', 'u.rows'])})")

    def read(self):
        s = self.ship()
        with self.block(f"if {s}.points.len() > 0"):
            self.put(f"print({s}.points[last], {s}.id + {s}.points[0])", f"print({s}.points[-1], {s}.id + {s}.points[0])")

    def launch(self):
        s, n, a = self.ship(), self.digit(), self.row()
        with self.block(f"if fleet.len() < {MOST_ROWS}"):
            if self.chance(0.5):
                self.put(f"fleet.append({s})")
                self.put(f"{s} = Ship({n}, [{n}])")
            else:
                self.put(f"fleet.append({self.random.choice([f'{s}.copy()', f'Ship({n}, {a}.copy())'])})")

    def change_fleet(self):
        i, n = self.digit() % 3, self.digit()
        with self.in_fleet(i):
            self.put(f"fleet[{i}].points.append({n})")
            self.put(f"fleet[{i}].points[0] += {n}")
            if self.chance(0.5):
                self.put(f"fleet[{i}].rows = [[{n}], fleet[{i}].points.copy()]")
                self.put(f"fleet[{i}].rows[1].append({n})")
            if self.chance(0.4):
                self.put(f"fleet[{i}].id = {n}")

    def change_fleet_slice(self):
        self.change_slice("fleet", self.new_ship, self.grow_ship)

    def name_fleet_slice(self):
        self.name_elements("fleet", "List[Ship]", self.new_ship, self.grow_ship)

    def grow_ship(self, ship):
        return f"{ship}.points.append({self.digit()})"

    def new_ship(self):
        n, s = self.digit(), self.ship()
        return self.random.choice([f"Ship({n}, [{n}])", f"Ship({n}, {self.row()}.copy(), [[{n}]])", f"{s}.copy()"])

    # A ship's own rows, and the other's.
    def change_rows_slice(self):
        s, u = self.random.sample("su", 2)
        self.change_slice(f"{s}.rows", self.new_row, self.grow_row, f"{u}.rows")

    def name_rows_slice(self):
        s, u = self.random.sample("su", 2)
        self.name_elements(f"{s}.rows", "List[List[i64]]", self.new_row, self.grow_row, f"{u}.rows")

    def replace_in_fleet(self):
        s, i, n, a = self.ship(), self.digit() % 3, self.digit(), self.row()
        with self.in_fleet(i):
            self.put(self.random.choice([f"fleet[{i}] = Ship({n}, {a}.copy())", f"fleet[0] = fleet[{i}].copy()",
                                         f"fleet[{i}].points = {s}.points.copy()", f"{s} = fleet[{i}].copy()"]))

    def look_at_fleet(self):
        i, n, seen = self.digit() % 3, self.digit(), self.new_name("seen")
        with self.in_fleet(i):
            if self.chance(0.5):
                self.name_look(seen, f"fleet[{i}]", "Ship")
                self.put(f"print({seen}.points, {seen})")
                return
            self.put(f"{seen} := mut fleet[{i}]")
            self.put(f"{seen}.points.append({n})")
            self.put(f"{seen}.points = [{n}, {seen}.id]")
            self.put(f"print({seen})")

    # Two names, for one ship when i is j.
    def two_ships(self):
        i, j, n, one, other = self.digit() % 3, self.digit() % 3, self.digit(), self.new_name("one"), self.new_name("two")
        with self.in_fleet(max(i, j)):
            self.put(f"{one} := mut fleet[{i}]")
            self.put(f"{other} := mut fleet[{j}]")
            self.put(f"{one}.points.append({n})")
            self.put(f"{other}.id += {one}.points.len()")
            if self.chance(0.4):
                self.put(f"{other}.points = [{one}.id, {n}]")
            if self.chance(0.4):
                self.put(f"{one}.rows = [{other}.points.copy()]")
            self.put(f"print({one}, {other})")

    def each_two_ships(self):
        one, other = self.new_name("one"), self.new_name("two")
        with self.block(f"for {one} in mut fleet"):
            with self.block(f"for {other} in mut fleet"):
                self.put(f"{other}.points.append({one}.id % 9)")
                self.put(f"{one}.id += 1")

    def each_ship(self):
        each = self.new_name("each")
        if self.chance(0.5):
            with self.block(f"for {each} in fleet"):
                self.put(f"if {each}.id == {self.digit()} then {self.random.choice(['break', 'continue', self.give()])}")
                # A part this round doesn't read later may change, also where that ship is this round's.
                i = self.digit() % 3
                if self.chance(0.5):
                    with self.in_fleet(i):
                        self.put(f"fleet[{i}].id += {each}.id % 9")
                self.put(f"print({each}.points, {each}.rows.len())")
            return
        with self.block(f"for {each} in mut fleet"):
            self.put(f"{each}.points.append({each}.points.len())")
            if self.chance(0.4):
                self.put(f"{each}.points = {self.row()}.copy()")

    def copy_fleet(self):
        t = self.new_name("t")
        self.put(f"{t} := fleet.copy()", f"{t} = [ship.copy() for ship in fleet]")
        if self.chance(0.6):
            self.put(f"fleet = {t}")

    # Given to a function that only looks: the fleet, a field, and parts of values with no name.
    def pass_on(self):
        a, n, s = self.row(), self.digit(), self.ship()
        self.put(self.random.choice([
            "print(allPoints(fleet))",
            f"print(total({s}.points), totals({s}.rows), total(p[0], {n}))",
            f"print(allPoints([Ship({n}, {a}.copy())]), total(Ship({n}, [{n}, 1]).points))",
            f"{a} = [total({s}.points), {n}]",
        ]))

    # Given to a function that changes it: the fleet, a field's list, a tuple's, and one in a ship of the fleet.
    def give_to_change(self):
        n, s = self.digit(), self.ship()
        self.put(self.random.choice([
            f"crew(fleet, {n})",
            f"print(grow({s}.points, {n}), {s}.points)",
            f"widen({s}.rows, {n})",
            f"p[0].append(grow({s}.points, {n}) + grow(p[0], 2))",
        ]))
        if self.chance(0.4):
            with self.in_fleet(0):
                self.put(f"print(grow(fleet[0].points, {n}), fleet.len())")

    # A whole ship given to a function or one of its methods: a variable's, one in the fleet, one with no name.
    # A ship using itself up, `keep self`: a variable's, made anew after; a copy, the original kept; one with no name.
    def scrap_ship(self):
        s, n, a, i = self.ship(), self.digit(), self.row(), self.digit() % 3
        kind = self.random.randrange(5)
        if kind == 0:
            self.put(f"{a} = {s}.scrap({n})")
            self.put(f"{s} = Ship({n}, [{n}])", kept=True)
        elif kind == 1:
            with self.block(f"if fleet.len() < {MOST_ROWS}"):
                self.put(f"{s}.dock(fleet)")
                self.put(f"{s} = Ship({n}, [{n}])", kept=True)
        elif kind == 2:
            self.put(f"print({s}.copy().scrap({n}), {s})")
        elif kind == 3:
            self.put(f"print(madeShip({n}).scrap({n}), Ship({n}, {a}.copy(), [[{n}]]).scrap({n}))")
        else:
            with self.in_fleet(i):
                self.put(f"print(fleet[{i}].copy().scrap({n}), fleet[{i}])")

    def give_ship(self):
        n, s, i, a = self.digit(), self.ship(), self.digit() % 3, self.row()
        self.put(self.random.choice([
            f"print(weigh({s}), {s}.weight())",
            f"print({s}.load({n}), {s})",
            f"refit({s}, {n})",
            f"print(Ship({n}, {a}.copy()).weight(), weigh(Ship({n}, [1], [[{n}]])))",
            f"{s}.id = refit({s}, {n})",
            f"trade(s, u, {n})",
            "unload(s, u)",
            f"print(push(p, {n}), sumOf(p), sumOf(([{n}], 1)))",
        ]))
        # Python would append to the list the ship had before the call, Caracal to the one it has.
        if self.chance(0.2):
            self.put(f"{s}.points.append({s}.load({n}))",
                     f"loaded = {s}.load({n}); {s}.points.append(loaded)")
        with self.in_fleet(i):
            self.put(self.random.choice([
                f"print(fleet[{i}].load({n}), weigh(fleet[0]))",
                f"unload({s}, fleet[{i}])",
                f"trade(fleet[{i}], {s}, {n})",
                f"refit(fleet[{i}], {n})",
            ]))

    # Two of the fleet in one call, and each of it in turn.
    def give_two_ships(self):
        i, j = self.random.sample(range(3), 2)
        n, each = self.digit(), self.new_name("each")
        with self.in_fleet(max(i, j)):
            self.put(self.random.choice([f"trade(fleet[{i}], fleet[{j}], {n})", f"unload(fleet[{i}], fleet[{j}])"]))
        with self.block(f"for {each} in mut fleet"):
            self.put(self.random.choice([f"{each}.load({n})", f"unload({each}, s)", f"print(weigh({each}))"]))

    def clear_fleet(self):
        self.put(self.random.choice(["fleet.clear()", "fleet = []"]))

    def change_pair(self):
        a, n = self.row(), self.digit()
        self.put(f"p[0].append({n})")
        if self.chance(0.4):
            self.put(f"p[1] = {n}")
        if self.chance(0.4):
            self.put(f"p[0] = {a}.copy()")
        if self.chance(0.4):
            self.put(f"p = ({a}, {n})", f"p = Pair([{a}, {n}])")
            self.put(f"{a} = [{n}]")

    def unpack_pair(self):
        a, n, part = self.row(), self.digit(), self.new_name("part")
        if self.chance(0.5):
            self.put(f"{part}, _ := p")
            self.put(f"{part}.append({n})")
            self.put(f"print({part})")
        else:
            self.put(f"{a}, _ = p")
        self.put(f"p = ([{n}], {n})", f"p = Pair([[{n}], {n}])")

    def copy_pair(self):
        t = self.new_name("t")
        self.put(*self.random.choice([(f"{t} := p.copy()",), (f"{t} := p.values().copy()", f"{t} = p.copy()")]))
        self.put(f"{t}[0].append({self.digit()})")
        self.put(f"print({t}, p)")

    # Values no variable holds: freed right after what reads them.
    def fresh(self):
        a, n = self.row(), self.digit()
        self.put(self.random.choice([
            f"print(Ship({n}, {a}.copy()).points.len(), Ship({n}, [{n}], [[{n}]]).rows[0])",
            f"print({self.ship()}.copy().points)",
            f"{a} = Ship({n}, [{n}, 1]).points",
            f"print([Ship({n}, {a}.copy())][0].id)",
        ]))

    def local(self):
        s, t, a = self.ship(), self.new_name("t"), self.row()
        self.put(f"{t} := Ship({self.digit()}, {a})")
        self.put(f"{a} = [{self.digit()}]")
        if self.chance(0.6):
            self.put(f"{s} = {t}")

    def branch(self):
        self.branch_on(self.random.choice(["s.points", "u.rows", "fleet", "a"]))

    def repeat(self):
        self.loop_while(self.random.choice(["s.points", "u.points", "a"]))

    def leave(self):
        self.leave_on(self.random.choice(["s.points", "u.rows", "fleet", "a"]))


MAKERS = [ListMaker, GridMaker, HolderMaker]


# A seed always makes the same program; the makers take turns.
def make_program(seed):
    return MAKERS[seed % len(MAKERS)](seed).make()
