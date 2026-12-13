"""Makes the random programs of tools/random_programs.py: lists, and lists of lists, moved, copied, swapped, changed
and left early, each written in Caracal and in Python (docs/architecture/testing.md, "Random programs").

A new list feature adds its statements here: a method, and its name in KINDS, twice or more if it should come often.
"""

import contextlib
import random
from dataclasses import dataclass, field

# Blocks inside blocks stop here, so a program ends.
DEEPEST_BLOCK = 5

# A grid takes no more rows past this, so loops over it stay short.
MOST_ROWS = 7


# One line in both languages, and the block under it. A kept line is cut only with its whole block.
@dataclass
class Line:
    caracal: str
    python: str
    body: list = field(default_factory=list)
    kept: bool = False


class Maker:
    KINDS = []

    def __init__(self, seed):
        self.random = random.Random(seed)
        self.lines = []
        self.depth = 0
        self.loops = 0
        self.names = 0
        self.made = set()

    # What Python writes differently is given; := and mut are handled here.
    def put(self, caracal, python=None, kept=False):
        if python is None:
            python = caracal.replace(":=", "=").replace("mut ", "")
        line = Line(caracal, python, kept=kept)
        self.lines.append(line)
        return line

    # The lines put inside the `with` go in the new line's block.
    @contextlib.contextmanager
    def block(self, caracal, python=None):
        outer, self.lines = self.lines, self.put(caracal, python).body
        self.depth += 1
        yield
        self.depth -= 1
        self.lines = outer

    def new_name(self, start):
        self.names += 1
        return f"{start}{self.names}"

    def digit(self):
        return self.random.randrange(9)

    def chance(self, share):
        return self.random.random() < share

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
        with self.block(f"if len({measured}) % 2 == {self.digit() % 2}:"):
            self.some_statements(3)
        if self.chance(0.5):
            with self.block("else:"):
                self.some_statements(3)

    def count_up(self):
        if self.depth >= DEEPEST_BLOCK:
            self.put(f"print({self.digit()})")
            return
        item, rounds = self.new_name("item"), self.digit() % 4
        # Times n, so the compiler can't work the rounds out.
        with self.loop(f"for {item} in 0 ..< {rounds} * n:", f"for {item} in range({rounds} * n):"):
            self.put(f"print({item})")
            self.some_statements(4)

    def loop_while(self, measured):
        if self.depth >= DEEPEST_BLOCK:
            self.put(f"print({self.digit()})")
            return
        k = self.new_name("k")
        self.put(f"{k} := 0")
        with self.loop(f"while {k} < 3 and len({measured}) < 5:"):
            self.put(f"{k} += 1", kept=True)
            self.some_statements(4)

    @contextlib.contextmanager
    def loop(self, caracal, python=None):
        self.loops += 1
        with self.block(caracal, python):
            yield
        self.loops -= 1

    def leave_on(self, measured):
        with self.block(f"if len({measured}) == {self.digit() % 4}:"):
            self.put(self.random.choice(["break", "continue", "return"]) if self.loops else "return")


# Three lists of whole numbers.
class ListMaker(Maker):
    KINDS = ["new", "new", "copy", "move", "move", "swap", "turn", "append", "show", "show", "read", "local", "branch",
             "branch", "count_up", "repeat", "leave"]

    def make(self):
        with self.block("f(n: i64) :=", "def f(n):"):
            self.put("a := [n, 2]")
            self.put("b := [3]")
            self.put("c := [4, 5, 6]")
            self.statements(9)
        self.put("f(1)")
        return self.lines

    def any_list(self):
        return self.random.choice("abc")

    def two_lists(self):
        return self.random.sample("abc", 2)

    def new(self):
        n = self.digit()
        self.put(f"{self.any_list()} = [{n}, {n + 1}]")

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

    def read(self):
        x = self.any_list()
        self.put(f"print(len({x}) + {x}[0])")

    def local(self):
        x, y = self.two_lists()
        t = self.new_name("t")
        self.put(f"{t} := {x}.copy()")
        self.put(f"{t}.append({self.digit()})")
        self.put(f"{y} = {t}")

    def branch(self):
        self.branch_on(self.any_list())

    def repeat(self):
        self.loop_while(self.any_list())

    def leave(self):
        self.leave_on(self.any_list())


# Two lists of lists, g and h, and two lists moved in and out of them, a and b.
class GridMaker(Maker):
    KINDS = ["move_row_in", "move_row_in", "append_literal", "set_row", "set_row", "copy_row", "look_at_row",
             "change_row", "append_to_row", "long_row", "waiting_grid", "each_row", "change_each_row", "copy", "move", "swap",
             "clear", "new", "show", "show", "show_aligned", "change_list", "cell", "row_in_literal", "read_literal",
             "branch", "count_up", "repeat", "leave"]

    def make(self):
        with self.block("f(n: i64) :=", "def f(n):"):
            self.put("g := [[n, 2], [3]]")
            self.put("h: List[List[i64]] = []", "h = []")
            self.put("a := [4, 5, 6]")
            self.put("b := [7]")
            self.statements(10)
        self.put("f(1)")
        return self.lines

    def grid(self):
        return self.random.choice("gh")

    def row(self):
        return self.random.choice("ab")

    # The block runs only if row i is there.
    def with_row(self, grid, i):
        return self.block(f"if len({grid}) > {i}:")

    def move_row_in(self):
        g, a = self.grid(), self.row()
        with self.block(f"if len({g}) < {MOST_ROWS}:"):
            self.put(f"{g}.append({a})")
            self.put(f"{a} = [{self.digit()}]")

    def append_literal(self):
        g, n = self.grid(), self.digit()
        with self.block(f"if len({g}) < {MOST_ROWS}:"):
            self.put(f"{g}.append({self.random.choice([f'[{n}, {n}]', '[]', f'{self.row()}.copy()'])})")

    def set_row(self):
        g, a, i, n = self.grid(), self.row(), self.digit() % 3, self.digit()
        with self.with_row(g, i):
            self.put(f"{g}[{i}] = {a}")
            self.put(f"{a} = [{n}, {n + 1}]")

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

    def look_at_row(self):
        g, i, row = self.grid(), self.digit() % 3, self.new_name("row")
        with self.with_row(g, i):
            self.put(f"{row} := {g}[{i}]")
            self.put(f"print({row}, len({row}))")
            self.put(f"{g}[0].append({self.digit()})")
            self.put(f"print({row})")

    def change_row(self):
        g, i, n, row = self.grid(), self.digit() % 3, self.digit(), self.new_name("row")
        with self.with_row(g, i):
            self.put(f"{row} := mut {g}[{i}]")
            self.put(f"{row}.append({n})")
            self.put(f"{row}[0] = {n + 1}")
            if self.chance(0.5):
                # A look given another list changes the grid; in Python that takes [:].
                self.put(f"{row} = [{n}, {n}]", f"{row}[:] = [{n}, {n}]")
                self.put(f"{row}.append({n})")
            self.put(f"print({row}[last])", f"print({row}[-1])")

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
        with self.block(f"if len({g}) < {MOST_ROWS}:"):
            self.put(f"{row} := [{self.digit()}]")
            with self.block(f"for {item} in 0 ..< 60:", f"for {item} in range(60):"):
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

    def each_row(self):
        row, x = self.new_name("row"), self.new_name("x")
        with self.block(f"for {row} in {self.grid()}:"):
            self.put(f"print(len({row}))")
            with self.block(f"for {x} in {row}:"):
                self.put(f"if {x} == {self.digit()}: {self.random.choice(['break', 'continue', 'return'])}")
                self.put(f"print({x})")

    def change_each_row(self):
        row = self.new_name("row")
        with self.block(f"for {row} in mut {self.grid()}:"):
            self.put(f"{row}.append(len({row}))")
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

    def clear(self):
        self.put(f"{self.grid()}.clear()")

    def new(self):
        n = self.digit()
        self.put(f"{self.grid()} = {self.random.choice([f'[[{n}], [{n}, 2], []]', '[]'])}")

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
        with self.block(f"if len({g}) > {i} and len({g}[{i}]) > 0:"):
            self.put(f"{g}[{i}][0] += {self.digit()}")
            self.put(f"print({g}[{i}][last])", f"print({g}[{i}][-1])")

    def row_in_literal(self):
        a, t, n = self.row(), self.new_name("t"), self.digit()
        self.put(f"{t} := [{a}, [{n}]]")
        self.put(f"{a} = [{n}]")
        # Left out, the new grid is freed where it was made.
        if self.chance(0.6):
            self.put(f"{self.grid()} = {t}")

    def read_literal(self):
        a, b = self.random.sample("ab", 2)
        self.put(f"print(len([{a}.copy(), {b}.copy()][1]), [[{self.digit()}], {a}.copy()][0])")

    def branch(self):
        self.branch_on(self.grid())

    def repeat(self):
        self.loop_while(self.grid())

    def leave(self):
        self.leave_on(self.grid())


MAKERS = [ListMaker, GridMaker]


# A seed always makes the same program; the makers take turns.
def make_program(seed):
    return MAKERS[seed % len(MAKERS)](seed).make()
