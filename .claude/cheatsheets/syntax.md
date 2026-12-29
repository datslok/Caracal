# Caracal for Python writers: syntax, names, modules and tests

| Python habit | Caracal | Decision |
|---|---|---|
| `x = 5` creates | `x := 5` creates, once while it lives; `x = 6` changes; `=` on an unknown name is an error | syntax.md |
| functions read module globals | functions see the script's `const`s and functions, not its variables | syntax.md |
| `{"g": 9.81}` | `{"g" => 9.81}`; `{1, 2}` is a set (neither built yet); `:` means "is of type", only that | syntax.md |
| `if x > 0:`, `for p in ps:` | `if x > 0 then`, `elif … then`, `for p in ps do`, `while c do`; bare `else`, `attempt` (Python's `try:`, `try` now only marks a call); bare `except E`, `test "name"`, their bodies always below (error blocks and tests: decided, not built yet) | syntax.md |
| a long formula in `( )` | in `( )`, or an indented next line, the operator last or first: `a +`, then `    b`; an `if` line's rest one level deeper than its block; `- p` alone on a line is an error | lines.md |
| `snake_case`, `MAX_N` | `camelCase`, `PascalCase` types; constants like variables (`const g := 9.81` takes the type it meets, like `9.81`; tuples too, structs with every field given, no lists) | names.md, syntax.md |
| `from x import *` | not allowed; `import x` or `from x import a, b` (not built yet) | modules.md |
| `def test_x():` | `test "a ball speeds up as it falls"`, its body below | tests.md |
| `f(1, b=2, 3)` an error; a default worked out once, at `def` | `f(1, b = 2, 3)`: a named argument goes to its name, an unnamed one to the place it stands in, named ones counted, and two at one parameter are an error; a default is worked out at each call | arguments.md |

**Keywords:** `if then elif else for in while do break continue return and or not true false const mut struct interface private use import from attempt try except raises test shared weak where last by keep look slice implements ThisType check nothing each`, all reserved now (names.md).

**Built in:** `print wrap inf nan pi π Interval Range List Ordered sqrt sin cos floor round trunc clamp fastPower i8 i16 i32 i64 u8 u16 u32 u64 f32 f64 bool`, so none can name a variable, a parameter or a function of yours.

**Same as Python:** indentation (spaces only; tabs are errors; no `\` at a line's end), `#` comments, `//` floor division, `%` remainder, `/` real division (also on integers), `if`/`for`/`while`/`except` (their first line ends differently, above), tuples and unpacking, default and named arguments.

**Decided, not built yet:** numpy-style array maths and broadcasting (no dots, unlike Julia; `@` matrix product).

**One-line bodies** as in Python, after a function's `:=` too: `if n < 2 then return n`, `else return 0`, `f(mut b) := b.x -= 1`; but no `;` joining two instructions on a line (syntax.md). A one-value body needs no `return`, below the `:=` too (lines.md).

**From other languages:** `:=` and `name: T = v` (Odin, Jai), generics in `[ ]` with `T: Bound` and `where` (Python 3.12, Rust, Swift), embedding (Go), Greek, subscript and prime names (`v₀`, `x′`), `\theta` + Tab (Julia), `last` in brackets (Julia's `end`), and, not built yet, units after a number `9.81 m/s^2` (built in, like F#) and test blocks (Zig).
