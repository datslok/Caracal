# Docs

| Doc | What it holds |
|---|---|
| [DESIGN.md](DESIGN.md) | The language as decided so far: what Caracal is for, the topics, what's still open |
| [design/building.md](design/building.md) | How it's built: LLVM, the C++23 compiler, the command line, ClowderOS, CPU and GPU |
| [design/benchmark.md](design/benchmark.md) | What Caracal is timed against, and the outside code allowed for it |
| [design/memory.md](design/memory.md) | Memory: ownership, moves, `.copy()`, borrows for a call, `shared`, `weak`, arenas |
| [design/plain-names.md](design/plain-names.md) | Plain names: `first := ships[0]` once `ships[0]` changes, small or big; what is still open about it |
| [design/heap.md](design/heap.md) | The heap: Caracal's own allocator, block sizes, the test build's checks, the leak report |
| [design/syntax.md](design/syntax.md) | Syntax: symbols, indentation, definitions, brackets |
| [design/consts.md](design/consts.md) | Consts: what one may hold, who sees it, structs in one |
| [design/lines.md](design/lines.md) | Long lines: brackets, an operator with an indent, long `if` lines, piecewise functions |
| [design/function-values.md](design/function-values.md) | Functions as values: unnamed ones, `x => x^2`, and the variables they use |
| [design/intervals.md](design/intervals.md) | Intervals and ranges: `..`, open ends, `by`, `in`, empty ones, their type; slices and `last` |
| [design/tuples.md](design/tuples.md) | Tuples: parts named or not, read, changed, compared, unpacked |
| [design/struct-as-tuple.md](design/struct-as-tuple.md) | A struct passing where a tuple with exactly its fields is expected, a `Vec2` as a point |
| [design/written-lists.md](design/written-lists.md) | A list written in place taking the type it is given, element by element: `ns: List[f64] = [n, n]` |
| [design/functions.md](design/functions.md) | Functions: `:=`, any order, return types, untyped parameters |
| [design/one-or-many.md](design/one-or-many.md) | `T*` and `T+`: a function taking or giving back one thing or a list of them |
| [design/arguments.md](design/arguments.md) | A call's arguments: names by name, positions by position, defaults |
| [design/parameters.md](design/parameters.md) | Parameters: look, `mut`, `keep`, and the overlap rule |
| [design/returned-lists.md](design/returned-lists.md) | Lists given back by functions: a look at one it was given, or a part of it |
| [design/slices-as-inputs.md](design/slices-as-inputs.md) | Slices given to functions that change them: `mut xs: slice List[i64]`, a written `mut xs: List[i64]` refusing them, and the body telling where no type is written |
| [design/given-back-to-change.md](design/given-back-to-change.md) | Changing what a function gives back, `middle(u)[0] = 99`; `-> mut` and `-> mut slice` written |
| [design/names.md](design/names.md) | Names and maths symbols |
| [design/numbers.md](design/numbers.md) | Numbers and units of measure |
| [design/powers.md](design/powers.md) | Powers, `^`: whole and decimal, correctly rounded, the exponent's types |
| [design/maths.md](design/maths.md) | Maths functions: `round`'s ties, decimals that don't fit a whole number, `sqrt` of negatives and complex roots |
| [design/comparisons.md](design/comparisons.md) | Comparisons between numbers of different types |
| [design/sorting.md](design/sorting.md) | Sorting: `xs.sort()` and `xs.sorted()` |
| [design/taking-out.md](design/taking-out.md) | Taking elements out of a list: `xs.remove(1)`, `xs.remove(last)`, `xs.removeWhere(x => x < 0)` |
| [design/wrapping.md](design/wrapping.md) | `wrap(...)`: whole-number sums that go round instead of stopping the program |
| [design/arrays.md](design/arrays.md) | Whole-array maths |
| [design/choices.md](design/choices.md) | Choosing a value, `if c then a else b`: order, brackets, types, sides giving nothing |
| [design/lists.md](design/lists.md) | Lists: an empty `[]`, literals, grids |
| [design/index-checks.md](design/index-checks.md) | Index checks: every index is checked, a loop's all at once before it where they fit |
| [design/struct-lists.md](design/struct-lists.md) | A struct's list of its blank's type: `Stack([1, 2])`, a waiting `Stack()` |
| [design/list-printing.md](design/list-printing.md) | Printing lists: short, long and huge ones, lists of structs, a grid's columns lined up |
| [design/structs.md](design/structs.md) | Structs and methods |
| [design/calls.md](design/calls.md) | Calls: `x.f()` or `f(x)`, `xs.len()`, a field or a method with brackets |
| [design/checks.md](design/checks.md) | Checked values, `check` in a struct: after every build and every change |
| [design/embedding.md](design/embedding.md) | Embedding, `use body: Body`: the part's name, clashes, interfaces |
| [design/interfaces.md](design/interfaces.md) | Interfaces: fitting one, and what a function taking one may use |
| [design/modules.md](design/modules.md) | Modules and imports |
| [design/tests.md](design/tests.md) | Tests |
| [design/plotting.md](design/plotting.md) | Plotting |
| [design/animations.md](design/animations.md) | Animations: `animate`, `animateAll`, their settings, how they end |
| [design/shapes.md](design/shapes.md) | An animation's shapes: units and pixels, colours left out, `dots`, `box`, a coloured surface, one or a list |
| [design/live-plot.md](design/live-plot.md) | The live plot beside an animation: `plot`, several lines, `PlotSettings` with bounds and `follow`, the numbers along its axes |
| [design/window.md](design/window.md) | A window to draw in: the program has the loop; what is still open |
| [design/errors.md](design/errors.md) | Errors |
| [design/lessons.md](design/lessons.md) | Lessons: one short page a topic, output blocks checked by tests |
| [learn/01-first-program.md](learn/01-first-program.md) | Lesson 1: running a program, `print`, sums, decimals |
| [learn/02-variables.md](learn/02-variables.md) | Lesson 2: variables, `:=`, `=` and `+=`, whole numbers and decimals |
| [learn/03-functions.md](learn/03-functions.md) | Lesson 3: functions, `return`, the Fibonacci numbers slow and fast |
| [learn/04-tuples.md](learn/04-tuples.md) | Lesson 4: two answers from one function, unpacking, named parts, `a, b = b, a` |
| [learn/05-choices.md](learn/05-choices.md) | Lesson 5: `if`, `elif`, `else`, `if c then a else b` |
| [learn/06-loops.md](learn/06-loops.md) | Lesson 6: `for`, `while`, `break`, `continue` |
| [learn/07-errors.md](learn/07-errors.md) | Lesson 7: reading a message, a typo, a run-time error |
| [learn/08-maths.md](learn/08-maths.md) | Lesson 8: `sqrt`, `sin`, `cos`, rounding, `clamp` |
| [learn/09-tables.md](learn/09-tables.md) | Lesson 9: `print` of several values, `decimals` and `width` |
| [learn/10-lists.md](learn/10-lists.md) | Lesson 10: a list's values, `append`, `remove`, `last`, a loop over it, an index out of range |
| [learn/11-copies.md](learn/11-copies.md) | Lesson 11: the ship of Theseus: a plain name, `mut`, `.copy()`, and a list handed over |
| [learn/12-slices.md](learn/12-slices.md) | Lesson 12: a part of a list, `train[1 .. 3]`, changing it, `mut xs: slice List[i64]`, why it can't grow |
| [learn/13-functions-as-values.md](learn/13-functions-as-values.md) | Lesson 13: giving a function to a function, `x => x^2`, the variables it keeps |
| [learn/14-structs.md](learn/14-structs.md) | Lesson 14: your own types, fields, printing, `==`, methods and `mut` |
| [learn/15-operators.md](learn/15-operators.md) | Lesson 15: `+`, `*` and `<` on your own types, each order its own line |
| [learn/16-interfaces.md](learn/16-interfaces.md) | Lesson 16: interfaces, `implements`, a field asked for, `ThisType` |
| [learn/17-blanks.md](learn/17-blanks.md) | Lesson 17: `[T: Ordered]`, `Pair[T]`, a method's `where` |
| [MISTAKES.md](MISTAKES.md) | Mistakes in Claude's work that can still happen, each counted; at 3, a rule, skill or hook against it |
| [MISTAKES_FIXED.md](MISTAKES_FIXED.md) | Mistakes a hook, check, test or compiler now stops, and which one |
| [research/LANGUAGE_PLAN.md](research/LANGUAGE_PLAN.md) | Research plan: how other languages solved the same problems |
| [research/FACT_CHECK.md](research/FACT_CHECK.md) | The design docs' claims about other languages, each checked with a source |
| [research/RUNTIME_OBJECTS.md](research/RUNTIME_OBJECTS.md) | The runtime as machine code made once: how Rust, Go, Zig, Swift, Odin, Julia and Roc ship theirs; what lld takes; what it won for decimals and `sin` |
| [research/STACK_OVERFLOW.md](research/STACK_OVERFLOW.md) | Running out of stack: how Rust, Go, .NET, Python, Julia, Zig and Nim notice and report it; Windows and Linux mechanics; measured |
| [research/NUMBER_RULES.md](research/NUMBER_RULES.md) | Number rules: overflow and its cost, wrapping, conversions, powers, `const`, ranges, untyped parameters, tuples |
| [research/NAMED_ARGUMENTS.md](research/NAMED_ARGUMENTS.md) | Named arguments and defaults: order, evaluation order, where defaults may stand, how they compile |
| [research/UNTYPED_PARAMETERS.md](research/UNTYPED_PARAMETERS.md) | Building untyped parameters: what keys a copy, uncalled bodies, errors and warnings inside copies, limits, size |
| [research/TUPLES.md](research/TUPLES.md) | Building tuples: one part by position, printing, comparing, swap by unpacking, nesting, wrong counts, the nested-copies limit, LLVM |
| [research/STRUCTS.md](research/STRUCTS.md) | Structs as a user sees them: building one, operators, `==` and printing, methods, generic structs, interfaces, embedding, messages |
| [research/METHOD_CALL_SYNTAX.md](research/METHOD_CALL_SYNTAX.md) | `x.f()` finding a free `f(x)` (UFCS): D, Nim, Koka, Rust, C++'s proposals, extension methods, pipes; the options |
| [research/OWN_MATHS_FUNCTIONS.md](research/OWN_MATHS_FUNCTIONS.md) | Maths functions on your own types, `sqrt(z)`, `abs(v)`: Julia, Python, Rust, Swift, Mojo, Nim, C++; the options |
| [research/BLANK_DEFAULTS.md](research/BLANK_DEFAULTS.md) | A default for a `T`, `value: T = 0`: Swift, Julia, C++ and Rust |
| [research/BLANKS_IN_FUNCTION_TYPES.md](research/BLANKS_IN_FUNCTION_TYPES.md) | A `T` in a function's type, `f: () -> T`: a `T` that is nothing, an unnamed function first; Rust, Swift, Kotlin, C++, TypeScript |
| [research/EMBEDDING.md](research/EMBEDDING.md) | `use Body`: Go, Odin, Jai, Zig, Kotlin, V, C11; clashes, interfaces, the part's name, building |
| [research/STRUCT_BLANKS.md](research/STRUCT_BLANKS.md) | Structs with a blank, `Pair[T]`: how others build them, and the plan |
| [research/LIST_BRANCHES.md](research/LIST_BRANCHES.md) | A list started empty in one branch, its type known from another or after the `if`: Rust, Swift, Caracal today |
| [research/LOOKS.md](research/LOOKS.md) | Changing a plain loop's variable in seven languages, how long a look lasts in Hylo, when a changed struct is checked again |
| [research/LISTS.md](research/LISTS.md) | Building `List[T]`: layout, growth, memory with no C library, index checks, literals, freeing, leak reports, printing, bools |
| [research/LIST_ROOM.md](research/LIST_ROOM.md) | A list's room in eight languages: `reserve` a total or more, exact or rounded, `clear`, shrinking |
| [research/LIST_LOOPS.md](research/LIST_LOOPS.md) | Looping over a list in seven languages: what growing it inside its own loop does, and what it costs |
| [research/LIST_PRINTING.md](research/LIST_PRINTING.md) | Printing a list of structs: one line or a line an element, in six languages and libraries |
| [research/ALLOCATOR.md](research/ALLOCATOR.md) | Our own allocator: the system's page calls, Zig's slabs, mimalloc, Odin's draft, catching double frees; the options |
| [research/LEAK_STACKS.md](research/LEAK_STACKS.md) | Where a leaked block was made: Zig's, ASan's and Odin's records; a stack's cost on Windows, measured; the options |
| [research/GENERICS.md](research/GENERICS.md) | Generics: a function checked where it is written, what stands for `T`, printing, `==` and written numbers on a `T` |
| [research/ORDERED.md](research/ORDERED.md) | Ordering your own types: what `<` gives in other languages, the two ways to make `<=`, `nan` |
| [research/CONDITIONAL_VALUES.md](research/CONDITIONAL_VALUES.md) | `if c then a else b`: which comes first, how far each side reaches, several in a row, the two types, what runs |
| [research/UNFINISHED_LINES.md](research/UNFINISHED_LINES.md) | A long line going on to the next without brackets: the operator last or first, a forgotten indent; a struct built from an indented block, left out |
| [research/FUNCTION_VALUES.md](research/FUNCTION_VALUES.md) | Functions as values, `x => x^2`: what a captured variable means, kept or only called, cost, syntax |
| [research/OWNERSHIP.md](research/OWNERSHIP.md) | Ownership in detail: keeping an argument, when values are freed, moves, passing, the `mut` overlap rule |
| [research/STRUCTS_IN_LLVM.md](research/STRUCTS_IN_LLVM.md) | Structs in LLVM: fields, attributes such as `noalias`, copying without a C library, field order |
| [research/LIST_PARAMETERS.md](research/LIST_PARAMETERS.md) | Lists passed to functions: moved out of a `mut` parameter, looked at and changed inside one call |
| [research/RETURNED_LISTS.md](research/RETURNED_LISTS.md) | A function giving back one of its big inputs, `biggest(a, b)`, in six languages: a look, a copy or an error |
| [research/CONSTANTS.md](research/CONSTANTS.md) | The type a `const` has: Go's, Odin's and Zig's untyped constants |
| [research/POWERS.md](research/POWERS.md) | Powers: LLVM libc's correctly rounded `pow`, a decimal to a whole power, mixed types, overflow, special cases |
| [research/SMALL_POWERS.md](research/SMALL_POWERS.md) | Small whole powers of our own, `x³` to `x⁸`: the method, how sure it is, how far up it stays quicker |
| [research/CHECKS_COST.md](research/CHECKS_COST.md) | What index and overflow checks cost, row by row; the promise to LLVM and one test in front of a loop, tried on a copy of the drum's and in Caracal |
| [research/NO_OVERLAP.md](research/NO_OVERLAP.md) | Telling LLVM what can't overlap, by name (`noalias`), number type or list: what each gains, where it could break |
| [research/WHY_CPP_IS_QUICKER.md](research/WHY_CPP_IS_QUICKER.md) | The benchmark's four rows that lose to C++, each reason tested: checks, FMA, rows looked up again at every point |
| [research/GAME_WINDOW.md](research/GAME_WINDOW.md) | A window, keys and squares for snake: who has the loop in raylib, LÖVE and Pygame Zero, what is asked of Windows, scaled screens, tests with no window seen, a busy program |
| [research/WINDOW_SHAPES.md](research/WINDOW_SHAPES.md) | Smooth lines and filled circles: how seven drawing tools write them, colour and thickness, smooth edges by distance, a place as numbers or a point tried in Caracal |
| [research/ONE_OR_A_LIST.md](research/ONE_OR_A_LIST.md) | A function taking one thing or a list of them, for `draw`: four languages and matplotlib, overloads, two spellings |
| [research/LONG_LIVE_PLOT.md](research/LONG_LIVE_PLOT.md) | Drawing a live plot of very many points: ways of thinning tried on a phase portrait, with times; how an axis grows; what following costs |
| [research/CHANGING_LINES.md](research/CHANGING_LINES.md) | A live plot whose number of lines changes while it runs: LabVIEW, MATLAB, NetLogo; a pendulum taken out, tried three ways |
| [research/PLOTS.md](research/PLOTS.md) | How a plot is written: who keeps a live plot's points in five tools, the pendulum beside its plot tried both ways, what many points cost |
| [research/TRAILS.md](research/TRAILS.md) | Trails behind moving things: who keeps them in four tools, the planets tried with none, all and the newest year, why one point a picture is too few |
| [research/COLOURED_SURFACES.md](research/COLOURED_SURFACES.md) | A grid of numbers shown as colours: what four tools are given, where it lies, its first row; the drum and the slits tried three ways; what it costs |
| [research/WRITTEN_LISTS.md](research/WRITTEN_LISTS.md) | Does a written list convert its elements to the type it is given: C#, Java, Go, Rust, C++, Swift; what Caracal did before |
| [research/STRUCT_AS_TUPLE.md](research/STRUCT_AS_TUPLE.md) | May a `Vec2` pass where `(x: f64, y: f64)` is expected: Go, TypeScript, D, Scala, C#, Swift, Nim, Zig; what Caracal does today; what follows from decided rules |
| [research/RANGES.md](research/RANGES.md) | Ranges as values: what Rust, Swift, Kotlin, Julia, Python, Nim, Groovy and Raku store; `in`, length, equality, printing |
| [research/COMPARISONS.md](research/COMPARISONS.md) | Comparing numbers of two types by true value: Swift's mixed integers, Python's int against float |
| [research/COMPARING_LISTS.md](research/COMPARING_LISTS.md) | `xs == ys` as one answer or one per element: Julia, Swift, numpy, Rust, Nim, MATLAB; where the talk with the user stands |
| [research/SORTING.md](research/SORTING.md) | Sorting lists: in place or a new one, what to go by, largest first, nan, equal elements: Python, Julia, Rust, Swift, Kotlin |
| [research/TAKING_OUT.md](research/TAKING_OUT.md) | Taking elements out of a list, and putting one in: the last, by position, by value, by a test, in seven languages |
| [research/NUMBER_TYPES.md](research/NUMBER_TYPES.md) | Number types: negating an unsigned number, printing an f32, decimals worked out while compiling |
| [research/TO_CHECK.md](research/TO_CHECK.md) | Claims made from memory, still waiting for a source |
| [research/TO_CHECK_RESEARCH.md](research/TO_CHECK_RESEARCH.md) | The same for the claims the research files make |
| [research/COMPARE_SWIFT_RUST.md](research/COMPARE_SWIFT_RUST.md) | Swift and Rust: ownership done two ways, why Swift added views that outlive a call |
| [research/COMPARE_MOJO_CODON.md](research/COMPARE_MOJO_CODON.md) | Mojo and Codon: Python's feel compiled, and the decisions they reversed |
| [research/COMPARE_JULIA_NIM.md](research/COMPARE_JULIA_NIM.md) | Julia and Nim: arrays, first-run latency, Nim's move from GC to ARC/ORC |
| [research/COMPARE_ODIN_JAI_ZIG.md](research/COMPARE_ODIN_JAI_ZIG.md) | Odin, Jai and Zig: arenas, own back ends, system calls without libc |
| [research/COMPILER_LAYOUT.md](research/COMPILER_LAYOUT.md) | How Carbon, Clang, Swift, Zig, Rust and Odin split their compilers into layers |
| [research/LEXER.md](research/LEXER.md) | The lexer: Carbon's and Zig's tokens, Python's indentation, Unicode names and NFC, number literals |
| [research/NFC.md](research/NFC.md) | NFC: the algorithm, Unicode 18.0 measured, how Julia, Rust, Go and ICU store it, the test file, pitfalls |
| [research/PARSER_AND_ERRORS.md](research/PARSER_AND_ERRORS.md) | The parser without recursion, precedence, recovery, checking the first slice, error messages and their tests |
| [research/PRECEDENCE.md](research/PRECEDENCE.md) | Carbon's operator order cell by cell against Python's, for Caracal's precedence table |
| [research/COLUMNS.md](research/COLUMNS.md) | What the column in `file:line:column` counts: bytes, characters, width or UTF-16, tool by tool |
| [research/CHECKER.md](research/CHECKER.md) | The checker: a name defined again, non-boolean conditions, a script's variables in functions, return types worked out |
| [research/CALL_STACK.md](research/CALL_STACK.md) | A run-time error's call stack: capturing it on Windows, Go's table, Rust's and Zig's debug files, Swift's helper, LLVM's symbolizer, the options |
| [research/LOWERING.md](research/LOWERING.md) | Lowering: run-time errors elsewhere, overflow checks in LLVM, floored division, a `for` loop's last round |
| [research/PRINT_DECIMALS.md](research/PRINT_DECIMALS.md) | Printing decimals: other languages' printed forms, runtime code without libc, Schubfach and its rivals, `floor` and `fmod` |
| [research/DIAGNOSTICS_FORMS.md](research/DIAGNOSTICS_FORMS.md) | Printing messages: rustc's JSON, fixes and their sureness, SARIF, error limits, colour on Windows |
| [research/RUN_COMMAND.md](research/RUN_COMMAND.md) | `caracal run` and `build`: where the .exe goes, the fingerprint, cleaning the cache, timeouts, Ctrl-C, exit codes |
| [research/COMPILE_TIME.md](research/COMPILE_TIME.md) | Measuring compile time: Clang's reports and timeline, LLVM's profiler, rustc-perf, Zig, Go's compilebench |
| [research/LESSONS.md](research/LESSONS.md) | Lessons: how Rust, Go, Gleam, w3schools and Python shape them, how docs' code is tested, PRIMM |
| [research/BACKEND_WINDOWS.md](research/BACKEND_WINDOWS.md) | LLVM to a Windows .exe with no C library: objects, runtime helpers, lld, determinism, `caracal run`, printing numbers |
| [research/BLOCK_HEADERS.md](research/BLOCK_HEADERS.md) | How a block's first line ends: Python's colon and its reason, CoffeeScript, F#, Lua, Nim, Ruby |
| [research/ERROR_HANDLING_FORMS.md](research/ERROR_HANDLING_FORMS.md) | A failing call and its handler: Swift's `do`/`try`, Zig's `catch`, Rust's `?`, Odin, Go, Mojo |
| [research/CHOICE_OF_NOTHING.md](research/CHOICE_OF_NOTHING.md) | An `if`/`else` whose sides give nothing, as a function's body: Rust, F#, Kotlin, Scala, Swift |
| [research/BOOLEANS.md](research/BOOLEANS.md) | True and false: the type's name and values in eight languages, printing, `i1` and `i8` in LLVM |
| [research/EVERY_TYPE_TEST.md](research/EVERY_TYPE_TEST.md) | Testing every operation on every type: Go's generator, Swift's templates, Csmith |
| [research/LANGUAGE_VERSIONS.md](research/LANGUAGE_VERSIONS.md) | Changing the language without breaking old programs: Rust's editions, Go, Swift, Zig, Python 2 to 3 |
| [research/PARALLEL_TESTS.md](research/PARALLEL_TESTS.md) | Running the tests several at once: measured here, gtest-parallel, lit, CTest and nextest, what our tests share |
| [research/COMBINATION_GROWTH.md](research/COMBINATION_GROWTH.md) | Keeping a table of every combination affordable: NIST's covering arrays, grouping cases, running only when the code changed |
| [research/RANDOM_PROGRAMS.md](research/RANDOM_PROGRAMS.md) | Random programs compared with another language's: Csmith, YARPGen, Rustlantis, Dafny's and Wasmtime's runs before a merge |
| [research/HOOK_COUNTS.md](research/HOOK_COUNTS.md) | Counting what the hooks block: what Claude Code offers, the first look at the numbers, the plan |
| [research/BLIND_READER.md](research/BLIND_READER.md) | A fresh agent predicts from a design rule alone, then the compiler is compared: why, the plan, its trial, and the table for waiting lists |
| [research/RECORDED_PASS.md](research/RECORDED_PASS.md) | A merge needs a recorded pass of the very files it brings: how git's own project, bors and GitHub do it, and what git's hooks see |
| [research/MATHS_FUNCTIONS.md](research/MATHS_FUNCTIONS.md) | Maths functions: rounding ties, decimals to whole numbers, `sqrt` of negatives, `sin` and `cos` correctly rounded and measured, `clamp`, the fast power, imports |
| [research/NUMBER_TABLES.md](research/NUMBER_TABLES.md) | Numbers in tables: digits after the dot, lined-up columns, how other languages spell both |
| [research/FROM_SIBLINGS.md](research/FROM_SIBLINGS.md) | What Caracal takes from Mewton, Ocelot and ClowderOS: rules, tools, their mistakes |
| [research/READING_THROUGH_NAMES.md](research/READING_THROUGH_NAMES.md) | `first := ships[0]`, then `ships[0]` changed: the old value when a `Ship` is small, the new one when it holds a list; what was run and timed |
| [research/SHIP_OF_THESEUS.md](research/SHIP_OF_THESEUS.md) | The idea behind lesson 11, on `.copy()` and `mut`, with its first draft: the ship that sails on, or the ship as it was |
| [research/WRITTEN_MUT_PLAN.md](research/WRITTEN_MUT_PLAN.md) | How `-> mut List[i64]` and `-> mut slice List[i64]` were built, following `-> look`, step by step |
| [research/PLAIN_NAMES_PLAN.md](research/PLAIN_NAMES_PLAN.md) | How the plain names' error and check are to be built in the checker, in three steps |
| [research/PROGRESS_WINDOW.md](research/PROGRESS_WINDOW.md) | Every heavy run shown in a window with a bar, as in GameEngine: how it does it, and the plan here |
| [research/ROADMAP_SHAPE.md](research/ROADMAP_SHAPE.md) | How others keep a plan and its finished work apart: language projects, projects built with AI agents, plain text task lists |
| [research/ERROR_RECEIPTS.md](research/ERROR_RECEIPTS.md) | Error values that prove a message was told: Rust's `ErrorGuaranteed` and delayed bugs, Swift's fallback message, Clang |
| [architecture/personal-check.md](architecture/personal-check.md) | How the personal-info check in git's hooks works |
| [architecture/random-programs.md](architecture/random-programs.md) | Random programs run in Caracal and in Python and compared, for lists freed wrongly |
| [architecture/benchmark.md](architecture/benchmark.md) | The examples timed in Caracal, C++, Python and numpy |
| [architecture/recorded-pass.md](architecture/recorded-pass.md) | A merge into `main` needs the suite's recorded pass on its very files: what counts, git's hooks, going without |
| [architecture/docs-check.md](architecture/docs-check.md) | How the docs check works: budgets, paths, the index, layers, the clock, repeats |
| [architecture/build.md](architecture/build.md) | How the compiler is built: CMake, Ninja, the presets, the tools' versions |
| [architecture/progress-window.md](architecture/progress-window.md) | The window showing how far along builds and other slow commands are: its starter, the lines telling progress, the bar |
| [architecture/testing.md](architecture/testing.md) | How the tests work: the framework, running them, `visible_tests.ps1`, the progress bar |
| [architecture/every-use.md](architecture/every-use.md) | The table test of every two uses of places on one line: its places, rules, parts, large structs, cost |
| [architecture/every-change.md](architecture/every-change.md) | The table test changing a struct with a `check` in every way: its places, changes, how checks print |
| [architecture/every-call.md](architecture/every-call.md) | The table test of calls: every two kinds of parameter, each given in every way; its states, forms, wrong kinds, cost |
| [architecture/waiting-table.md](architecture/waiting-table.md) | The table test of a list waiting for its type, reached and used in every way: its rules, twins, known gaps |
| [architecture/test-runner.md](architecture/test-runner.md) | How `tests.exe` runs tests in helpers, eight at once, and what a timed-out one was waiting for |
| [architecture/command-line.md](architecture/command-line.md) | How caracal reads its command line: --set, aliases, the settings visitor |
| [architecture/foundations.md](architecture/foundations.md) | How the compiler's foundations work: indices, interning, positions, source files, messages |
| [architecture/compiling.md](architecture/compiling.md) | How a .car file becomes an .exe: the lexer, parser, checker, lowering, LLVM and lld |
| [architecture/lexer.md](architecture/lexer.md) | The lexer: tokens, blocks and brackets, names, numbers, operators and superscripts, its speed |
| [architecture/parser.md](architecture/parser.md) | The parser: the flat tree and its shapes, lines and blocks, the shunting yard and operator table, recovery, its speed |
| [architecture/checker.md](architecture/checker.md) | The checker: the passes, one binding per name, did you mean, types, returns, its speed |
| [architecture/calls.md](architecture/calls.md) | Calls in the checker: arguments matched, defaults filled in, a copy per argument types, the bodies' order |
| [architecture/program.md](architecture/program.md) | The checked program: plain data, a body's flat run of instructions, blocks, `elif`, short-circuits, locals, the script |
| [architecture/last-uses.md](architecture/last-uses.md) | Where a list is freed: its last use on every path, loops, skipped code, the cost |
| [architecture/structs.md](architecture/structs.md) | Structs in the checker: a type of its own, built by a call's rules, its fields, `==`, its messages |
| [architecture/methods.md](architecture/methods.md) | Methods and `mut` parameters: calls on a struct, changes by address, the overlap rule, reading left to right |
| [architecture/generics.md](architecture/generics.md) | Generics: how `[T: Adds]` is read, and how a call knows what `T` is |
| [architecture/interface-check.md](architecture/interface-check.md) | A function taking an interface checked where it is written: placeholders, scratch copies |
| [architecture/interfaces.md](architecture/interfaces.md) | Interfaces: how a call knows its argument fits, `ThisType`, `implements` |
| [architecture/struct-blanks.md](architecture/struct-blanks.md) | Structs with blanks: each kind, `Pair[f64]`, a type and a definition of its own |
| [architecture/embedding.md](architecture/embedding.md) | Embedding: `use motion: Body`, reading through the part, building by lent fields, the warning |
| [architecture/own-operators.md](architecture/own-operators.md) | Operators on your own types: read as functions, found by their sides' types, `==` by hand |
| [architecture/large-structs.md](architecture/large-structs.md) | Large structs: passed by address, when a read is a copy, where results go, the measured limits |
| [architecture/field-order.md](architecture/field-order.md) | A struct's fields sorted in memory where that is smaller: the one place deciding it, how a part finds its field, the GPU later |
| [architecture/number-promise.md](architecture/number-promise.md) | LLVM told that writing a number never changes a list's address or length, nor a number of another type: which reads and writes are marked, why it is safe |
| [architecture/no-overlap.md](architecture/no-overlap.md) | LLVM told that what a function is given by its address is reached no other way (`noalias`): why it holds, what must keep it |
| [architecture/checks-ahead.md](architecture/checks-ahead.md) | One test before a loop, then a copy without index checks: which loops, how it asks, its settings |
| [architecture/consts.md](architecture/consts.md) | `const` in the checker: worked out, kept without instructions, used as if written there |
| [architecture/looks.md](architecture/looks.md) | Looks that change: an element's or a field's name, and what may not happen while it is used later |
| [architecture/list-equality.md](architecture/list-equality.md) | Whole lists by `==` and `<`: the hidden function per pair of types, the lengths checked first, written lists and `[]`, chains |
| [architecture/lists.md](architecture/lists.md) | Lists in the checker: made, read, changed, appended to, and an empty one waiting for its type |
| [architecture/taking-out.md](architecture/taking-out.md) | How `xs.remove(i)` is built, `last` in its brackets, and `xs.removeWhere(f)` |
| [architecture/returned-lists.md](architecture/returned-lists.md) | Lists given back by functions: new ones handed over, a `return []` waiting for its type, and an input, or a part of one, as a look |
| [architecture/animate.md](architecture/animate.md) | `animate`, `animateAll` and their shapes: `animate.car` joined to a program, whose own names win, the loop, the views' places, how it ends |
| [architecture/desktop-window.md](architecture/desktop-window.md) | The window on the screen, `Window(480, 480)`: `window.car` joined to a program, a frame, its keys and beat, tested unseen |
| [architecture/windows.md](architecture/windows.md) | Slices, `u[1 .. 3]`, "windows" in the code: parsed, a look at its list, its ends checked while running, given to functions and back |
| [architecture/tuples.md](architecture/tuples.md) | Tuples in the checker: made, read, changed, their types and `==`, unpacking, several changed at once |
| [architecture/blind-reader.md](architecture/blind-reader.md) | The blind reader's script: what it cuts out of the design rules, and how the predictions are kept, run and compared |
| [architecture/roadmap.md](architecture/roadmap.md) | How finished roadmap steps move to their phase's file, and "Now" is written |
| [architecture/syntax-move.md](architecture/syntax-move.md) | How the syntax move script rewrites old block headers and parameters once, and keeps them out of the docs |
| [architecture/format-check.md](architecture/format-check.md) | How the format check keeps every C++ file matching `.clang-format` |
| [architecture/allocator.md](architecture/allocator.md) | The allocator: quarter-step sizes, chunks and their free lists, three kinds, spares, the test build's checks, Windows' pages |
| [architecture/runtime.md](architecture/runtime.md) | The runtime: freestanding C++ built twice (clang's bitcode for programs, GCC for the compiler), merged on use |
| [architecture/one-or-many.md](architecture/one-or-many.md) | How `T*` works: one thing made a list of one, where, and what isn't built |
| [architecture/function-values.md](architecture/function-values.md) | How functions as values work: reading `=>`, the value's type, kept variables, written types, the warning |
| [architecture/unicode.md](architecture/unicode.md) | How Unicode's tables are downloaded and generated: name classes, NFC, look-alikes |
| [architecture/hook-counts.md](architecture/hook-counts.md) | How often each hook rule blocked, asked or reminded: the page on this computer, its log, the answers of before, what counts as what |
| [architecture/hooks.md](architecture/hooks.md) | How the Claude Code hooks work: forbidden flags, the branch flow, the roadmap line, docs reminders, Claude's runs |
| [LAYOUT.md](LAYOUT.md) | The compiler's source folders and their layers, base to driver |
| [BUILDLOG.md](BUILDLOG.md) | Each step's story: why, what was tried, what the plants caught |
| [buildlog/phase-1.md](buildlog/phase-1.md) | The build log's part for phase 1, tooling |
| [buildlog/phase-2.md](buildlog/phase-2.md) | The build log's part for phase 2, the first program |
| [buildlog/phase-3-part-1.md](buildlog/phase-3-part-1.md) | The build log's first part for phase 3, numbers and functions: its Dec 3 entries |
| [buildlog/phase-3-part-2.md](buildlog/phase-3-part-2.md) | The build log's second part for phase 3: its Dec 4 entries |
| [buildlog/phase-3-part-3.md](buildlog/phase-3-part-3.md) | The build log's third part for phase 3: its Dec 5 entries |
| [buildlog/phase-3-part-4.md](buildlog/phase-3-part-4.md) | The build log's fourth part for phase 3: its Dec 6 to 8 entries |
| [buildlog/phase-4-part-1.md](buildlog/phase-4-part-1.md) | The build log's first part for phase 4: `readme-rewrite` to `large-structs` |
| [buildlog/phase-4-part-2.md](buildlog/phase-4-part-2.md) | The build log's second part for phase 4: `decide-interfaces` to `asked-in-unnamed` |
| [buildlog/phase-4-part-3.md](buildlog/phase-4-part-3.md) | The build log's third part for phase 4: `decide-struct-blank` to `tests-after-failed-build` |
| [buildlog/phase-4-part-4.md](buildlog/phase-4-part-4.md) | The build log's fourth part for phase 4: `error-receipts` to `close-structs` |
| [buildlog/phase-4-part-5.md](buildlog/phase-4-part-5.md) | The build log's fifth part for phase 4: `research-lists` to `plant-words` |
| [buildlog/phase-4-part-6.md](buildlog/phase-4-part-6.md) | The build log's sixth part for phase 4: `print-list` to `list-moves` |
| [buildlog/phase-4-part-7.md](buildlog/phase-4-part-7.md) | The build log's seventh part for phase 4: `list-replace` to `looks-on-one-line` |
| [buildlog/phase-4-part-8.md](buildlog/phase-4-part-8.md) | The build log's eighth part for phase 4: `plan-plotting` to `random-returned-looks` |
| [buildlog/phase-4-part-9.md](buildlog/phase-4-part-9.md) | The build log's ninth part for phase 4: `written-looks` to `interface-answers-exact` |
| [buildlog/phase-4-part-10.md](buildlog/phase-4-part-10.md) | The build log's tenth part for phase 4: `nothing-on-first-lines` to `mistake-fix-names` |
| [buildlog/phase-4-part-11.md](buildlog/phase-4-part-11.md) | The build log's eleventh part for phase 4: `windows-to-functions` to `function-value-overlap` |
| [buildlog/phase-4-part-12.md](buildlog/phase-4-part-12.md) | The build log's twelfth part for phase 4: `build-speed` to `readme-lld` |
| [buildlog/phase-4-part-13.md](buildlog/phase-4-part-13.md) | The build log's thirteenth part for phase 4: `numbers-given-back` to `names-keep-their-value` |
| [buildlog/phase-4-part-14.md](buildlog/phase-4-part-14.md) | The build log's fourteenth part for phase 4: `measure-same-element` to `typed-looks` |
| [buildlog/phase-4-part-15.md](buildlog/phase-4-part-15.md) | The build log's fifteenth part for phase 4: `typed-slice-names` to `typed-looks`, the word built |
| [buildlog/phase-4-part-16.md](buildlog/phase-4-part-16.md) | The build log's sixteenth part for phase 4: `merge-needs-pass` to `empty-lists-stop`, Dec 24 to 25 |
| [buildlog/phase-4-part-17.md](buildlog/phase-4-part-17.md) | The build log's seventeenth part for phase 4: `tuple-order` to `trace-unbuilt-examples`, Dec 24 to 27 |
| [buildlog/phase-4-part-18.md](buildlog/phase-4-part-18.md) | Build log: phase 4, `quick-remove` to `numpy-everywhere`, Dec 28 to 29 |
| [buildlog/phase-4-part-19.md](buildlog/phase-4-part-19.md) | Build log: phase 4 and 5's first, `docs-review-phase4` to `ideal-gas-window`, Dec 29 to 30 |
| [buildlog/phase-5-part-1.md](buildlog/phase-5-part-1.md) | Build log: phase 5, `decide-command-window` to `interval-ends`, Dec 30 |
| [../ROADMAP.md](../ROADMAP.md) | The steps ahead, by phase, and where the work stands ("Now") |
| [roadmap/phase-0.md](roadmap/phase-0.md) | Finished steps of phase 0, design and research |
| [roadmap/phase-1.md](roadmap/phase-1.md) | Finished steps of phase 1, tooling |
| [roadmap/phase-2.md](roadmap/phase-2.md) | Finished steps of phase 2, the first program |
| [roadmap/phase-3.md](roadmap/phase-3.md) | Finished steps of phase 3, numbers and functions |
| [roadmap/phase-4-part-1.md](roadmap/phase-4-part-1.md) | Finished steps of phase 4, ownership and structs, its first part: `readme-rewrite` to the first lists |
| [roadmap/phase-4-part-2.md](roadmap/phase-4-part-2.md) | Phase 4's second part: lists, from `reserve` to `change-windows` |
| [roadmap/phase-4-part-3.md](roadmap/phase-4-part-3.md) | Phase 4's third part: from `window-writes` to `empty-lists-stop` |
| [roadmap/phase-4-part-4.md](roadmap/phase-4-part-4.md) | Phase 4's fourth part: from `tuple-order` to the end |
| [roadmap/phase-5-part-1.md](roadmap/phase-5-part-1.md) | Phase 5's finished steps, still growing: from `tuple-lesson` on |
