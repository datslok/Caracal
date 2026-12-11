---
paths:
  - "**/*.car"
  - "docs/design/**"
  - "README.md"
---

# Writing Caracal: where it differs from Python

Caracal reads like Python; these are the places your Python habits are wrong. Each links to its decision in `docs/design/`, which wins if this list disagrees.

| Python habit | Caracal | Decision |
|---|---|---|
| `x = 5` creates | `x := 5` creates, once while it lives; `x = 6` changes; `=` on an unknown name is an error | syntax.md |
| `t[i]`, any `i`; `namedtuple`; tuples never change | `t := (low := 1, high := 2)`; a part by name `t.low` or written number `t[0]`, never a variable; `t.low = 3` changes it; unpack bare, `a, b := t`, not `(a, b) := t`; `a, b = b, a` swaps; `r := 1, 2` is an error: `r := (1, 2)`; type `(low: f64, high: f64)`; `==` and `!=` only, no `<`, and names must match | tuples.md |
| `def f(x):` | `f(x) := x^2`; longer: `f(x: f64) -> f64 :=` then an indented block | functions.md |
| functions read module globals | functions see the script's `const`s and functions, not its variables | syntax.md |
| `x ** 2`, `2 ** -1`, `10 ** k` | `x^2`; `10^-3` is `0.001` (a written negative power gives a decimal); `10^k` with `k` negative stops: `10.0^k` | syntax.md, powers.md |
| `range(n)`, `range(0, 10, 2)` | `0 ..< n`; `1 .. n` includes n; `0 <.. 1` leaves 0 out; `0 .. 10 by 2`; spaces round `..` and `..<`; `a .. b` is an interval (`2.5 in 0 .. 10` true), `a .. b by c` a range of points; `5 .. 1` empty, warned when written; counting down needs `by -1` | intervals.md |
| `u[-1]`, `u[1:-1]` | `u[last]`, `u[1 .. last - 1]`; `last` is the last position; negatives are errors | intervals.md |
| `u[1:3]` copies; `b = a`, `row = grid[1]` share | `u[1 .. 3]` is a window (positions 1, 2, 3); `b := a` moves (`a` unused after), else an error: `a.copy()`; `row := grid[1]` reads only, `row := mut grid[1]` changes `grid` | memory.md |
| `{"g": 9.81}` | `{"g" => 9.81}`; `{1, 2}` is a set; `:` means "is of type" (and ends a block's first line) | syntax.md |
| `a < b > c` chains any way | chains only one way: `0 < x ≤ 1`, `a == b == c`; mixed directions are errors | syntax.md |
| `a and b or c`, `i + 1 % n`, `x / 2 * pi`, `not a == b` | maths order as usual; brackets needed: `and` with `or`; `%` with `+ - * / //`; after `/`, `//` (`a * b / c` is fine); `not` before a comparison (`a != b`) | syntax.md |
| `10 + a if c else b` | brackets round a side with an operator: `10 + (a if c else b)` or `(10 + a) if c else b`; `-x if x < 0 else x` is fine; several in a row work as in Python, best in brackets or over several lines | syntax.md |
| a long formula in `( )` | in `( )`, or an indented next line, the operator last or first: `a +`, then `    b`; an `if` line's rest one level deeper than its block; a value alone on a line, `- p`, is an error | lines.md |
| `if items:`, `while n:` | conditions, `and`, `or`, `not` take true or false: `while n != 0:` | syntax.md |
| `True`, `False` | `true`, `false`, of type `bool`; printed `true` | names.md |
| `lambda x: k*x`, `Callable` | `x => k * x`, `(x, y) => x + y`, one value, no block; `k` is its value when the function was made; it can't change outer variables; type `f64 -> f64` | function-values.md |
| `class C:`, `def area(self):` | `C := struct`, `C[T] := struct` (`c: C` takes any), `I := interface`, fitted by having its methods and fields; a line `implements I` inside has it checked (`implements I where T: J` for some kinds); `ThisType` in an interface is Python's `Self`; no inheritance, a field `use body: Body` embeds (`b.position`, `b.body`; embedding.md); methods only inside, `area(self) := ...`, called with brackets (no `@property`), `self: mut` to change it; a field and a method never share a name; `check r >= 0` inside checks each build | structs.md, interfaces.md |
| `_private` | `private` keyword; public by default; a name starting with `_` is an error | structs.md |
| `snake_case`, `MAX_N` | `camelCase`, `PascalCase` types; constants like variables (`const g := 9.81` takes the type it meets, as `9.81` would) | names.md, syntax.md |
| `.5`, `5.` | `0.5`, `5.0`: digits on both sides of the dot; `3e8` is a decimal | numbers.md |
| `int(x)`, `float(x)` | `x -> f32`; decimal to whole only by `floor`, `round`, `trunc` | numbers.md |
| `np.clip(x, 0, 255)`, `max(0, min(x, 255))` | `clamp(x, 0 .. 255)`, an interval (built in, no import); `clamp(x, 0.0 ..< 1.0)` gives the last decimal below 1; an empty interval stops | maths.md |
| `x*x*x` for speed | `fastPower(x, 3)`: whole powers, decimals maybe a few last digits off; `x^3` is the nearest | maths.md |
| `f"{x:8.2f}"`, `print(a, b, sep=",")` | `print(a, b, decimals = 2, width = 8)`; no `sep` or `end`, no text yet | numbers.md |
| ints grow without limit | whole-number overflow stops the program; `wrap(a * b + c)` goes round instead (only the text in its brackets; `wrap(300 -> u8)` is 44) | numbers.md, wrapping.md |
| `1.0 / 0.0`, `math.sqrt(-1.0)` raise; `float("inf")`, `math.nan` | gives `inf` (`0.0 / 0.0` and `sqrt(-1.0)` are `nan`; a written `0.0` warns); `inf`, `∞`, `nan`, `pi` and `π` are built-in names; dividing by a whole `0` stops the program | numbers.md, maths.md |
| `f32 * f64` mixes | an error until one side converts; comparing them is fine, by true value; a whole number goes where a decimal is expected, as in Python (`n * 0.5`, `half(n)`) | numbers.md, comparisons.md |
| untyped `def f(x)` everywhere | fine in scripts; public functions in projects say what they accept: `f(x: Numeric)`. Then `f`, or a `[T: Adds]`, uses only what the interface asks for, plus `print`; `2 * x` needs its line `writtenWhole -> ThisType`; `[T: Ordered]`, built in, gives `< <= > >=` | functions.md, interfaces.md |
| raising quietly | `try` before a failing call; public failing functions say `raises` (warnings in projects) | errors.md |
| changing an argument | only if the parameter says `mut` (the call writes nothing); loop with `for p in mut ps:`; a `mut` argument can't also be passed through another parameter, unless small: that is copied | parameters.md |
| storing an argument (`world.meshes.append(ship)` in a function) | a big one only if the parameter says `keep`: `mesh: keep Mesh`; the caller then loses it, or passes `ship.copy()` | parameters.md |
| `__mul__`, `__rmul__` | `(v: Vec2) * (k: f64) := ...` outside the struct, defined as it is used; `k * v` is its own line; a blank comes first, `[T](a: C[T]) + …`; `+=` comes from `+`, `!=` from `==`; `<` gives `>`, and `<=` as "`<` or `==`" (comparisons.md). An operator may have versions by type, a function has one; `__abs__`: method `abs(self)`, called by `abs(v)` | structs.md, maths.md |
| `from x import *` | not allowed; `import x` or `from x import a, b` | modules.md |
| `def test_x():` | `test "a ball speeds up as it falls":` | tests.md |

**Keywords:** Python's spellings (but `true false`) plus `const mut struct interface private use raises test shared weak where last by keep implements ThisType check`, all reserved now (names.md).

**Same as Python:** indentation (spaces only; tabs are errors; no `\` at a line's end), `#` comments, `//` floor division, `%` remainder, `/` real division (also on integers), `if`/`for`/`while`, `try:`/`except`, tuples and unpacking, default and named arguments, numpy-style array maths and broadcasting (no dots, unlike Julia; `@` matrix product).

**One-line bodies** as in Python, after a function's `:=` too: `if n < 2: return n`, `f(b: mut) := b.x -= 1`; but no `;` joining two instructions on a line (syntax.md). A body that is just one value needs no `return`, also below the `:=` (lines.md).

**From other languages:** `:=` and `name: T = v` (Odin, Jai), generics in `[ ]` with `T: Bound` and `where` (Python 3.12, Rust, Swift), embedding (Go), Greek, subscript and prime names (`v₀`, `x′`), `\theta` + Tab (Julia), `last` in brackets (Julia's `end`), units after a number `9.81 m/s^2` (built in, like F#), test blocks (Zig).

**Maths symbols:** `≤ ≥ ≠ ∈ √ ↦ ∞` mean the same as `<= >= != in sqrt => inf`; `∂ ∇` are reserved; superscripts are powers (`r²` is `r^2`, `x⁻¹` is `x^-1`, one letter too: `2ⁿ` is `2^n`), never part of a name.
