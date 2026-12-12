# Caracal's design

This is the language as decided so far. Each section gives the decision, an example, and the reason. Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

Facts about other languages are checked, with sources, in [research/FACT_CHECK.md](research/FACT_CHECK.md); new ones are marked *(from memory)* and listed in [research/TO_CHECK.md](research/TO_CHECK.md) until checked.

---

## What Caracal is for

**Rule (the user's): Caracal writes and feels like Python, easy to read and quick to write, but with the speed and capability of C++, so that capable games and simulations can be written in it.**

**Rule (the user's): Caracal reads like Python and is written the way maths is written and notated.** Python inspires how code reads; maths notation decides how things are written wherever the two differ (`:=` as ≔, `f(x) :=` for functions, `..` for ranges, `->` as "becomes this type").

**Rule (the user's, Dec 3 2026): mathematically honest before easy to learn.** When a choice is between what maths writes and what is simpler to learn, maths wins: "if I wanted easier to learn, I'd just use Python."

**Rule (the user's, Dec 8 2026): a behaviour asked for by name isn't a mistake there, even if it would be everywhere else.** `wrap(a + b)` goes round without an error, `fastPower(x, 3)` may be a last digit off, a written `inf` gives no warning where `1.0 / 0.0` does. **Why:** whoever writes the word means it and expects what it does, so stopping or warning them refuses what they asked for. It never makes a wrong answer right: `wrap(small // 300)` stays an error, as dividing doesn't work mod 256 ([wrapping](design/wrapping.md)).

It has three jobs, and every decision is weighed against all three:

- **Games and simulations:** C++ speed, data packed in memory, no pauses.
- **ClowderOS's native language:** the language its apps are built in.
- **Quick data prototyping:** scripts, plots and simulations the way a physicist uses Python and numpy.

**Name:** Caracal, after the wild cat that leaps straight up and catches birds in mid-air. Motto: *fast and easy*. Files end in `.car`.

**Not Python.** Caracal has its own syntax; Python is an inspiration, not a target. Being compatible with Python would mean building all of Python's run-time rules, which are exactly what makes it slow.

---

## The design, by topic

| Topic | What it decides |
|---|---|
| [Memory](design/memory.md) | Ownership: values by default, moves, `.copy()`, borrows for a call, `shared`, `weak`, arenas |
| [Heap](design/heap.md) | Caracal's own allocator, its block sizes, the test build's checks, the leak report |
| [How it's built](design/building.md) | LLVM, the compiler in C++23, the command line, apps on ClowderOS, CPU and GPU |
| [Syntax](design/syntax.md) | The four symbols, indentation, `:=` and `=`, `const`, brackets |
| [Long lines](design/lines.md) | How a line goes on to the next: brackets, operators, long `if` lines, piecewise functions |
| [Intervals](design/intervals.md) | Intervals `a .. b` and ranges `a .. b by c`: open ends, `in`, empty ones, their type; slices and `last` |
| [Tuples](design/tuples.md) | Several values in one: parts named or not, read, changed, compared, unpacked |
| [Functions](design/functions.md) | Defining with `:=`, any order, return types, untyped parameters |
| [Functions as values](design/function-values.md) | Unnamed functions, `x => x^2`, and the variables they use |
| [Parameters](design/parameters.md) | What a function may do with what it is given: look, `mut`, `keep`, and the overlap rule |
| [Names and maths symbols](design/names.md) | How names are written (Greek, subscripts, primes), maths symbols and superscripts |
| [Numbers and units](design/numbers.md) | How a written number gets its type, units of measure |
| [Powers](design/powers.md) | `^`: whole and decimal powers, correctly rounded, the exponent's types |
| [Maths functions](design/maths.md) | `sqrt`, `sin`, `cos`, `floor`, `round`, `trunc`, `clamp`, the fast power: ties, what doesn't fit, negatives |
| [Comparisons](design/comparisons.md) | Numbers of different types and written numbers compared by true value; always-true warnings |
| [Wrapping](design/wrapping.md) | `wrap(...)`: whole-number sums that go round instead of stopping; written numbers inside it |
| [Arrays](design/arrays.md) | Whole-array maths, numpy style |
| [Lists](design/lists.md) | Lists: an empty `[]`, literals, grids |
| [Structs](design/structs.md) | Structs, methods and interfaces, no inheritance, `private`, reflection |
| [Checks](design/checks.md) | `check` in a struct: after every build and every change, stopping as `assert` does |
| [Embedding](design/embedding.md) | `use body: Body`: the part's name, clashes, interfaces, passing, building |
| [Interfaces](design/interfaces.md) | Fitting one, `implements`, `ThisType`, what a function taking one may use |
| [Modules](design/modules.md) | One file is one module; `import` and `from … import`; layers |
| [Tests](design/tests.md) | `test` blocks that register themselves |
| [Plotting](design/plotting.md) | Our own plotting library |
| [Errors](design/errors.md) | Errors as values with Python's shape, `try`; the compiler's messages |
| [Lessons](design/lessons.md) | The "Learn Caracal" lessons: one short page a topic, tested examples |

---

## Still open

To decide, roughly in this order:

- **Ownership's open questions** ([research](research/OWNERSHIP.md), its last section), in phase 4, with these holes found in the decided rules (Dec 8 2026):
  - "Big" is defined by lists, dictionaries, sets and text, so a struct holding only a file handle would be copied silently and closed twice; `shared` fields, functions that own what they captured, tuples holding lists and large fixed-size arrays aren't placed
  - `biggest(a, b) := a if a > b else b` gives back a borrow when `a` and `b` are text
  - The `mut` overlap rule covers one call's parameters only: not what a function value captured, two `shared` names of one object, a window beside its list, or `f(a, grow(a))`; with LLVM's `noalias` each would be a wrong program
  - "Never used again" can't be known in a REPL or notebook, where a later cell may use `a` after `b := a`
- **Structs' open questions** ([research](research/STRUCTS.md), its last section), in phase 4, with what the decided rules don't fit yet (Dec 8 2026):
  - With `use`, lent methods count for interfaces (the user's choice, Dec 9 2026); whether a hook the language calls, custom printing first, is lent too, decided with that hook ([embedding](design/embedding.md))
- **Functions as values** ([research](research/FUNCTION_VALUES.md), its last section), the rest of them; what is an error until then: [functions as values](design/function-values.md)
- Whether the first value of `a if c else b` settles a function's type as a `return` above a call of itself does, so `fact(n) := 1 if n < 2 else (n * fact(n - 1))` needs no `-> i64` ([functions](design/functions.md)); until decided it does
- Whether `:=` of a variable, `=` or a comma may end a line that goes on without brackets ([lines](design/lines.md)); until decided an error
- A pipe, `data |> clip(0, 1) |> smooth(3)` meaning `smooth(clip(data, 0, 1), 3)`, for chains of plain functions: weighed once lists give real chains ([research](research/METHOD_CALL_SYNTAX.md))
- `√x` without brackets: today only `√(x)` works, `√` being exactly `sqrt` ([names](design/names.md))
- What "needs brackets" offers: the user's own code, `(i + 1) % n`, as [syntax](design/syntax.md) quotes, or letters, `(a + b) % c`, as built
- A function that ends by calling itself, endlessly: at `-O2` LLVM makes it a loop, which hangs instead of running out of stack ([building](design/building.md))
- The bit operators (`& | ~ << >>`) and how exclusive or is written, as `^` is a power
- A comma after the last argument (`f(a, b,)`, Python allows it, handy when a call spans lines); until decided an error
- Units of measure, for when they are built: new units, units in parameter types, angles
- Calling C: how Caracal calls a C library such as NVIDIA's Vulkan driver, which ClowderOS's apps and compositor need, while its own library stays free of C; by phase 10
- A project's settings file: its name and format
- Complex numbers and quaternions (the user's ask, Dec 4 2026): their notation (`3 + 4i` clashes with `i` the loop variable; Julia writes `im`, Python `4j`), types, `f32` forms for games, their maths and powers; small vectors and matrices (`vec3`, `mat4`) beside them. A real `^` stays real: `(-8.0)^(1/3)` is `nan`, a complex base asks for a complex root (Julia's way); phase 4, researched first
- Formatting a printed number: asking for an exponent ([numbers](design/numbers.md)), numbers inside text, with text in phase 4; "easy" (the user's ask, Dec 2 2026)
- `->` between true or false and numbers (`(a < b) -> i64`, `n -> bool`): C and Python allow it, Rust only bool to number *(from memory)*; until decided it is `cant-convert`
- `<` on tuples: dictionary order or every part smaller ([tuples](design/tuples.md)); and which `i` picks the slot in `i, x[i] = 1, 2`; phase 4, with sorting, lists and arrays
- Whether an empty slice still checks its ends lie inside the array (`u[7 .. 6]` on five elements): Python never checks a slice's ends, Julia lets any empty one through *(from memory)*; phase 4, with lists ([intervals](design/intervals.md))
- Changing a `for` loop's variable inside the loop (`for i in 0 ..< n:` then `i = 2`): Python allows it, for the next round only; until decided it is `not-built-yet`
- A warning for a public function in a project without `-> T`, like those for `raises` and parameter types, so a reader sees what comes out; phase 5, with projects
- Smaller ones kept in their topic files: a "nothing" value ([names](design/names.md)); the GPU call's spelling ([building](design/building.md))
- The function comparing two tuples' values whatever their names: its name, and whether nested tuples count ([tuples](design/tuples.md))
- Smaller ones from the number rules ([research](research/NUMBER_RULES.md)), for when they're built: unpacking a tuple by name (Julia's `(; high, low) = r`); Python's `/` and `*` marking parameters only unnamed or only named; whether a function passed as a value keeps its defaults (C++ and Swift drop them); a decimal range by its number of points (numpy's `linspace`)
- A function returning a window into its input (`row(grid, i)`), worked out by the compiler with nothing written; it would relax "a borrow never outlives the function it's made in" ([memory](design/memory.md)) ([Swift and Rust](research/COMPARE_SWIFT_RUST.md))
- From an outside review of the roadmap, each researched at its own step there (the user's choice, Dec 12 2026):
  - Threads, parallel loops and tasks, before `shared`: whether its count must be safe between threads, which is slower, follows from them
  - Random numbers: which generator, the same seed every run or the clock's, one per thread or not, how a test fixes the seed
  - The order `sum` adds an array in: left to right, in lanes of a fixed order (repeats exactly, but its last digits may differ from left to right's), or free
  - Where linear algebra, FFT and ODE solvers come from: our own, calling C (LAPACK), or the Python bridge
  - Reading CSV and perhaps `.npy` files before plotting
- How a type's own cleanup is written ([memory](design/memory.md) decides when it runs)
- The allocator with threads, decided with concurrency (the user's choice, Dec 12 2026; until then the allocator gets nothing beyond what lists need, heap.md): Zig's shared slots, mimalloc's per-thread heaps with a per-chunk list for other threads' frees (which the per-chunk lists leave room for), or snmalloc's messages ([research](research/ALLOCATOR.md))
