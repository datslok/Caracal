# Mojo and Codon: two roads from Python to speed

Researched Dec 1 2026 for Caracal's research pass ([LANGUAGE_PLAN.md](LANGUAGE_PLAN.md)). Sources are primary where possible: Mojo's release notes and design proposals (in the `modular/modular` repository), Modular's forum, Codon's docs, changelog and paper. Anything without a source is marked *(from memory)*.

Both languages start from Python and want C speed, and they took opposite roads:

- **Mojo** keeps Python's look but became a new systems language with ownership, like Caracal.
- **Codon** keeps Python's meaning as far as it can and compiles it ahead of time, with a garbage collector.

The most useful part of each section is what went wrong, by the designers' own account.

---

## Mojo

Mojo is Modular's language, launched in 2023 for AI kernels on CPUs and GPUs. It reached **1.0 on Aug 11 2026**, and its compiler went open source a week later ([v1.0 notes](https://mojolang.org/releases/v1.0.0/); [Simon Willison](https://simonwillison.net/2026/Aug/18/mojo-is-now-open-source/)).

### At a glance

| Area | What Mojo does |
|---|---|
| Memory | Ownership with no garbage collector; values destroyed **as soon as possible** (after last use, not at the end of the block) |
| Arguments | `read` (borrow, the default; `imm` preferred from 1.0), `mut`, `var` (owned), `out`, `ref` |
| References | `ref` returns and reference-holding types (`Span`, `Pointer`) carry an **origin**, checked by the compiler |
| Generics | Compile-time parameters in square brackets, `f[T: Trait](x: T)`; traits |
| Errors | `raises` on the function, `try`/`except`; errors are returned values, not stack unwinding |
| Numbers | `Int` is 64-bit and **wraps** on overflow; `Int / Int` **truncates** since 2026; literals exact until they land |
| Arrays and SIMD | Every number type is a `SIMD` vector of width 1 *(from memory)*; GPU tensors live in the MAX library |
| GPU | Kernels written in Mojo itself; NVIDIA and AMD *(from memory)*, Apple GPUs since v26.2 |
| REPL, notebooks | Both exist; the REPL was nearly removed in 2025 |

### Memory: ownership, and why "borrow only for a call" wasn't enough

**Ownership first, references later.** By mid-2023 Mojo had moves, borrows, ASAP destruction and argument conventions, much like Caracal's plan. Its own design note then says this "does not meet the expectations of Rust and C++ programmers because it is impossible to **return references** and **put references in structs**", so it couldn't even write a string view, and its `Pointer` type was "massively unsafe" ([lifetimes-and-provenance proposal](https://github.com/modular/modular/blob/main/Mojo/proposals/lifetimes-and-provenance.md)).

**So lifetimes were added, then renamed "origins".** In Oct 2024 Chris Lattner proposed renaming `Lifetime` to `Origin`: with ASAP destruction a value's "lifetime" has holes and is moved by the references that use it, so the parameter really says *where a reference points* (its provenance), not how long something lives ([resyntaxing proposal](https://github.com/modular/modular/blob/main/Mojo/proposals/resyntaxing-arg-conventions-and-refs.md)). It shipped in Mojo 24.6, Jan 2025 ([Modular blog](https://modular.com/blog/hands-on-with-mojo-24-6)).

**What an origin buys.** The compiler checks four things with it: a reference can't outlive its value; a referenced value stays alive while used; two mutable accesses to one value can't overlap in a call; destructors go in at the earliest safe point ([origin-design](https://github.com/modular/modular/blob/main/Mojo/proposals/origin-design.md)). Most code never names an origin; library code returning references (`-> ref[self] T`, `Span`) does ([manual: origins](https://mojolang.org/docs/manual/values/lifetimes/)).

**Still settling at 1.0.** Mojo 1.0 now rejects holding a reference into a `List` across `list.append(...)`, and stops struct fields hiding an "any origin" escape hatch ([v1.0 notes](https://mojolang.org/releases/v1.0.0/)). A Modular staff member called origins "very WIP and subject to change" in 2025 ([forum](https://forum.modular.com/t/rename-read-argument-convention-and-immut-type-prefix/2449)), and a core contributor described the linked-list internals as "messy origin casts" in 2026 ([forum](https://forum.modular.com/t/is-mojo-an-application-programming-language-or-a-systems-programming-language/2874)).

**Argument names changed three times.** `borrowed`/`inout`/`owned` became `read`/`mut`/`owned` in 24.6, then `owned` became `var` *(from memory; 1.0 writes `var **kwargs`)*, and in 1.0 `imm` replaced `read` as the preferred spelling. Lattner's reasons: `borrowed` carried Rust meanings Mojo doesn't have, and `inout` was "technically incorrect" since nothing is copied in and out; the new names are verbs saying what the call does ([resyntaxing proposal](https://github.com/modular/modular/blob/main/Mojo/proposals/resyntaxing-arg-conventions-and-refs.md)). One user writing Advent of Code in Dec 2024 found five conventions confusing and called `ref` "categorically insane" ([blog](https://jmkopper.github.io/posts/2024/12/aoc2024)).

**Copies became explicit.** In Sept 2025 (v25.6) types stopped being implicitly copyable by default: `List`, `Dict` and later `InlineArray` must be copied with `.copy()`, while small types opt in to silent copies with `ImplicitlyCopyable` ([v25.6 notes](https://mojolang.org/releases/v0.25.6/); [v26.1 notes](https://mojolang.org/releases/v0.26.1/)). A silent copy of a big list is a hidden cost.

**ASAP destruction hurt debugging.** A variable vanished from the debugger at its last use; 1.0b1 keeps trivial values visible to the end of their block ([v1.0.0b1 notes](https://mojolang.org/releases/v1.0.0b1/)).

### Syntax: how close to Python it stayed

**`let` removed (2023–24).** Lattner's own proposal, Dec 2023 ([remove-let-decls](https://github.com/modular/modular/blob/main/Mojo/proposals/remove-let-decls.md)). His reasons, in short:

- Immutable names are new to Python programmers and "not something required to achieve Mojo's goals".
- No speed gain, and he'd seen no data showing safety or readability gains.
- With pointers it confuses: "why should this `var` pointer be `let` when I mutate what it points to?"
- Three ideas (`alias`, `let`, `var`) overlapped; immutability belongs in borrows and references instead.
- It made the compiler more complex (error wording, extra checks, a buggy edge case).

It became a warning in 24.1, an error in 24.2 (Mar 2024) and was gone in 24.4 (Jun 2024) ([v24.2](https://mojolang.org/releases/v0.24.2/), [v24.4](https://mojolang.org/releases/v0.24.4/)). In the same note Lattner calls some Swift safety features "pretty pedantic", naming the rule that every throwing call needs `try`.

**Python-style implicit declaration removed too (2026).** `x = 5` used to declare `x`. In July 2026 Modular required `var` for every new variable, citing "silent variable redefinitions on typos" and scope problems, and wanting "only one way to declare new variables in 1.0". Code that set `x` in both branches of an `if`/`else` must now write `var x: Int` first ([forum](https://forum.modular.com/t/requiring-var-for-variable-declarations/3351)). 1.0 warns on the old form.

**`fn` removed, `raises` made explicit (2026).** `def` used to mean "may raise" and `fn` "may not". In Feb 2026 Modular merged them: `def` alone can't raise, `def … raises` can, and leaving out `raises` on a raising function became a compile error. Reasons: two keywords with no real difference confused people, and "error handling is part of a function's contract" ([fn-to-def proposal](https://github.com/modular/modular/blob/main/Mojo/proposals/fn-to-def-migration.md); [forum](https://forum.modular.com/t/proposal-removing-fn-from-mojo-def-no-longer-implies-raises/2778)).

**The superset goal faded.** Mojo launched as a future Python superset. The Aug 2025 vision says it "may or may not evolve into a full superset of Python, and it's okay if it doesn't" ([forum](https://forum.modular.com/t/mojo-vision-document-and-roadmap/2187)); a core contributor called the superset "aspirational at best" in 2026. One Python user concluded Mojo "is not for Python developers like me" ([forum](https://forum.modular.com/t/is-mojo-an-application-programming-language-or-a-systems-programming-language/2874)).

### Numbers

**Literals are exact until they land.** `2 << 255` is fine while compiling; it's an error only if stored in a 64-bit `Int`. Float literals keep full precision, so `pi` becomes a `Float16` or a `Float64` depending on where it's used ([fixing-simple-literals](https://github.com/modular/modular/blob/main/Mojo/proposals/fixing-simple-literals.md)). This is Caracal's rule.

**`/` on integers flipped from real to truncating.** `Int / Int` used to give a `Float64`; since v26.2 (Mar 2026) `7 / 3` is `2` and `-7 / 3` is `-2` (towards zero), while `//` floors ([truediv proposal](https://github.com/modular/modular/blob/main/Mojo/proposals/truediv.md); [v26.2 notes](https://mojolang.org/releases/v0.26.2/)). Reasons: `Int` gave a float but `SIMD` integers didn't, breaking generic code; systems programmers expect it; "Semantic compatibility with Python numerics is not a goal". Python users complained that `1 / 2` is `0` ([forum](https://forum.modular.com/t/is-mojo-an-application-programming-language-or-a-systems-programming-language/2874)).

**Overflow wraps, by design.** Two's-complement wrapping is defined behaviour and "Mojo has no plans on changing this": simple to reason about, and overflow checks "would be impractical to implement for SIMD types and non-CPU targets". Integer division by zero is still undefined behaviour ([edge-case-behaviors](https://github.com/modular/modular/blob/main/Mojo/proposals/edge-case-behaviors.md)).

**Negative indexing removed.** `x[-1]` is gone, so bounds checks can be on by default on the CPU: one unsigned comparison catches both negative and too-large indices. On GPUs the extra branch for negative indices is "actively harmful", and with bounds checks off there a negative index silently read the wrong memory ([bounds-checking](https://github.com/modular/modular/blob/main/Mojo/proposals/bounds-checking.md)). Invalid slices now stop the program instead of being clamped ([v1.0 notes](https://mojolang.org/releases/v1.0.0/)).

### Errors

Errors are ordinary values returned through a second result, with no stack unwinding, so they work on GPUs. Since typed raises, a function says what it raises (`raises ParseError`) and the handler knows the error's fields without a type test ([typed-raises](https://github.com/modular/modular/blob/main/Mojo/proposals/typed-raises.md)). Users still miss catching by type (`except FileNotFound`) as in Python ([forum](https://forum.modular.com/t/is-mojo-an-application-programming-language-or-a-systems-programming-language/2874)).

### REPL, notebooks and GPU

**The REPL nearly died.** In Mar 2025 Modular announced removing the REPL and Jupyter kernel, then retracted it the same day "without fully understanding all of the relevant use cases". Lattner's reason was technical debt: the REPL sat on LLDB and an older LLVM JIT, the compiler on the newer ORC JIT, and keeping both was unmanageable ([forum](https://forum.modular.com/t/mojo-repl-roadmap/1158)). By 2026 notebooks are documented again, including Apple GPUs ([v26.1](https://mojolang.org/releases/v0.26.1/), [v26.2](https://mojolang.org/releases/v0.26.2/)).

**GPU.** Kernels are plain Mojo functions; 1.0 stops plain `Int` and `UInt` going to GPU kernels, so fixed-width types like `Int32` are required ([v1.0 notes](https://mojolang.org/releases/v1.0.0/)).

### Speed

The famous "35,000×" over Python (Aug 2023) was a Mandelbrot benchmark; Modular's own posts show plain compiled code reaching about 90×, the rest coming from SIMD and threads ([part 1](https://modular.com/blog/how-mojo-gets-a-35-000x-speedup-over-python-part-1), [part 2](https://modular.com/blog/how-mojo-gets-a-35-000x-speedup-over-python-part-2)). Users reported long compile times from some generic library types (an order of magnitude from `InlineArray`) and missing profilers ([blog](https://jmkopper.github.io/posts/2024/12/aoc2024)).

### What it means for Caracal

- **Borrowing only for a call may not last.** Mojo began exactly there and found it couldn't write string views, spans or safe iterators; it added origins. Swift is on the same road ([fact check](FACT_CHECK.md)). Caracal should plan now how a `Span`-like view or iterator works, even if users never write an origin.
- **Silent copies of big values are a trap.** Mojo moved `List` and `Dict` to explicit `.copy()`. Caracal's "values by default" needs a rule for when `b = a` on a list copies.
- **Exact literals that take their destination's type work** (Mojo shipped the same idea).
- **Integer `/` is contested.** Mojo moved from real to truncating division for generic code and speed, and Python users complained. Caracal's real division keeps the maths meaning; the price is the generic case (`/` on two `i64`s gives an `f64`).
- **Overflow needs a decision.** Mojo chose wrapping because checks are impractical on SIMD and GPUs.
- **Negative indices cost bounds checks,** most on GPUs, where Mojo removed them.
- **Errors as values with `try`/`except` work** and run on GPUs, as Caracal decided. Mojo now spells `raises` out; Caracal infers it.
- **Build the REPL on the compiler's own JIT from the start.** Two JIT paths nearly killed Mojo's REPL.
- **Settle the names before 1.0.** Mojo renamed its argument conventions three times; one user found none of their 2024 files compiled unchanged (secondary blog).

---

## Codon

Codon, from MIT and Exaloop, compiles Python (with "some limitations") to machine code through LLVM ([CC 2023 paper](https://commit.csail.mit.edu/papers/2023/cc_Codon.pdf)). It began as Seq, a bioinformatics language. Licence: Business Source until v0.18, now Apache 2.0 ([changelog](https://docs.exaloop.io/start/changelog/)).

### At a glance

| Area | What Codon does |
|---|---|
| Memory | Boehm **garbage collector**; lists and dicts are heap objects passed by reference, as in Python |
| Types | Every type fixed before running; inferred (Hindley–Milner style), annotations optional |
| Generics | Untyped functions compiled once per combination of argument types |
| Errors | Python exceptions; `-disable-exceptions` drops checks for speed |
| Numbers | `int` is 64-bit and wraps; `/` gives a float; `//` floors (default `py` mode) |
| Arrays | Its own NumPy, compiled natively |
| Parallel and GPU | `@par` loops (OpenMP); `@gpu.kernel` and `@par(gpu=True)`, NVIDIA only |
| Notebooks | A Jupyter kernel |
| Python | `from python import` calls real CPython, at CPython speed |

### How it compiles Python

**One version per argument types.** An untyped `def f(x)` called with `int` and with `float` becomes two compiled functions; the paper calls this monomorphization, plus "delayed instantiation" until all parameters are known ([paper §2](https://commit.csail.mit.edu/papers/2023/cc_Codon.pdf); [overview](https://docs.exaloop.io/language/overview/)). This is how Caracal's untyped parameters are meant to work.

**`None` becomes `Optional`.** A variable that may be `None` gets an optional type: a flag plus the value, or a null pointer for heap types ([paper §3.5](https://commit.csail.mit.edu/papers/2023/cc_Codon.pdf)).

**Speed.** The paper reports Codon "always faster, sometimes by orders of magnitude" than CPython and PyPy on pybenchmark, and similar to C++ where compared. Code that spends its time in C libraries gains little ([FAQ](https://docs.exaloop.io/start/faq/)).

### What it can't compile, and the walls users hit

- **Dynamic Python:** changing a class's fields or methods while running and runtime reflection are out; such code stays in CPython through interop ([overview](https://docs.exaloop.io/language/overview/)).
- **Big integers:** `int` is 64-bit; `Int[N]` gives wider fixed sizes but never grows ([overview](https://docs.exaloop.io/language/overview/)). Narrowing drops high bits: `u8(256)` is `0` ([low-level docs](https://github.com/exaloop/codon/blob/develop/docs/language/lowlevel.md)).
- **Mixed-type containers and tuples:** tuples have a length fixed when compiling; `tuple(some_list)` isn't supported. Users doubted a JSON-like dict mixing strings and numbers would compile ([HN, Sept 2024](https://news.ycombinator.com/item?id=41584584)). Union types arrived only in v0.15.
- **Strings were ASCII:** users called it a very big problem for any non-English text ([HN](https://news.ycombinator.com/item?id=41584584)). Full Unicode came in v0.20.
- **Dicts were unordered** unlike Python 3.7+; ordered since v0.20, the old one behind a flag ([changelog](https://docs.exaloop.io/start/changelog/)).
- **"Not really Python":** existing scripts rarely compile untouched, and interop runs at CPython speed (paper, footnote 3).
- **Open problems, by Codon's own roadmap:** better error messages ("explain that a CPython feature is not supported"), fast generic compilation in debug builds, GC tuning or reference counting, and GPUs beyond NVIDIA ([roadmap](https://github.com/exaloop/codon/blob/develop/docs/developers/roadmap.md)).

### Numbers: a reversed default

**C semantics first, Python semantics now.** v0.14 added `-numerics=c` as the **default** "for best performance", with `-numerics=py` optional ([changelog](https://docs.exaloop.io/start/changelog/)). Today `py` is the default and `c` is opt-in ([options](https://github.com/exaloop/codon/blob/develop/docs/start/options.md)). Exaloop gives no reason for the flip.

| | `py` (default) | `c` |
|---|---|---|
| `(-3) // 2` | `-2` (floors) | `-1` (towards zero) |
| `1.0 / 0.0` | `ZeroDivisionError` | `inf` |
| Integer ÷ 0 | `ZeroDivisionError` | undefined behaviour |
| Vectorisation | may be blocked | allowed |

Other integer arithmetic wraps in both modes ([SIMD docs](https://github.com/exaloop/codon/blob/develop/docs/parallel/simd.md)).

### What it means for Caracal

- **Generics by use-site specialisation work for Python-style code,** as Caracal plans. The costs Codon names are compile time and error messages; Caracal's message "names the call it came from" targets exactly the second.
- **Being Python's look but not its meaning costs trust.** Every gap (ASCII strings, unordered dicts, 64-bit `int`) was a surprise for users expecting Python. Caracal's "Not Python" stance avoids promising what it can't keep.
- **Correct maths by default, speed by choice.** Codon started with C's rounding for speed and moved to Python's floor division and checks. This supports Caracal's floor division and `floor`/`round`/`trunc`.
- **A GC is the easy road, not Caracal's.** Codon still lists GC tuning as unsolved.
- **One GPU vendor isn't enough.** Codon is NVIDIA-only; Caracal's SPIR-V plan aims wider.

---

## Side by side

| | Mojo | Codon | Caracal (decided) |
|---|---|---|---|
| Python | look-alike; superset now "aspirational" | Python, minus dynamism | inspiration, not a target |
| Memory | ownership, origins | garbage collector | ownership, borrows only for a call |
| New variable | `var x = …` (since 2026) | `x = …` | `x := …` |
| Can-fail mark | `raises`, required | none (exceptions) | inferred; `try` on the line |
| `7 / 2` on ints | `3` | `3.5` | `3.5` |
| `//` | floors | floors (`py` mode) | floors |
| Overflow | wraps, by design | wraps | not decided |
| `x[-1]` | removed | yes | slices use negative ends (`u[.. -2]`) |
| Literals | exact until they land | Python's | exact until they land |
| GPU | NVIDIA, AMD *(from memory)*, Apple | NVIDIA | SPIR-V, later |
