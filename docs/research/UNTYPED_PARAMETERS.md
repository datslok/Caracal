# Untyped parameters: building them

Research for phase 3's step "untyped parameters, made once per type called with" (ROADMAP.md). What a function with an untyped parameter is was decided earlier ([functions](../design/functions.md); first research in [NUMBER_RULES.md](NUMBER_RULES.md) §7). This file is about building it: what keys a copy, when a body is checked, how errors and warnings inside a copy are told, limits, size. Checked Dec 5 2026 against official docs, standards and compiler source; **[local test]** marks what was run on GCC 16.2, Clang 23.1 (MSYS2) and rustc 1.99. Zig, Julia and Nim weren't run; Mojo dropped untyped parameters (NUMBER_RULES.md §7).

## 1. What keys a copy, and a written number passed in

- **Julia: one copy per tuple of argument types.** "Julia will compile `mysum` twice, once for `x::Int, y::Int` and again for `x::Float64, y::Float64`" ([methods](https://docs.julialang.org/en/v1/manual/methods/)). A written `3` is an `Int64` at once on 64-bit machines ([integers and floats](https://docs.julialang.org/en/v1/manual/integers-and-floating-point-numbers/)).
- **C++: `void f1(auto); // same as template<class T> void f1(T)`** ([function](https://en.cppreference.com/w/cpp/language/function.html)); `f(3)` makes `T = int`. **[local test]** GCC names the copy `[with auto:1 = int]`, Clang `f<int>`.
- **Zig: `anytype` "will be inferred when the function is called"**, "compile-time duck typing" ([langref](https://ziglang.org/documentation/master/)). A written `3` may arrive as `comptime_int`, making its value part of the key *(unverified)*.
- **Go's untyped constants** fall back to a default type (`int`, `float64`) wherever a typed value is needed ([spec](https://go.dev/ref/spec#Constants)), generic inference included *(from memory)*.
- **For Caracal:** a written number already falls back to an i64 or an f64 with nothing to decide (`checker.md`), and functions.md says `fib(10)` is an i64, `fib(10.0)` an f64: Julia's way. A copy per value, as Zig's `comptime_int` would make, grows with the values called with: rule 8 rules it out.

## 2. When an uncalled function's body is checked

| Language | Uncalled body | Source |
|---|---|---|
| **C++** | Two-phase lookup: a name not depending on the type must be found where the template is written, "`dd++; // not dependent; error: declaration for dd not found`"; the rest per copy. GCC 15 reports more of these (`-Wtemplate-body`) | [temp.res.general](https://eel.is/c++draft/temp.res.general), [GCC options](https://gcc.gnu.org/onlinedocs/gcc/C_002b_002b-Dialect-Options.html), [GCC 15](https://trofi.github.io/posts/322-gcc-15-template-checking-improvements.html) |
| **Nim** | Open and closed symbols, "two-phase symbol lookup just like in C++": overloaded names resolved at each use, the rest where written | [manual](https://nim-lang.org/docs/manual.html) |
| **Zig** | Not at all: top-level names are "lazily analyzed". Users complain a typo in an unused function is never reported; issue #2529 proposed removing laziness, Kelley keeps it so `zig test` builds little; #8516 proposes whole-file checks of the syntax tree | [#2529](https://github.com/ziglang/zig/issues/2529), [ziggit](https://ziggit.dev/t/lazy-compilation-causing-no-compile-errors-within-unused-functions-is-a-headache/11821), [#8516](https://github.com/ziglang/zig/issues/8516) |
| **Julia** | Only when called *(from memory)* | |

## 3. An error inside a copy

- **GCC [local test]:** `In instantiation of 'auto g(auto:2) [with auto:2 = int]':`, then one `required from …` per caller, outermost last as `required from here`; a recursive run collapses to `recursively required from`.
- **Clang [local test]:** the error at the body's line first, then one note per caller, innermost first: `note: in instantiation of function template specialization 'g<int>' requested here`.
- **Both cap the chain at 10:** GCC's `-ftemplate-backtrace-limit` "The default value is 10"; Clang's `DefaultTemplateBacktraceLimit = 10` ([DiagnosticOptions.h](https://raw.githubusercontent.com/llvm/llvm-project/main/clang/include/clang/Basic/DiagnosticOptions.h)); **[local test]** Clang keeps the 5 innermost and 5 outermost, "(skipping 1015 contexts in backtrace …)".
- **Rust [local test]:** `note: the above error was encountered while instantiating 'fn z::<u32>'`, the call underlined; such errors lacking context are a known complaint ([#85155](https://github.com/rust-lang/rust/issues/85155)).
- **Zig:** "referenced by:" lines, their count set by `-freference-trace` *(default unverified)*.

## 4. Copies that never end

A function that calls itself with a bigger type each time (`f(x) := f((x, x))`) would make copies forever.

| Compiler | Limit | Default | Message **[local test]** |
|---|---|---|---|
| GCC | `-ftemplate-depth` | 900, as "the compiler can run out of stack space before hitting 1024" | `template instantiation depth exceeds maximum of 900 (use '-ftemplate-depth=' to increase the maximum)` |
| Clang | `InstantiationDepth` ([LangOptions.def](https://github.com/llvm/llvm-project/blob/main/clang/include/clang/Basic/LangOptions.def)) | 1024 | `recursive template instantiation exceeded maximum depth of 1024` |
| Rust | `recursion_limit` ([limits](https://doc.rust-lang.org/reference/attributes/limits.html)) | 128 | `reached the recursion limit while instantiating 'p::<(((…>'`, the long type written to a file |
| Zig | `@setEvalBranchQuota` (evaluation, not copies) | 1000 | |
| Julia | none: a type growing in depth or length through recursion is widened to a vaguer one instead ([JuliaHub](https://juliahub.com/blog/inference-convergence-algorithm-in-julia-revisited), [#48059](https://github.com/JuliaLang/julia/pull/48059)) | | |

Caracal has no catch-all type to widen to, so a limit it is; it can only be hit once types nest (tuples, lists).

## 5. A warning true for one copy only

- **Clang turned `-Wtautological-compare` off inside copies** (r193887, r193888, r193906, Nov 2013): whether a comparison always gives the same answer depends on the type ([cfe-commits](https://lists.llvm.org/pipermail/cfe-commits/Week-of-Mon-20131028/092177.html), [cfe-dev](https://lists.llvm.org/pipermail/cfe-dev/2017-December/056450.html)).
- **[local test]** `u < 0` on an unsigned warns in a plain function in both GCC and Clang, but not inside `template<class T> bool lt(T x){ return x < 0; }` called with `unsigned`. A warning true for every copy (`-Wsign-compare` in `cmp<int>`) stays, with the chain attached.
- **[local test]** one copy reached from two calls warns once, because it is made once; no separate dedup was found *(unverified)*.
- **For Caracal:** already decided, "always-true warns only if so for every type" (ROADMAP.md), stricter than dropping it and kinder than C++'s silence.

## 6. Size and compile time

- **LLVM's MergeFunctions** merges functions identical in LLVM's code ([docs](https://llvm.org/docs/MergeFunctions.html)); MSVC's `/OPT:ICF` folds them at link time, but "can break a program that depends on unique addresses" and confuses call stacks ([docs](https://learn.microsoft.com/en-us/cpp/build/reference/opt-optimizations)).
- **Rust removed polymorphization** (sharing one copy when the type doesn't matter) in Dec 2024, unused ([#133883](https://github.com/rust-lang/rust/pull/133883)); a 2026 goal proposes it again ([goal](https://rust-lang.github.io/goals/2026/polymorphization.html)).
- **Swift** compiles a generic once, passing tables of the type's operations, and copies per type only as an optimisation ([Pestov and McCall, 2017](https://llvm.org/devmtg/2017-10/slides/Pestov-McCall-ImplementingGenerics.pdf)); copies cost size ([forum](https://forums.swift.org/t/generic-specialization-binary-size-cost/69096)).
- **Julia's first-run latency** is its known cost; "excess enthusiasm for values-as-parameters can easily waste enormous resources" ([performance tips](https://docs.julialang.org/en/v1/manual/performance-tips/)).
- **For Caracal:** the cost grows with the type combinations actually called, each made once (rule 8); merging identical copies waits for a measured need.

## 7. Recursion across copies

- **C++:** naming a function before its return type is worked out is ill-formed; once a `return` is seen it may be used ([dcl.spec.auto.general](https://eel.is/c++draft/dcl.spec.auto.general)). **[local test]** `f → g → f`, all `auto`, the `return x` after the call: GCC "use of 'auto f(auto:1) [with auto:1 = int]' before deduction of 'auto'", Clang "function 'f<int>' with deduced return type cannot be used before it is defined".
- **Julia** iterates a cycle to a fixed point, widening growing types ([JuliaHub](https://juliahub.com/blog/inference-convergence-algorithm-in-julia-revisited)).
- **For Caracal:** decided Dec 3, C++'s rule: a `return` above the call settles it ([functions](../design/functions.md)).

## Questions for the user

- **An uncalled function's body:** decided, names checked ([functions](../design/functions.md), the user's choice, Dec 5 2026).
- **An error inside a copy:** decided, the failing line first, the calls in notes, 10 at most ([functions](../design/functions.md), the user's choice, Dec 5 2026).
- **The same mistake in several copies:** decided, once per line and wording ([functions](../design/functions.md), the user's choice, Dec 5 2026).
- **A limit on nested copies:** its number, a setting, when types can nest.
