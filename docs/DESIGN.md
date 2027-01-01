# Caracal's design

This is the language as decided so far. Each section gives the decision, an example, and the reason. Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

Facts about other languages are checked, with sources, in [research/FACT_CHECK.md](research/FACT_CHECK.md); new ones are marked *(from memory)* and listed in [research/TO_CHECK.md](research/TO_CHECK.md) until checked.

---

## What Caracal is for

**Rule (the user's): Caracal writes and feels like Python, easy to read and quick to write, but with the speed and capability of C++, so that capable games and simulations can be written in it.**

**Rule (the user's): Caracal reads like Python and is written the way maths is written and notated.** Python inspires how code reads; maths notation decides how things are written wherever the two differ (`:=` as ≔, `f(x) :=` for functions, `..` for ranges, `->` as "becomes this type").

**Rule (the user's, Dec 3 2026): mathematically honest before easy to learn.** When a choice is between what maths writes and what is simpler to learn, maths wins: "if I wanted easier to learn, I'd just use Python."

**Rule (the user's, Dec 8 2026): a behaviour asked for by name isn't a mistake there, even if it would be everywhere else.** `wrap(a + b)` goes round without an error, `fastPower(x, 3)` may be a last digit off, a written `inf` gives no warning where `1.0 / 0.0` does. **Why:** whoever writes the word means it and expects what it does, so stopping or warning them refuses what they asked for. It never makes a wrong answer right: `wrap(small // 300)` stays an error, as dividing doesn't work mod 256 ([wrapping](design/wrapping.md)).

**Rule (the user's, Dec 22 2026): a restriction on how a type behaves is said by a word before it, never by a special case of the type.** Where a function, or something else, gives back or takes a type that can't do all it usually does, its written type says so: `-> look List[i64]` only reads, `-> mut slice List[i64]` can't grow, and neither can the input `mut xs: slice List[i64]` (inputs too: the user's choice, the same day, [slices as inputs](design/slices-as-inputs.md)). A name's written type says it too, `row: look List[i64] = grid[0]` ([plain names](design/plain-names.md)). A plain `-> List[i64]` then does everything a list does. **Why:** "weird special cases for a type" have to be remembered, a word is read where it applies ([where it came from](design/given-back-to-change.md)).

**Rule (the user's, Dec 24 2026, after Grace Hopper): "we have always done it this way" is never a good reason to do something a way.** Hopper called it ["the most dangerous phrase"](https://quoteinvestigator.com/2014/11/27/always-done/) a data processing manager can use. It came up over `<` on two empty lists, where that other languages and maths call "all of none" true was given as support for doing the same.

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
| [Plain names](design/plain-names.md) | `first := ships[0]` once `ships[0]` changes: a plain name keeps its value |
| [Heap](design/heap.md) | Caracal's own allocator, its block sizes, the test build's checks, the leak report |
| [How it's built](design/building.md) | LLVM, the compiler in C++23, the command line, apps on ClowderOS, CPU and GPU |
| [The benchmark](design/benchmark.md) | What Caracal is timed against, and the outside code allowed for it |
| [Syntax](design/syntax.md) | The four symbols, indentation, `:=` and `=`, brackets |
| [Consts](design/consts.md) | `const`: what it may hold, who sees it, a script's variables in functions |
| [Long lines](design/lines.md) | How a line goes on to the next: brackets, operators, long `if` lines, piecewise functions |
| [Intervals](design/intervals.md) | Intervals `a .. b` and ranges `a .. b by c`: open ends, `in`, empty ones, their type; slices and `last` |
| [Tuples](design/tuples.md) | Several values in one: parts named or not, read, changed, compared, unpacked |
| [A struct as a tuple](design/struct-as-tuple.md) | A struct passing where a tuple with exactly its fields is expected |
| [Written lists](design/written-lists.md) | A list written in place taking the type it is given, element by element |
| [Functions](design/functions.md) | Defining with `:=`, any order, return types, untyped parameters |
| [Arguments](design/arguments.md) | A call's arguments by position and by name, and defaults |
| [One or several](design/one-or-many.md) | `T*` and `T+`: a function taking or giving back one thing or a list of them |
| [Functions as values](design/function-values.md) | Unnamed functions, `x => x^2`, and the variables they use |
| [Parameters](design/parameters.md) | What a function may do with what it is given: look, `mut`, `keep`, and the overlap rule |
| [Lists given back](design/returned-lists.md) | What a function gives back when it is a list: a look at one it was given, or a part of it |
| [Slices as inputs](design/slices-as-inputs.md) | `mut xs: slice List[i64]` takes a list or a slice and can't grow it |
| [Changing what is given back](design/given-back-to-change.md) | `middle(u)[0] = 99` changes `u`; `-> mut` and `-> mut slice` written |
| [Names and maths symbols](design/names.md) | How names are written (Greek, subscripts, primes), maths symbols and superscripts |
| [Numbers and units](design/numbers.md) | How a written number gets its type, units of measure |
| [Powers](design/powers.md) | `^`: whole and decimal powers, correctly rounded, the exponent's types |
| [Maths functions](design/maths.md) | `sqrt`, `sin`, `cos`, `floor`, `round`, `trunc`, `clamp`, the fast power: ties, what doesn't fit, negatives |
| [Comparisons](design/comparisons.md) | Numbers of different types and written numbers compared by true value; always-true warnings; whole lists; `<` on tuples and lists |
| [Wrapping](design/wrapping.md) | `wrap(...)`: whole-number sums that go round instead of stopping; written numbers inside it |
| [Arrays](design/arrays.md) | Whole-array maths, numpy style |
| [Choices](design/choices.md) | Choosing a value, `if c then a else b`: order, brackets, types, sides giving nothing |
| [Lists](design/lists.md) | Lists: an empty `[]`, literals, grids |
| [Index checks](design/index-checks.md) | When an index is checked, and the one test before a loop |
| [Sorting](design/sorting.md) | `xs.sort()` and `xs.sorted()` |
| [Taking out](design/taking-out.md) | `xs.remove(1)`, `xs.remove(last)`, `keepOrder = false`, the quick way, and `xs.removeWhere(x => x < 0)` |
| [Struct lists](design/struct-lists.md) | A struct's list of its blank's type: `Stack([1, 2])`, a waiting `Stack()` |
| [Printing lists](design/list-printing.md) | Short, long and huge lists, lists of structs, a grid's columns lined up |
| [Structs](design/structs.md) | Structs, methods and interfaces, no inheritance, `private`, reflection |
| [Calls](design/calls.md) | `x.f()` or `f(x)`, `xs.len()`, and which values have brackets |
| [Checks](design/checks.md) | `check` in a struct: after every build and every change, stopping as `assert` does |
| [Embedding](design/embedding.md) | `use body: Body`: the part's name, clashes, interfaces, passing, building |
| [Interfaces](design/interfaces.md) | Fitting one, `implements`, `ThisType`, what a function taking one may use |
| [Modules](design/modules.md) | One file is one module; `import` and `from … import`; layers |
| [Tests](design/tests.md) | `test` blocks that register themselves |
| [Plotting](design/plotting.md) | Our own plotting library |
| [Animations](design/animations.md) | A simulation shown moving |
| [An animation's shapes](design/shapes.md) | `line`, `circle`, `dots`, `box`, a coloured surface: sizes, colours, one or a list |
| [The live plot](design/live-plot.md) | What `animate` plots beside the picture while it runs |
| [A window](design/window.md) | A window to draw in: the program has the loop, nothing only for games built in |
| [Errors](design/errors.md) | Errors as values with Python's shape, `try`; the compiler's messages |
| [Lessons](design/lessons.md) | The "Learn Caracal" lessons: one short page a topic, tested examples |

---

## Still open

Each question stands on the [roadmap](../ROADMAP.md) as a "Decide" line at the step that needs it, in the same order as here. A new one gets its line there the same day.

### Phase 5: basic plots and animations

- *Plots:* line or dots, one curve's colour, several live plots beside one animation, and a live plot whose number of lines changes ([plotting](design/plotting.md), [the live plot](design/live-plot.md))

### Phase 6: everyday lists and functions

- **Ownership's open questions** ([research](research/OWNERSHIP.md), its last section), with these holes found in the decided rules (Dec 8 2026):
  - *Functions as values, `shared`:* the `mut` overlap rule covers one call's arguments only: not what a function value captured, or two `shared` names of one object (a slice, decided Dec 17 2026, [intervals](design/intervals.md)); with LLVM's `noalias` each would be a wrong program
  - *Functions as values, `shared`, arrays:* "big" is defined by lists, dictionaries, sets and text, so functions that own what they captured, `shared` fields and large fixed-size arrays aren't placed
  - *Phase 9, a type's own cleanup:* a struct holding only a file handle would be copied silently and closed twice
  - *Phase 12, notebooks:* "never used again" can't be known in a REPL or notebook, where a later cell may use `a` after `b := a`
- *Slices given back:* whether a function's body may tell that a `mut` call can't change its list's size, so `cell(u, 0) = cell(u, 1)` runs; until decided any `mut` call may, as only the first line counts ([parameters](design/parameters.md)); a first line saying `mut u: slice List[i64]` now can tell it
- *Comparing and sorting:* what `each xs in ys` means, with `x in xs`: anywhere in `ys`, or pair by pair ([comparisons](design/comparisons.md))
- *Comparing and sorting:* how a sort of tuples is told what to go by, as `<` gives them no order; where `nan` goes; whether equal elements keep their order ([sorting](design/sorting.md))
- *Taking out:* by value, `xs.remove(value = 3)`, and what it gives back; putting one in at a position ([research](research/TAKING_OUT.md))
- *Joining:* how two lists are joined, and a list of n equal values made, as `+` and `*` are maths: Python's `xs + ys` and `[0] * n` ([arrays](design/arrays.md))
- **Functions as values** ([research](research/FUNCTION_VALUES.md), its last section), the rest of them, among them whether a function passed as a value keeps its defaults (C++ and Swift drop them); what is an error until then: [functions as values](design/function-values.md)

### Phase 6: after lists

Those marked † come from an outside review of the roadmap, each researched at its own step (the user's choice, Dec 12 2026).

- *`min` and `max`:* with a `nan`, whether the answer is `nan` or the other number; more than two numbers, `min(a, b, c)`, and a list, `min(xs)` ([maths](design/maths.md))
- *Random numbers:* † which generator, the same seed every run or the clock's, one per thread or not, how a test fixes the seed
- *Random numbers:* the bit operators (`& | ~ << >>`) and how exclusive or is written, as `^` is a power

### Phase 7: bugs

- *Names:* whether a variable may be called `Window`, as a struct or a function may ([modules](design/modules.md)); today it may where its line starts with the name
- *Slices:* whether an empty one with written ends, `u[3 .. 2]`, warns as a loop does ([intervals](design/intervals.md)); until decided it does

### Phase 8: threads, `shared` and text

- *Threads:* † threads, parallel loops and tasks, before `shared`: whether its count must be safe between threads, which is slower, follows from them
- *Threads:* the allocator with threads, decided with concurrency (the user's choice, Dec 12 2026; until then the allocator gets nothing beyond what lists need, heap.md): Zig's shared slots, mimalloc's per-thread heaps with a per-chunk list for other threads' frees (which the per-chunk lists leave room for), or snmalloc's messages ([research](research/ALLOCATOR.md))
- *`weak`:* a "nothing" value ([names](design/names.md)), which a `weak` name needs once its object is gone
- *`shared`:* a list of mixed types, `List[HasArea]` as in Go, or a word marking the cost, as Swift's `any` ([research](research/STRUCTS.md))
- *Text:* formatting a printed number: asking for an exponent ([numbers](design/numbers.md)), numbers inside text; "easy" (the user's ask, Dec 2 2026)
- *Text:* a struct's own way of printing, and whether `use` lends such a hook, as it lends methods for interfaces (the user's choice, Dec 9 2026) ([embedding](design/embedding.md))
- *Complex numbers* and quaternions (the user's ask, Dec 4 2026): their notation (`3 + 4i` clashes with `i` the loop variable; Julia writes `im`, Python `4j`), types, `f32` forms for games, their maths and powers; small vectors and matrices (`vec3`, `mat4`) beside them. A real `^` stays real: `(-8.0)^(1/3)` is `nan`, a complex base asks for a complex root (Julia's way); researched first
- *Small questions,* which no other step needs:
  - Whether the first value of `if c then a else b` settles a function's type as a `return` above a call of itself does, so `fact(n) := if n < 2 then 1 else (n * fact(n - 1))` needs no `-> i64` ([functions](design/functions.md)); until decided it does
  - `->` between true or false and numbers (`(a < b) -> i64`, `n -> bool`): C and Python allow it, Rust only bool to number *(from memory)*; until decided it is `cant-convert`
  - A function that ends by calling itself, endlessly: at `-O2` LLVM makes it a loop, which hangs instead of running out of stack ([building](design/building.md))
  - A field's type from its default, `mass := 1.0`, or always written ([research](research/STRUCTS.md))
  - Unpacking a tuple by name (Julia's `(; high, low) = r`); Python's `/` and `*` marking parameters only unnamed or only named ([research](research/NUMBER_RULES.md))
  - Two operators with a blank that both take the same sides: refused where defined, or where used ([structs](design/structs.md)); until decided where used
  - Whether an interface may ask for `x in 0 .. 1` or `n -> T` ([interfaces](design/interfaces.md))
- *`caracal check`:* whether a program found in the cache gives its warnings again, as Cargo does *(from memory)*; until decided it gives none ([how](architecture/command-line.md))

### Phase 9: errors, modules and tests

- *A type's own cleanup:* how it is written ([memory](design/memory.md) decides when it runs)
- *Projects:* a project's settings file: its name and format
- *Projects:* how a project, and a script of one file, says which Caracal version it is written for ([research](research/LANGUAGE_VERSIONS.md))
- *Projects:* a warning for a public function in a project without `-> T`, like those for `raises` and parameter types, so a reader sees what comes out
- *`private`:* whether a struct with a private field can be built from another file, and whether printing shows it ([research](research/STRUCTS.md))
- *The formatter,* which writes these:
  - A comma after the last argument or element (`f(a, b,)`, `[1, 2,]`; Python allows it, handy when a call spans lines); until decided an error
  - Whether `:=` of a variable, `=` or a comma may end a line that goes on without brackets ([lines](design/lines.md)); until decided an error
  - `√x` without brackets: today only `√(x)` works, `√` being exactly `sqrt` ([names](design/names.md))
  - What "needs brackets" offers: the user's own code, `(i + 1) % n`, as [syntax](design/syntax.md) quotes, or letters, `(a + b) % c`, as built

### Phase 10 and later

- *Arrays:* the maths grid `d[i, j]`: its type's name, and whether it always prints as a table ([lists](design/lists.md), [printing](design/list-printing.md))
- *Arrays:* `x.column`, `x.row` and `R.T` have no brackets ([arrays](design/arrays.md)), but a later rule gives every calculation its brackets ([calls](design/calls.md)): which holds
- *Arrays:* a loop inside brackets, `sum(s.area() for s in shapes)`, used in one example ([functions](design/functions.md))
- *Arrays:* a list given to a blank, `double[T: Numeric](x: T)`: per element, or whole as `T` ([arrays](design/arrays.md))
- *Arrays:* large arrays of a fixed size: whether there are any, and if so moved or copied ([memory](design/memory.md))
- *Arrays:* a decimal range by its number of points (numpy's `linspace`) ([research](research/NUMBER_RULES.md))
- *Arrays:* a pipe, `data |> clip(0, 1) |> smooth(3)` meaning `smooth(clip(data, 0, 1), 3)`, for chains of plain functions: weighed once lists give real chains ([research](research/METHOD_CALL_SYNTAX.md))
- *Arrays:* † the order `sum` adds an array in: left to right, in lanes of a fixed order (repeats exactly, but its last digits may differ from left to right's), or free
- *Arrays:* † where linear algebra, FFT and ODE solvers come from: our own, calling C (LAPACK), or the Python bridge
- *Plotting:* † reading CSV and perhaps `.npy` files before it
- *Plotting:* how a function of the system, such as Windows' for opening a window, is declared and called from Caracal, and what the compiler can check
- *Plotting:* whether the processor or the graphics card works out the pixels, for millions of points live ([plotting](design/plotting.md))
- *A window:* how it, its colours and its keys are written; whether it moves to the standard library once there is `import` ([window](design/window.md))
- *Plotting:* text on the axes: letters drawn by us from a font, or by Windows
- *Standard library:* calling C: how Caracal calls a C library such as NVIDIA's Vulkan driver, which ClowderOS's apps and compositor need, while its own library stays free of C; by phase 15
- *Dictionaries:* whether every struct hashes by itself, as it compares and prints ([research](research/STRUCTS.md))
- *Units of measure:* new units, units in parameter types, angles ([numbers](design/numbers.md))
- *One source for CPU and GPU:* the GPU call's spelling; the word for a struct whose fields lie exactly as asked, for the GPU and C ([building](design/building.md))
- *Before the first public release:* whether the compiler keeps compiling old versions, or only converts them ([research](research/LANGUAGE_VERSIONS.md))
