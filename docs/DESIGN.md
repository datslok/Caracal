# Caracal's design

This is the language as decided so far. Each section gives the decision, an example, and the reason. Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

Facts about other languages are checked, with sources, in [research/FACT_CHECK.md](research/FACT_CHECK.md); new ones are marked *(from memory)* and listed in [research/TO_CHECK.md](research/TO_CHECK.md) until checked.

---

## What Caracal is for

**Rule (the user's): Caracal writes and feels like Python, easy to read and quick to write, but with the speed and capability of C++, so that capable games and simulations can be written in it.**

**Rule (the user's): Caracal reads like Python and is written the way maths is written and notated.** Python inspires how code reads; maths notation decides how things are written wherever the two differ (`:=` as ≔, `f(x) :=` for functions, `..` for ranges, `->` as "becomes this type").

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
| [How it's built](design/building.md) | LLVM, the compiler in C++23, the command line, apps on ClowderOS, CPU and GPU |
| [Syntax](design/syntax.md) | The four symbols, indentation, `:=` and `=`, `const`, ranges, brackets |
| [Functions](design/functions.md) | Defining with `:=`, any order, return types, untyped parameters, `mut` parameters |
| [Names and maths symbols](design/names.md) | How names are written (Greek, subscripts, primes), maths symbols and superscripts |
| [Numbers and units](design/numbers.md) | How a written number gets its type, units of measure |
| [Arrays](design/arrays.md) | Whole-array maths, numpy style |
| [Structs](design/structs.md) | Structs, methods and interfaces, no inheritance, `private`, reflection |
| [Modules](design/modules.md) | One file is one module; `import` and `from … import`; layers |
| [Tests](design/tests.md) | `test` blocks that register themselves |
| [Plotting](design/plotting.md) | Our own plotting library |
| [Errors](design/errors.md) | Errors as values with Python's shape, `try`; the compiler's messages |
| [Lessons](design/lessons.md) | The "Learn Caracal" lessons: one short page a topic, tested examples |

---

## Still open

To decide, roughly in this order:

- The bit operators (`& | ~ << >>`) and how exclusive or is written, as `^` is a power
- A comma after the last argument (`f(a, b,)`, Python allows it, handy when a call spans lines); until decided an error
- Units of measure, for when they are built: new units, units in parameter types, angles
- Calling C: how Caracal calls a C library such as NVIDIA's Vulkan driver, which ClowderOS's apps and compositor need, while its own library stays free of C; by phase 10
- Ranges that leave out their start, as maths' open intervals: `1 >.. 5` for (1, 5], `1 >..< 5` for (1, 5); mostly for decimals (`x in 0 >.. 1`), since whole numbers can start one later. Only Raku (`^..`, `..^`, `^..^`) and Groovy have them, Groovy with bugs ([research](research/NUMBER_RULES.md)); `>..` might be misread as "greater than". Phase 3, with the number rules
- A project's settings file: its name and format
- Formatting a printed number: choosing other than the default exponent form ([numbers](design/numbers.md)), digits after the dot, padding for tables; "easy" (the user's ask, Dec 2 2026)
- A recursive function with no types at all (`fib(n) :=` calling itself), which the rule "a function that calls itself writes its return type" forbids today: C++'s rule, where a `return` above the self-call settles the type *(from memory)*, was recommended (Dec 2 2026); phase 3, with untyped parameters
- Changing a `for` loop's variable inside the loop (`for i in 0 ..< n:` then `i = 2`): Python allows it, for the next round only; until decided it is `not-built-yet`
- A warning for a public function in a project without `-> T`, like those for `raises` and parameter types, so a reader sees what comes out; phase 5, with projects
- Smaller ones kept in their topic files: the spelling of wrapping arithmetic ([numbers](design/numbers.md)); `true`, `false` and a "nothing" value ([names](design/names.md)); the lone `_` with unpacking (names); the GPU call's spelling ([building](design/building.md))
- Whether a call also writes `mut` (`move(mut ball)`), so a change shows at the call too, as Swift's `&` does *(from memory)*
- A function returning a window into its input (`row(grid, i)`), worked out by the compiler with nothing written; it would relax "a borrow never outlives the function it's made in" ([memory](design/memory.md)) ([Swift and Rust](research/COMPARE_SWIFT_RUST.md))
