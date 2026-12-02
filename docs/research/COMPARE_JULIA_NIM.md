# Julia and Nim: what they did, what went wrong

Researched Dec 1 2026 for Caracal's language plan ([LANGUAGE_PLAN.md](LANGUAGE_PLAN.md)). Each section says what the language does, then what its own users and designers say went wrong. Sources are linked; anything without one is marked *(from memory)*.

Why these two: **Julia** is the closest thing to Caracal's "quick prototyping with plots" job, fast numerics with maths-like code. **Nim** is the closest thing to Caracal's look: indentation, Python-like, compiled, with ownership-style memory.

---

## Julia

### At a glance

| Topic | What Julia does |
|---|---|
| Memory | A garbage collector (generational, non-moving *(from memory)*); since 1.10 its mark phase runs on several threads ([1.10 highlights](https://julialang.org/blog/2023/12/julia-1.10-highlights/)) |
| Speed | Compiles each function through LLVM the first time it is called with a new set of argument types (a JIT) |
| Syntax | `end`-terminated blocks, Unicode names, LaTeX-style typing (`\alpha` then Tab) |
| Errors | Exceptions: `throw`, `try`/`catch`/`finally`, `error()` |
| Generics | Multiple dispatch: a function picks its method from the types of *all* its arguments |
| Arrays | Built-in n-dimensional arrays, 1-based, column-major; element-wise work written with dots (`sin.(x) .* y`) |
| REPL and plots | A strong REPL; Pluto and Jupyter notebooks; Plots.jl and Makie for plotting |

### What it gets right

- **Generic code that is also fast.** A function with no types written is compiled into a fast version for each set of argument types it meets. This is what Caracal's untyped parameters copy ([functions.md](../design/functions.md)).
- **Multiple dispatch makes packages combine.** Stefan Karpinski's JuliaCon 2019 talk "The Unreasonable Effectiveness of Multiple Dispatch" argues that Julia's unusual amount of code reuse comes from methods living outside types, so one package can add behaviour to another's types ([JuliaCon 2019 abstract](https://pretalx.com/juliacon2019/talk/BCYWZJ/)). The classic example: a units package and a differential-equation package that never heard of each other work together.
- **Maths on screen.** Greek letters and symbols in code, typed as LaTeX names then Tab ([Julia manual: Variables](https://docs.julialang.org/en/v1/manual/variables/)). Caracal took this.
- **Dots make loop fusion a promise.** `y .= a .* x .+ b` becomes one loop with no temporary arrays, and this is a rule of the language, not an optimisation that may or may not happen ([More Dots, 2017](https://julialang.org/blog/2017/01/moredots/)).

### What went wrong, by its own account

- **Time to first plot.** Because code compiles on first call, the first `plot` in a session was slow. On Julia 1.5 the first `display(plot(rand(5)))` took 7.7 s, the second 0.31 s ([Julia blog: invalidations, 2020](https://julialang.org/blog/2020/08/invalidations/)). Loading another package could throw away compiled code ("invalidation"): after loading SIMD the next plot took 7.2 s again.
- **The fix took years.** Julia 1.9 (2023) began caching native code for packages. First-run times fell sharply, but precompiling got 10–50 % slower and caches bigger ([1.9 highlights](https://julialang.org/blog/2023/04/julia-1.9-highlights/)):

  | Package | First run, 1.7 → 1.9 (s) |
  |---|---|
  | GLMakie (plotting) | 64.6 → 1.7 |
  | ModelingToolkit | 73.5 → 4.8 |
  | DataFrames | 17.4 → 0.4 |

  1.10 more than halved load time for a package with about 650 dependencies, 48 s to 19 s ([1.10 highlights](https://julialang.org/blog/2023/12/julia-1.10-highlights/)).
- **No small programs.** A Julia program carried the whole runtime. Julia 1.12 (Oct 2025) added an experimental `--trim` that drops unreachable code, but only works when the code has no dynamic dispatch ([1.12 highlights](https://julialang.org/blog/2025/10/julia-1.12-highlights/)). Users report sizes from about 1 MB to 18 MB, and many trim errors on real code ([Discourse](https://discourse.julialang.org/t/static-compilation-in-julia/124416)).
- **Type instability: silently slow code.** Julia is dynamically typed, so a function that returns an `Int` on one path and a `Float64` on another still runs, just slowly. The manual's performance tips are largely about avoiding this: return one type, avoid untyped globals, avoid containers of abstract types, and check with `@code_warntype` ([Performance tips](https://docs.julialang.org/en/v1/manual/performance-tips/)). A beginner gets no error, only a slow program.
- **Correctness bugs in generic code.** Yuri Vishnevsky's "Why I no longer recommend Julia" (2022, since updated) lists wrong results from base functions (`sum!`, `prod!` can silently return wrong results), wrong statistics, wrong gradients, and out-of-bounds memory access when arrays don't start at 1 ([yuri.is/not-julia](https://yuri.is/not-julia/)). His diagnosis: generic code assumes things nobody wrote down, Julia has **no formal interfaces**, and `@inbounds` turns those wrong assumptions into memory corruption instead of an error. The community discussed it at length ([Discourse thread](https://discourse.julialang.org/t/discussion-on-why-i-no-longer-recommend-julia-by-yuri-vishnevsky/81151)).
- **1-based indexing and OffsetArrays.** 1-based arrays were questioned from the first mailing-list days in 2012 ([julia-dev](https://groups.google.com/g/julia-dev/c/tNN72FnYbYQ)). The deeper trouble is that Julia *also* allows arrays starting anywhere (OffsetArrays.jl), so generic code written as `for i in 1:length(a)` is wrong for some arrays. Users on Discourse argue the choice of 0 or 1 isn't the problem; allowing both is ([Discourse: OffsetArrays, inbounds, and confusion](https://discourse.julialang.org/t/offsetarrays-inbounds-and-confusion/81295)).
- **Exceptions are slow.** The manual says `try`/`catch` "is much slower than using conditional branching" ([Control flow](https://docs.julialang.org/en/v1/manual/control-flow/)).
- **A GC is a poor fit for games.** Julia's GC pauses are acceptable for science; nobody in the Julia project claims it for frame-timed games *(from memory)*.

### What it means for Caracal

- **Static types turn Julia's worst surprise into an error.** Caracal checks types before running, so "type unstable, therefore slow" becomes "these branches give different types" at compile time. Keep it that way: never let an untyped value fall back to slow dynamic code.
- **Interfaces are the answer to the correctness complaint.** Julia's generic bugs came from unwritten contracts. Caracal's interfaces ([structs.md](../design/structs.md)) can be those contracts, but untyped parameters skip them; see the challenges below.
- **One indexing base, no exceptions.** Caracal starts at 0 (`for i in 0 .. n`). Never add per-array start offsets; that, not the base, is what hurt Julia.
- **Bounds checks stay on in safe code.** `@inbounds` is how Julia's wrong assumptions became corrupted memory. Caracal's "an index out of range panics" ([errors.md](../design/errors.md)) is the right default; any opt-out should be rare and loud.
- **Compile time is a user-facing feature.** Caracal's "a fast version for each kind" is Julia's model, ahead of time. A plotting library and the standard library must ship already compiled, or Caracal's REPL and notebooks will meet the same first-plot wait.
- **Fusion must be a guarantee, not a hope.** Julia made it syntax (the dots) precisely because the compiler can't always prove fusion is safe. Caracal promises fusion without dots, so its compiler must be able to prove the conditions (no side effects, no aliasing); see below.

---

## Nim

### At a glance

| Topic | What Nim does |
|---|---|
| Memory | ARC: reference counting plus destructors and move semantics, inserted by the compiler; ORC adds a cycle collector and is the default since 2.0 ([Nim 2.0](https://nim-lang.org/blog/2023/08/01/nim-v20-released.html)) |
| Speed | Compiles to C, C++ or JavaScript, then a C compiler makes native code ([nim-lang.org](https://nim-lang.org/)) |
| Syntax | Indentation blocks, Python-flavoured, from "Python, Ada and Modula" |
| Errors | Exceptions with `try`/`except`/`finally`; the compiler tracks which exceptions a function can raise |
| Generics | Generics checked when used with real types; concepts as constraints; powerful macros |
| Arrays | `seq` (growable) and fixed `array`; science lives in packages (Arraymancer, SciNim) |
| REPL and plots | No official REPL; INim (third party) and the experimental `nim secret` *(from memory)*; ggplotnim for plots |

### What it gets right

- **Ownership-like memory without Rust's difficulty.** The compiler finds a value's last use and moves instead of copying ("`lastReadOf(x)`"); `sink` parameters take ownership, `lent` ones borrow, and "the pointer does not outlive its origin" ([Nim destructors](https://nim-lang.org/docs/destructors.html)). This is close to Caracal's "moves on last use, borrows only for a call" ([building.md](../design/building.md)).
- **Deterministic memory.** ARC frees at scope end, is "suitable for hard realtime programming", and makes threads simpler than the old per-thread GC ([ARC/ORC intro, 2020](https://nim-lang.org/blog/2020/10/15/introduction-to-arc-orc-in-nim.html)).
- **Exceptions are tracked.** Nim works out which exceptions a function can raise, and `{.raises: [].}` makes the compiler prove none can ([Nim manual: exception tracking](https://nim-lang.org/docs/manual.html)).
- **Fast, small, dependency-free programs** from going through C.

### What went wrong, by its own account

- **The memory model was changed twice.** Nim started with a tracing GC (`refc`), with a heap per thread that each foreign thread had to set up by hand. ARC came in 2019–2020, ORC on top of it, and ORC became the default only in Nim 2.0 (Aug 2023) ([ARC/ORC intro](https://nim-lang.org/blog/2020/10/15/introduction-to-arc-orc-in-nim.html); [Nim 2.0](https://nim-lang.org/blog/2023/08/01/nim-v20-released.html)). Libraries had to support several memory modes for years.
- **Cycles cost determinism.** Plain reference counting can't free cycles, so ORC adds a collector, which the Nim blog admits gives up some determinism and hard-realtime fitness ([ARC/ORC intro](https://nim-lang.org/blog/2020/10/15/introduction-to-arc-orc-in-nim.html)). Async code creates cycles, so it needs ORC. Nimony (Nim 3) now makes "no cycles" the default and asks for a `.cyclic` mark on types that may form them ([Nimony: design principles, 2025](https://nim-lang.org/araq/nimony.html)).
- **Style-insensitive names.** In Nim, `fooBar`, `foo_bar` and `foobar` are the same name: only the first letter's case counts and underscores are ignored ([Nim manual: identifier equality](https://nim-lang.org/docs/manual.html)). The reason given is that each programmer can use their own style. It is one of Nim's most argued-about features ([Zed Shaw, 2020](https://zedshaw.com/blog/2020-09-28-nim-and-the-space-in-the-lexemes/); [nim-general mailing list](https://mail-archive.com/nim-general@thregr.org/msg03146.html)), and it makes grepping code and reading it unfamiliar.
- **Generics checked only when used.** Nim type-checks a generic function only when it is used with real types. Nimony changes this to "complete type checking on generic code, not merely on generic instantiations", to "catch errors early", give better messages and let the editor complete names ([Nimony](https://nim-lang.org/araq/nimony.html)).
- **Inferred exceptions hide control flow.** Nim inferred what a function raises. Nimony now requires every routine that can raise to say `{.raises.}`, because a call to it "introduces hidden control flow" ([Nimony](https://nim-lang.org/araq/nimony.html)). Inference also breaks down for calls through function values and methods, which Nim assumes can raise anything ([Nim manual](https://nim-lang.org/docs/manual.html)).
- **Too many ways, too many macros.** Nimony replaces macros with compiler plugins that run after type checking ([Nimony](https://nim-lang.org/araq/nimony.html)). The Nimskull fork, by former contributors, aims at "removing dialects and half-baked features" and calls governance one reason it exists ([nimskull](https://github.com/nim-works/nimskull)).
- **A small ecosystem and weak tooling.** In the 2024 community survey (367 replies, fewer than before), people not using Nim said, in order: it seems immature, it lacks libraries, it lacks learning material, it seems risky. Users ranked tooling as the top thing to fix, and about two-thirds called compiler bugs very important ([2024 survey](https://nim-lang.org/blog/2025/01/23/community-survey-results-2024.html)).

### What it means for Caracal

- **Nim shows Caracal's memory plan works.** Move on last use, borrow without storing, destructors at scope end: Nim ships this. Its trouble came from starting with a GC and switching later. Caracal starts with ownership, so it avoids that.
- **Cycles need a plan from day one.** Caracal's `shared` is reference counted; a cycle of `shared` values leaks. Decide early: weak references, arenas, or a cycle collector only on types marked as possibly cyclic, as Nimony now does.
- **Never make names style-insensitive.** Caracal's one naming style plus a formatter gives Nim's goal (uniform code) without its cost.
- **Errors in the signature or at the call.** Nim moved from "inferred" to "written on the function". Caracal's `try` at each call shows the hidden control flow at the call instead, which answers Araq's reason; but inference through function values and interfaces still needs a rule.
- **Check generic code early.** Nim is moving away from "checked only when used"; see below.
- **The ecosystem is the product.** Nim's users leave over libraries, docs and tools, not the language. Caracal's own plotting library and a built-in formatter are the right instinct; editor support and learning material need a place on the roadmap.

---

## Side by side

| | Julia | Nim | Caracal (decided) |
|---|---|---|---|
| Memory | GC | ARC/ORC (ref counts + cycle collector) | Ownership, values by default |
| Compiled | JIT, on first call | Ahead of time, via C | Ahead of time via LLVM; JIT for REPL |
| Types checked | When running | Before running | Before running |
| Generic code checked | When running | When used with real types | When used (untyped parameters) |
| Errors | Exceptions, untracked | Exceptions, tracked by inference | Values, inferred, `try` at the call |
| Element-wise maths | Dots, fusion guaranteed | Library | Automatic, fusion promised |
| Indexing | 1-based, offsets allowed | 0-based | 0-based |
| Names | Unicode, case-sensitive | Style-insensitive | Unicode, case-sensitive |

---

## Challenges to decided designs

Evidence from Julia and Nim that bears on decisions already made. None proves a decision wrong; each is a question to put to the user.

- **Untyped parameters checked only where used** ([functions.md](../design/functions.md), "a parameter's type may be left out"). Nim does this and Nimony is leaving it, for earlier errors, better messages and editor completion. Julia's correctness bugs came from generic code with unwritten contracts. A possible middle way: keep untyped parameters for scripts, but check a library's generic functions against their stated interfaces.
- **Functions on one number apply to arrays automatically, fused into one loop, with no dots** ([arrays.md](../design/arrays.md)). Julia chose dots because the compiler can't, in general, tell whether a call is meant element by element, or prove that fusing is safe (a function "could send an email or open a plotting window") ([More Dots](https://julialang.org/blog/2017/01/moredots/)). Caracal needs rules for an untyped function that works on both a number and an array (`double(heights)`), and for side effects inside a fused line.
- **The compiler infers which functions can fail; no `raises`** ([errors.md](../design/errors.md)). Nim inferred this and Nimony now requires `{.raises.}`, because a failing call is hidden control flow. Caracal's `try` at the call answers that, but inference through function values and interface methods needs a rule (Nim assumes "can raise anything").
- **"LLVM's JIT gives the REPL its speed"** ([building.md](../design/building.md)). Julia's LLVM JIT gave fast *running* but a slow *first run*: 7.7 s to a first plot, fixed only by caching native code years later. Caracal's libraries, plotting above all, should ship compiled.
- **The REPL and notebooks may define a name again** ([syntax.md](../design/syntax.md)). Fine for run-in-order cells; Julia's reactive Pluto notebooks forbid redefining a variable in a second cell, since re-running dependents needs one home per name ([Pluto: reactivity](https://plutojl.org/en/docs/reactivity/)). Matters only if Caracal notebooks become reactive.

---

## Facts checked

| Claim | Verdict | What's true | Source |
|---|---|---|---|
| Julia allows subscript characters in names like `x₁`, `v₀`, typed `\_1` then Tab | **holds** | After the first character a name may contain "digits (0-9 and other characters in categories Nd/No)"; subscript digits such as `₀` and `₁` are category No. The REPL's LaTeX completion table lists `\_1` → `₁` (U+2081) and `\_0` → `₀` (U+2080). Detail: a subscript digit can't *start* a name | [Julia manual: allowed variable names](https://docs.julialang.org/en/v1/manual/variables/); [Julia manual: Unicode input](https://docs.julialang.org/en/v1/manual/unicode-input/) |
| Sun's Fortress showed code as typeset maths, `a[i]` as a subscript | **holds** | The spec (v1.0, Mar 2008), section 2.3 "Rendering": program constructs "are rendered in particular fonts, so as to emulate mathematical notation"; "Array indexing, written with brackets: `a[i]` is rendered as follows: *aᵢ*". `x^2` renders as a superscript; ASCII names like `lambda` become λ. A tool, Fortify, turned source into LaTeX. Fortress was stopped in July 2012 | [The Fortress Language Specification 1.0, p. 19](https://khoury.northeastern.edu/~samth/fortress-spec.pdf); [Wikipedia: Fortress](https://en.wikipedia.org/wiki/Fortress_(programming_language)) |
