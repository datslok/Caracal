# Number rules

Research for phase 3's step "number rules" (ROADMAP.md): every whole-number type and its overflow checks, wrapping, `->` conversions, powers, `const`, ranges as values, untyped parameters, tuples, named arguments and defaults. Checked Dec 3 2026 against official docs and source code; anything unchecked is marked *(unconfirmed)*.

## 1. Overflow

| Language | `+ - *` that doesn't fit | Source |
|---|---|---|
| **Swift** | Traps in every normal build, `-O` too; only `-Ounchecked` drops the checks. Overflow in a constant is a compile error | [Advanced operators](https://github.com/swiftlang/swift-book/blob/main/TSPL.docc/LanguageGuide/AdvancedOperators.md) |
| **Rust** | Panics in dev builds, **wraps in release**: the release profile's `overflow-checks` is `false`. `MIN / -1` panics in both | [Cargo profiles](https://doc.rust-lang.org/cargo/reference/profiles.html), [operators](https://doc.rust-lang.org/reference/expressions/operator-expr.html) |
| **Zig** | Panics in Debug and ReleaseSafe; undefined behaviour in ReleaseFast; a compile error while compiling | [Zig: Illegal Behavior](https://ziglang.org/documentation/master/) |
| **Nim** | Signed: `OverflowDefect`, kept by `-d:release`, dropped by `-d:danger`; unsigned always wraps | [Nim manual](https://nim-lang.org/docs/manual.html), [nimc](https://nim-lang.org/docs/nimc.html) |
| **Julia, Go, Odin** | Wrap silently; Julia's FAQ blames LLVM "not gracefully optimizing" the checks | [Julia FAQ](https://docs.julialang.org/en/v1/manual/faq/), [Go spec](https://go.dev/ref/spec), [Odin](https://odin-lang.org/docs/overview/) |
| **C#** | Wraps unless in a `checked` block or built with the overflow option | [C# checked](https://learn.microsoft.com/en-us/dotnet/csharp/language-reference/statements/checked-and-unchecked) |

**In LLVM:** `llvm.sadd.with.overflow.i8` (and `uadd`, `ssub`, `usub`, `smul`, `umul`) give the wrapped result and a flag, for any width; on x86 the check becomes `add; jo` to a cold block ([LangRef](https://llvm.org/docs/LangRef.html#arithmetic-with-overflow-intrinsics)). Caracal's i64 checks already work this way ([LOWERING.md](LOWERING.md)).

**What the checks cost:**

| Measured | Result |
|---|---|
| Regehr, SPEC CINT 2006, signed checks ([blog](https://blog.regehr.org/archives/1384)) | 11.8%, then **8.7%** after LLVM patches; most programs near 0, two about 20%, HMMER **40%**: its hot loop no longer vectorized. Code under 1% bigger; LLVM removed 43% of the checks as unneeded |
| Dan Luu, bzip2 ([blog](http://danluu.com/integer-overflow/)) | With a rich message on the fast path: **+28%**. With a bare jump to a trap: **+1%**. A summing loop: **4–6×** slower, its SIMD lost. His estimate about 3%, Regehr's about 5% |

- **The cost is lost vectorizing, not the jump.** A never-taken jump is nearly free, if the message is built away from the fast path, as Caracal's already is. A tight whole-number loop that wants SIMD needs a way to say "wrap here".
- This updates numbers.md's "0–5%" *(from memory)*: 0–9% for most code, up to 40% in a loop the checks stop vectorizing.

## 2. Wrapping, saturating, checked

| Language | Wrapping | Saturating | Kind |
|---|---|---|---|
| Zig | `+%` `-%` `*%`, `-%x` | `+|` `-|` `*|` `<<|` | operators |
| Swift | `&+` `&-` `&*` | `UInt8(clamping:)`, conversions only | operators |
| Rust | `a.wrapping_add(b)`, the `Wrapping<T>` type | `saturating_add`, `Saturating<T>` *(unconfirmed)* | methods, wrapper types |
| C# | `unchecked { … }` or `unchecked(expr)`, reaching only the text inside, not called functions | — | a block |
| Nim | `+%` `-%` `*%`, kept "for backward compatibility" | — | operators |
| Odin, Julia | wrap by default; checked or saturating as functions | intrinsics | functions |

Sources: the Zig and Swift books above; [Rust's u32](https://doc.rust-lang.org/std/primitive.u32.html); C# above; [Nim manual](https://nim-lang.org/docs/manual.html).

## 3. Converting between number types

**Narrowing a whole number** (300 into u8, −1 into u32):

| Language | The plain conversion | Other forms |
|---|---|---|
| Swift | `UInt8(x)` **traps**; a written misfit is a compile error | `truncatingIfNeeded:` keeps the low bits; `clamping:` saturates; `exactly:` gives nil ([SE-0104](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0104-improved-integers.md)) |
| Zig | `@intCast` panics, "integer does not fit"; a compile error while compiling | `@truncate`, always well defined |
| Julia | `UInt8(300)` raises `InexactError` | `300 % UInt8` wraps ([Julia base](https://docs.julialang.org/en/v1/base/base/)) |
| Rust | `as` **truncates silently** (`1234u16 as u8 == 210`) | `u8::try_from(x)` gives a `Result` |
| Go | truncates silently; a constant that doesn't fit is a compile error | — |

**A whole number to a decimal that can't hold it exactly** (2⁵³ + 1 to f64): everyone rounds to the nearest without a word (Rust `as`, Julia, Go, Zig's `@floatFromInt`). Rust has no lossless `From<i64>` for f64, so the lossy conversion must be written `as`; Zig converts implicitly only when lossless; Swift's `Double(exactly:)` gives nil.

**Mixing types** (`i32 + i64`): Rust, Swift, Go and Odin refuse; Zig allows only widening (`i8 + i16` is `i16`); Nim, Julia and C promote. Everyone with refusal lets a written number take the other side's type (Go's untyped constants, Swift's literals), a misfit a compile error, as Caracal already does.

**Signed against unsigned** (`u64 < i64`): Rust refuses; **Swift compares them correctly** (SE-0104's mixed `== < <=`), while still refusing mixed arithmetic; C converts to unsigned, the classic `-1 > 0u` bug.

## 4. Powers

| Language | `2^-1` | Whole `^` whole | How |
|---|---|---|---|
| Python | `0.5`: a negative exponent makes it a float | int, no overflow | [expressions](https://docs.python.org/3/reference/expressions.html#the-power-operator) |
| Julia | written `2^-1` is `0.5` (`literal_pow` gives `inv(x)`); `3^p` with `p = -1` at run time: `DomainError` | Int, **wraps** (`10^19 > 0` is false) | repeated squaring ([intfuncs.jl](https://github.com/JuliaLang/julia/blob/master/base/intfuncs.jl)) |
| Fortran | `2**(-1)` is `0`, gfortran warns | integer | |
| Nim | refused: the exponent is `Natural` ("use pow") | T | [math](https://nim-lang.org/docs/math.html) |
| Rust | can't be written: `pow(exp: u32)` | same type; `checked_pow`, `wrapping_pow`, `strict_pow` | [u32](https://doc.rust-lang.org/std/primitive.u32.html) |
| Zig | `std.math.powi` gives `error.Underflow` for y < 0, `Overflow` | T | [powi.zig](https://github.com/ziglang/zig/blob/master/lib/std/math/powi.zig) |
| Swift | no power operator | — | |

**Decimal powers in LLVM:**

- **`llvm.powi` isn't reproducible:** its multiplications happen in "an unspecified sequence of rounding operations" ([LangRef](https://llvm.org/docs/LangRef.html)); LLVM folds it while compiling as if it were `pow`, so a constant can differ from the same sum at run time, an open bug ([#65088](https://github.com/llvm/llvm-project/issues/65088)). Rust warns its `powi` "can even differ within the same execution" ([f64](https://doc.rust-lang.org/std/primitive.f64.html#method.powi)). For Caracal's rule 9 (the same source, the same results) `powi` is out.
- **`pow(x, 2.0)` becomes `x*x` exactly, with no fast-maths flag;** `pow(x, 0.5)` becomes `sqrt` with a fix for `-0.0` and `-inf`; turning `pow(x, n)` into multiplications needs `afn`, an approximation ([SimplifyLibCalls.cpp](https://github.com/llvm/llvm-project/blob/main/llvm/lib/Transforms/Utils/SimplifyLibCalls.cpp)).
- **Julia:** `x^2` and `x^3` are written-out multiplications; a run-time `x^n` uses "compensated power by squaring", carrying the lost low bits, reliable for |n| < 2²⁰, then an extended log and exp ([pow.jl](https://github.com/JuliaLang/julia/blob/master/base/special/pow.jl)).
- **So for Caracal:** small written exponents become multiplications (`x^2` is `x*x`, the same in every build); others, a routine of our own in the runtime, reproducible on every system.

## 5. Constants worked out while compiling

| Language | How | Overflow | A loop between constants |
|---|---|---|---|
| **Zig** `comptime` | The compiler interprets the code; a limit of 1,000 backward jumps (`@setEvalBranchQuota`); top-level names in any order, analysed only when used | A compile error, "overflow of integer type 'u8' with value '256'", with the comptime call stack | "dependency loop detected" |
| **Rust** `const`, `const fn` | An interpreter over its MIR, the same engine as Miri ([dev guide](https://rustc-dev-guide.rust-lang.org/const-eval/interpret.html)) | A compile error ([const eval](https://doc.rust-lang.org/reference/const_eval.html)) | E0391 "cycle detected", a chain of "which requires" notes |
| **C++** `constexpr` | Clang's own evaluator | Undefined behaviour, `1e300 * 1e300` and `2.0 / 0.0` all make it not a constant ([cppreference](https://en.cppreference.com/w/cpp/language/constant_expression.html)) | — |
| **Nim** `const` | Its VM | *(unconfirmed)* | Order matters: names must come first |
| **Swift** | Nothing while compiling: globals are worked out lazily on first use | at run time | — |

- **Decimals while compiling:** Rust's RFC 3514 makes `+ - * / % sqrt mul_add` give the same bits while compiling as when running, except NaN's bits ([RFC 3514](https://rust-lang.github.io/rfcs/3514-float-semantics.html)). Zig's `comptime_float` is f128.
- **LLVM's folding isn't a safe evaluator:** it folds `pow`, `exp` and the like "using the host native double versions", the compiling machine's maths library ([ConstantFolding.cpp](https://github.com/llvm/llvm-project/blob/main/llvm/lib/Analysis/ConstantFolding.cpp)). Caracal's `const` needs its own evaluator, and its maths functions the same code as the runtime's, so `const` and a run-time sum agree bit for bit.

## 6. Ranges as values

| Language | Written | Step | `1 .. 0` | Up to the type's largest |
|---|---|---|---|---|
| Rust | `a..b`, `a..=b` | `.step_by(n)` | empty | `RangeInclusive` carries an `exhausted` flag so `0..=255u8` stops ([range.rs](https://github.com/rust-lang/rust/blob/main/library/core/src/ops/range.rs)) |
| Swift | `a..<b`, `a...b` | `stride(from:to:by:)` | **traps**: "ClosedRange requires lowerBound <= upperBound" | its index has a "past the end" case |
| Kotlin | `..`, `..<`, `downTo` | `step`: `1..9 step 3` is 1, 4, 7 | empty | *(unconfirmed)* |
| Julia | `a:b`, `a:s:b` | middle | empty | stops when `i == last`, safe at the maximum ([range.jl](https://github.com/JuliaLang/julia/blob/master/base/range.jl)) |
| Python | `range(a, b, s)` | third argument | empty | big integers |

- **A range including its end was slow in Rust:** an inclusive loop took 13.65 s against 0.02 s, the vectorizer refusing its loop and the extra flag ([#45222](https://github.com/rust-lang/rust/issues/45222), closed Jul 2026). Rust's new ranges (RFC 3550, edition 2024) keep the flag out of the range itself, in its iterator ([RFC 3550](https://rust-lang.github.io/rfcs/3550-new-range.html)). Caracal's `for` over `..` already ends by testing `i == last` before stepping ([LOWERING.md](LOWERING.md)).
- **Decimal steps:** Julia allows `0:0.1:1`, computing each value from a count fixed at the start in double-double precision, so `(0.1:0.1:0.3)[3] == 0.3` ([twiceprecision.jl](https://github.com/JuliaLang/julia/blob/master/base/twiceprecision.jl)). numpy's `arange` adds the step and its count can overshoot the end; its docs prefer `linspace`, a count of points including the end ([arange](https://numpy.org/doc/stable/reference/generated/numpy.arange.html)). Kotlin's decimal ranges can't be looped over, only tested with `in`. So: never add the step repeatedly; `start + i * step` with the count fixed up front.
- **Open at the start:** only **Raku** (`1^..5`, `1..^5`, `1^..^5`, [Range](https://docs.raku.org/type/Range)) and **Groovy 4** (`0<..5`, `0<..<5`) have it. Groovy shipped bugs with it twice: stepping gave wrong values, and one compile mode lost the open start, so `5 in (5<..20)` was true ([GROOVY-10496](https://issues.apache.org/jira/browse/GROOVY-10496)). Maths writes `(a, b]` or, after ISO 31-11 and Bourbaki, `]a, b]` ([Interval](https://en.wikipedia.org/wiki/Interval_(mathematics))).

## 7. Untyped parameters

| Language | Rule |
|---|---|
| **Julia** | Compiles a function once per combination of argument types; doesn't specialise on `Function`, `Type` and `Vararg` arguments just passed on, for compile speed ([performance tips](https://docs.julialang.org/en/v1/manual/performance-tips/#Be-aware-of-when-Julia-avoids-specializing)) |
| **C++20** | `auto x` makes an abbreviated template; a concept constrains it, `Hashable auto x` ([dcl.spec.auto](https://eel.is/c++draft/dcl.spec.auto.general)) |
| **Zig** | `x: anytype`, "compile-time duck typing" |
| **Nim** | `a, b: auto` means `[T1, T2](a: T1, b: T2)` |
| **Crystal** | No type: "every method invocation with a different type combination results in a different method instantiation" ([type restrictions](https://crystal-lang.org/reference/latest/syntax_and_semantics/type_restrictions.html)) |
| **Mojo** | **Dropped them in v25.3 (May 2025):** untyped `def` arguments were the dynamic type `object`, which "led to a variety of problems"; every parameter now needs a type ([changelog](https://docs.modular.com/mojo/changelog/v0.25.3/)) |

- Mojo's problem was a dynamic catch-all type, not copies per type: Caracal's design is Julia's and Crystal's.
- **Messages:** an unconstrained C++ template gives about 50 lines for `std::sort` on a list; a concept gives one, "concept RandomAccessIterator was not satisfied" ([constraints](https://en.cppreference.com/w/cpp/language/constraints.html)). A Caracal message names the line in the body and the call that made it.
- **Cost** grows with the type combinations actually called, cached by (function, argument types). Rust's fix for copies: a thin generic shell over one plain inner function (`std::fs::read`) ([monomorphization](https://rustc-dev-guide.rust-lang.org/backend/monomorph.html)).

**Recursion without written types:** C++'s rule, "once a non-discarded return statement has been seen in a function … the return type deduced from that statement can be used in the rest of the function", with the standard's own example `auto sum(int i) { if (i == 1) return i; else return sum(i-1)+i; }`; a use before any `return` is an error ([dcl.spec.auto.general](https://eel.is/c++draft/dcl.spec.auto.general) p13). D has the same rule *(unconfirmed)*. Julia iterates to a fixed point, widening to keep it finite ([JuliaHub](https://juliahub.com/blog/inference-convergence-algorithm-in-julia)); Haskell needs a signature for recursion at another type ([Haskell 2010 §4.5](https://www.haskell.org/onlinereport/haskell2010/haskellch4.html)).

## 8. Tuples

- **Names are part of the type** in Swift ("that name is part of the type"; an unnamed tuple converts to a named one), Nim (same names, same order) and Julia (`NamedTuple{(:a, :b)}`) ([Swift types](https://github.com/swiftlang/swift-book/blob/main/TSPL.docc/ReferenceManual/Types.md), [Nim](https://nim-lang.org/docs/manual.html), [Julia types](https://docs.julialang.org/en/v1/manual/types/)). Python's `namedtuple` is a class that "can be used wherever regular tuples are used". Rust's tuples have no names; Go has several return values but no tuple value.
- **Unpacking and `_`:** Rust `let (a, _) = …` (`_` doesn't even move), `..` for the rest; Go `_, y, _ := f()`; Julia `x, y = f()` and by name `(; b, a) = nt` ([Rust patterns](https://doc.rust-lang.org/reference/patterns.html), [Julia functions](https://docs.julialang.org/en/v1/manual/functions/)).
- **At machine level:** LLVM returns a struct directly, `ret { i64, double }`, "fine … to represent the return of multiple values in registers" ([performance tips](https://llvm.org/docs/Frontend/PerformanceTips.html)). Windows' C convention returns only 1, 2, 4 or 8 bytes in RAX, a 16-byte pair through memory ([x64 convention](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention#return-values)). **LLVM's `swiftcc` returns in RAX, RDX, RCX, R8 and XMM0–3**, on Windows too ([X86CallingConv.td](https://github.com/llvm/llvm-project/blob/main/llvm/lib/Target/X86/X86CallingConv.td), [Swift's convention](https://github.com/swiftlang/swift/blob/main/docs/ABI/CallingConvention.rst)); too many and LLVM passes a hidden pointer itself. So Caracal's own calls can return small tuples in registers; the C convention stays for calling C.

## 9. Named arguments and defaults

| Language | Positional after named | Default using an earlier parameter | When a default is worked out |
|---|---|---|---|
| Python | no; `/` and `*` mark positional-only and named-only | *(unchecked)* | **once, at definition**: the `L=[]` pitfall ([tutorial](https://docs.python.org/3/tutorial/controlflow.html)) |
| Swift | labels required, in order | — | at each call ([declarations](https://github.com/swiftlang/swift-book/blob/main/TSPL.docc/ReferenceManual/Declarations.md)) |
| Kotlin | since 1.4, if in the right place ([1.4](https://kotlinlang.org/docs/whatsnew14.html)) | *(unconfirmed)* | at each call *(unconfirmed)* |
| Julia | named after `;`, not used to choose a method | **yes**, "only previous arguments are in scope" | when left out |
| Nim | yes, the rest bound in order | — | "reevaluated every time" |
| C# | only in the right place | no: constants only | **written into the caller's program**: changing a default needs every caller rebuilt ([Lippert](https://ericlippert.com/2011/05/19/optional-argument-corner-cases-part-four/)) |
| C++ | no names; defaults only at the end | no | at the call |

- **A function as a value loses its defaults:** "default arguments are not part of the function type" in C++ ([cppreference](https://en.cppreference.com/w/cpp/language/default_arguments.html)); Swift's argument names aren't part of a function's type either.
- **Three ways to compile a default:** the caller fills it in (C++, C#: free, a versioning hazard for libraries built apart); the callee as extra methods (Julia); one hidden function with a mask (Kotlin *(unconfirmed)*). Caracal compiles a whole program at once, so the caller fills it in; a library cached apart would need its defaults recorded with it.

## 10. What's open for Caracal

The research leaves these choices for the user, one at a time:

- **Wrapping's spelling:** operators (Zig's `+%`, Swift's `&+`), functions (Rust's `wrapping_add`), a type (`Wrapping`) or a block (C#'s `unchecked`).
- **`->` to a smaller whole type that doesn't fit:** stop the program (Swift, Zig, Julia) or cut the bits (Rust, Go); and how a program asks for the other.
- **A whole number to a decimal that can't hold it exactly** (`i64 -> f32`): round silently, as everyone does, or refuse what can't always be exact, as Rust's `From` and Zig's implicit rule do.
- **Mixed signs in a comparison** (`u64 < i64`): an error, or Swift's correct comparison.
- **`2^-1` on whole numbers:** a decimal (Python), an error (Nim, Zig, Julia at run time), or 0 (Fortran).
- **A step in a range:** `0 .. 10 by 0.5` (plotting.md uses it, undecided), Kotlin's `step`, Julia's middle value; decimal ranges by count.
- **Open-start ranges** (`1 >.. 5`): only Raku and Groovy have them, Groovy with bugs.
- **Untyped recursion:** C++'s rule, the `return` above the self-call settling the type.
- **Tuples:** whether names are part of the type, and Julia's unpacking by name.
- **Named arguments:** positional after named, a default using an earlier parameter, defaults worked out at each call.
