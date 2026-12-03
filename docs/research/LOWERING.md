# Lowering: run-time errors, checked arithmetic and loops

Research for phase 2's `lower-slice` step (ROADMAP.md): what turning a checked program (i64, f64, booleans, functions, `if`, `while`, `for`) into LLVM IR must decide that the design doesn't say yet. The target is `x86_64-pc-windows-msvc` with no C library ([BACKEND_WINDOWS.md](BACKEND_WINDOWS.md)). Checked Dec 2 2026; anything unchecked is marked *(from memory)*.

## 1. Run-time errors (panics) elsewhere

| Language | Overflow | Division by zero | Where, exit code | Source |
|---|---|---|---|---|
| **Rust** | `attempt to add with overflow` (also subtract, multiply, negate); on in debug builds, off (wrapping) in release | `attempt to divide by zero` *(from memory)* | stderr; exit code 101 | [overflow_panic.rs](https://doc.rust-lang.org/beta/src/core/num/imp/overflow_panic.rs.html), [panic!](https://doc.rust-lang.org/std/macro.panic.html), [set_hook](https://doc.rust-lang.org/std/panic/fn.set_hook.html), [Reference](https://doc.rust-lang.org/reference/expressions/operator-expr.html) |
| **Swift** | Traps, in every build but `-Ounchecked` *(from memory)*; prints nothing, a debugger shows "Swift runtime failure: arithmetic overflow" | Traps | Trap instruction (`ud2` on x86) | [AdvancedOperators](https://github.com/swiftlang/swift-book/blob/main/TSPL.docc/LanguageGuide/AdvancedOperators.md), [runtime-failure.swift](https://sources.debian.org/src/swiftlang/6.0.3-2/swift/test/DebugInfo/runtime-failure.swift), [SR-15209](https://bugs.swift.org/browse/SR-15209) |
| **Zig** | `thread 3050386 panic: integer overflow`, then `file.zig:3:7`, the line with a caret, and the stack; in Debug and ReleaseSafe | `division by zero` *(from memory)* | stderr *(from memory)*; Windows: exit code 3 | [Overview](https://ziglang.org/learn/overview/), [process.zig `abort`](https://github.com/ziglang/zig/blob/master/lib/std/process.zig) |
| **Go** | None: "Overflow does not cause a run-time panic"; it wraps | `panic: runtime error: integer divide by zero`, then the stack | stderr; exit code 2 | [Spec](https://go.dev/ref/spec#Integer_overflow), [panic.go](https://github.com/golang/go/blob/master/src/runtime/panic.go), [runtime](https://pkg.go.dev/runtime) |
| **Python** | None: whole numbers grow without limit | `ZeroDivisionError: division by zero` with a traceback | stderr; exit code 1 | [longobject.c](https://github.com/python/cpython/blob/main/Objects/longobject.c), [sys](https://docs.python.org/3/library/sys.html) |

- **Rust's full shape:** `thread 'main' panicked at src/main.rs:4:6:` then the message, then `note: run with RUST_BACKTRACE=1 environment variable to display a backtrace` ([Book 9.1](https://doc.rust-lang.org/book/ch09-01-unrecoverable-errors-with-panic.html)). The call stack is off by default, and "debug symbols must be enabled" for it to name lines.
- **Rust prints no numbers at run time:** its compiler shows "attempt to compute `255 + 1`, which would overflow", but the comment says "we deliberately show more details here than we do at runtime, such as the actual numbers that overflowed -- it is much easier to do so here" ([terminator.rs](https://github.com/rust-lang/rust/blob/master/compiler/rustc_middle/src/mir/terminator.rs)). Caracal's sample "255 + 1 doesn't fit in u8" needs the two numbers passed to the panic code.
- **Swift's other failures** print `file:line: Fatal error: message` ([Assert.cpp](https://github.com/swiftlang/swift/blob/main/stdlib/public/stubs/Assert.cpp)); a bare trap is what keeps its checks cheap.
- **Go's stack needs no debug info:** Go keeps its own table of addresses to lines in every program *(from memory)*; it prints the stack by default.

### Exit codes on Windows

| How the program ends | Exit code | Source |
|---|---|---|
| A trap (`llvm.trap`, `ud2`): an illegal instruction nobody handles | `0xC000001D` STATUS_ILLEGAL_INSTRUCTION; the process ends with the exception code *(from memory)* | [NTSTATUS](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/596a1078-e883-4972-9bbc-49e60bebca55) |
| The CPU's own division by zero (`idiv`) | `0xC0000094` | same |
| `__fastfail` (`int 0x29`): ends at once, "no exception handlers are invoked" | `0xC0000409` | [__fastfail](https://learn.microsoft.com/en-us/cpp/intrinsics/fastfail) |
| `ExitProcess(n)` after printing | `n`: Rust 101, Go 2, Zig 3 | above |

A code like `0xC000001D` can't exist on Linux, where exit codes are 0 to 255 *(from memory)*, so a printed message plus a small fixed number is the only shape that works the same everywhere.

### The call stack

- **Capturing it is easy:** `RtlCaptureStackBackTrace` in ntdll fills an array with return addresses ([docs](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlcapturestackbacktrace)); on x64 Windows every function that uses stack space or calls another must have unwind tables, and LLVM writes them for our `nounwind` functions only with `uwtable` ([CALL_STACK.md](CALL_STACK.md)).
- **Naming the lines is the work:** an address becomes `update game.car:12` only with a table from the compiler (Go's way) or by reading the PDB (DbgHelp, Rust's way on Windows; [CALL_STACK.md](CALL_STACK.md)). Without one, it prints bare addresses.
- **The panic's own place needs neither:** the compiler knows each check's file, line and column, and passes them as constants.

## 2. Overflow checks in LLVM

- **The intrinsics:** `llvm.sadd.with.overflow.i64(a, b)` returns `{i64, i1}`: the wrapped sum and a bit saying whether it overflowed; likewise `ssub` and `smul`. LangRef's own example branches on the bit: `br i1 %obit, label %overflow, label %normal` ([LangRef](https://llvm.org/docs/LangRef.html#llvm-sadd-with-overflow-intrinsics)).
- **Negation:** `-x` is `0 - x` through `ssub.with.overflow`; only `-i64.min` overflows. Rust panics with "attempt to negate with overflow"; Go leaves it unchanged ([Rust Reference](https://doc.rust-lang.org/reference/expressions/operator-expr.html)).
- **The panic function:** `cold` tells LLVM the function "is rarely called", and blocks leading to it get low weight; `noreturn` says it never returns ([LangRef, attributes](https://llvm.org/docs/LangRef.html#function-attributes)). `llvm.trap` is itself `cold noreturn nounwind`.
- **Rust:** a branch to a separate `panic` block calling a `#[cold]` function; "there's no need to `expect` it", as cold already marks the path ([block.rs](https://github.com/rust-lang/rust/blob/master/compiler/rustc_codegen_ssa/src/mir/block.rs)). The panic functions are `#[cold]` and `#[track_caller]`, so the reported place is the caller's ([overflow_panic.rs](https://doc.rust-lang.org/beta/src/core/num/imp/overflow_panic.rs.html)).
- **Swift:** wraps the overflow bit in `llvm.expect(cond, false)`, then branches to a fail block holding `llvm.trap`, one per check "so that we can map the failure back to a source line" ([IRGenFunction.cpp](https://github.com/swiftlang/swift/blob/main/lib/IRGen/IRGenFunction.cpp)).

### What checks cost

| Measurement | Cost | Source |
|---|---|---|
| bzip2, clang overflow checks that trap | compress 1%, decompress 0% | [Dan Luu](https://danluu.com/integer-overflow/) |
| bzip2, same checks with messages (older clang) | 28% and 9%: the message path spoiled optimisation, fixed in clang 3.8 and gcc 5 | same |
| A plain summing loop | 4 to 6 times slower: checks stop the loop using vector instructions | same |
| Estimates | "a few percent" (Luu, about 3%), "about 5%" (Regehr) | same |
| Rust's own compiler | "perf neutral in almost all of the compiler", a few hot spots excepted | [int_overflow.rs](https://doc.rust-lang.org/nightly/nightly-rustc/src/rustc_serialize/int_overflow.rs.html) |

The claimed 0 to 5% holds for ordinary code. No source gave a number for Swift; the big exception is tight loops that could have used vector instructions.

## 3. Floored division and remainder

LLVM's `sdiv` rounds toward zero, and `srem` takes the sign of the left side. For both, "Division by zero is undefined behavior", and so is `i64.min / -1`, even for `srem` ([LangRef sdiv, srem](https://llvm.org/docs/LangRef.html#sdiv-instruction)). Undefined means LLVM may assume it never happens, so both cases need a check *before* the instruction.

| Language | Rounds | `-7 // 2`, `-7 % 2` | `7 // -2`, `7 % -2` | Source |
|---|---|---|---|---|
| **Python** `//`, `%` | Down | -4, 1 | -4, -1 | [longobject.c](https://github.com/python/cpython/blob/main/Objects/longobject.c) |
| **Julia** `fld`, `mod` | Down | -4, 1 | -4, -1 | [div.jl](https://github.com/JuliaLang/julia/blob/master/base/div.jl), [int.jl](https://github.com/JuliaLang/julia/blob/master/base/int.jl) |
| **Rust** `div_euclid`, `rem_euclid` | So that 0 ≤ r < \|b\| | -4, 1 | **-3, 1** | [i64](https://doc.rust-lang.org/std/primitive.i64.html) |
| **C, LLVM, Rust** `/`, `%` | Toward zero | -3, -1 | -3, 1 | LangRef |

- **Euclid differs from floor** only when the divisor is negative: Rust's docs say it rounds "towards +infinity" then. Caracal's rule `-7 % 3 == 2` with `(a // b) * b + a % b == a` is floor, as in Python and Julia. Rust's floor version, `div_floor`, is still unstable.
- **The fix-up:** take `q = sdiv a, b` and `r = srem a, b`; if `r ≠ 0` and `r` and `b` have different signs, then `q - 1` and `r + b`. CPython does the same with single-digit numbers ("Either 'a' or 'b' is negative": `-1 - (left - 1) / right`). Julia's `mod` is `r + ifelse(signbit(r ⊻ y) & (r != 0), y, 0)`, which "cannot overflow".
- **Julia's faster floor:** nudge `a` one step toward zero when the signs differ, so one truncated division gives the floor, with no multiply-back (Granlund and Montgomery 1994); a constant divisor then becomes a multiply and shift. It checks `y == 0` and `x == typemin & y == -1` first and throws `DivideError`.
- **`i64.min // -1`** is 2⁶³, which doesn't fit: an overflow. `i64.min % -1` is 0 and fits, but `srem` is still undefined there: Julia returns 0 by testing `y == -1` first; Rust panics ("attempt to calculate the remainder with overflow"), in every build.

### Decimals

- **`/` by zero:** IEEE 754 gives `inf` (or `-inf`), and `0.0 / 0.0` gives `nan` *(from memory)*. Go leaves it "not specified beyond the IEEE 754 standard" ([Spec](https://go.dev/ref/spec#Floating-point_operators)). **Python is the odd one:** `1.0 / 0.0`, `//` and `%` all raise `ZeroDivisionError` ([floatobject.c](https://github.com/python/cpython/blob/main/Objects/floatobject.c)).
- **Python's float `%` and `//`:** `mod = fmod(a, b)`; if it is non-zero and its sign differs from `b`'s, add `b` and take one off the quotient; a zero remainder gets `b`'s sign; the quotient `(a - mod) / b` is then snapped to the nearest whole number, as it "may not be an exact integral value".
- **`frem` is `fmod`:** LLVM's `frem` gives "the same output as a libm `fmod`", and "is implemented as a call to libm's `fmod` for some targets" ([LangRef](https://llvm.org/docs/LangRef.html#frem-instruction)). x86-64 is one of them, even with SSE4.1, and so is `llvm.floor` without SSE4.1 (measured, [PRINT_DECIMALS.md](PRINT_DECIMALS.md)): with no C library, Caracal's runtime must supply `fmod` and `floor`, or the link fails.

## 4. A `for` loop's last round

`for i in 1 .. b` with `b = i64.max`: the naive "add 1, then test `i <= b`" overflows after the last round, so it either panics or loops forever.

| Language | How | Source |
|---|---|---|
| **Rust** `a..=b` | An `exhausted` flag: yield while `start < end`, then set the flag and yield `end` once | [range.rs](https://github.com/rust-lang/rust/blob/master/library/core/src/ops/range.rs), [iter/range.rs](https://github.com/rust-lang/rust/blob/master/library/core/src/iter/range.rs) |
| **Swift** `ClosedRange` | Its position is `inRange(x)` or `pastEnd`; after `x == upperBound` comes `pastEnd`, with no addition | [ClosedRange.swift](https://github.com/swiftlang/swift/blob/main/stdlib/public/core/ClosedRange.swift) |
| **Julia** `a:b` | `i == last(r) && return nothing` before `i + step` | [range.jl](https://github.com/JuliaLang/julia/blob/master/base/range.jl) |
| **Zig** | `for (a..b)` has only the exclusive form *(from memory)* | |

**The lowering that needs no flag:** test before adding.

```
if a <= b:
    i = a
    loop:
        body                  # continue jumps to "if i == b"
        if i == b: leave
        i = i + 1             # can't overflow: i < b here
```

The exclusive `a ..< b` is the plain `while i < b: body; i = i + 1`: `i + 1` is at most `b`, so it never overflows. Both evaluate `b` once, before the loop.

## 5. Locals: an `alloca` each

- **The standard way:** "Each mutable variable becomes a stack allocation", then the `mem2reg` pass turns them into registers; "we highly recommend that you depend on it", and "clang uses this technique" ([Kaleidoscope 7](https://llvm.org/docs/tutorial/MyFirstLanguageFrontend/LangImpl07.html)).
- **Two conditions:** `mem2reg` "only looks for alloca instructions in the entry block", and only promotes those used by plain loads and stores. So every `alloca` goes at the top of the function, wherever the variable is written.
- **Why:** "Proven and well tested", "Extremely Fast", and "Needed for debug info generation": debug info needs the variable's address.
- **At -O0** nothing promotes them, so locals stay on the stack: slower, but correct and easy to debug, as Clang's -O0 *(from memory)*.

## 6. Short-circuit `and` and `or`

Clang lowers `a && b` with blocks `land.rhs` and `land.end`: test `a`; if false, jump straight to the end; else compute `b` in `land.rhs`; at the end a `phi` of type `i1` picks `false` or `b` ([CGExprScalar.cpp](https://github.com/llvm/llvm-project/blob/main/clang/lib/CodeGen/CGExprScalar.cpp)). `||` is the mirror image (`lor.rhs`, `lor.end`). With allocas, a store into a temporary instead of the `phi` also works.

## 7. Comparing decimals and `nan`

`fcmp` has two versions of each test: *ordered* (`oeq`, `olt`, …) is false if either side is `nan`; *unordered* (`ueq`, `une`, …) is true then ([LangRef fcmp](https://llvm.org/docs/LangRef.html#fcmp-instruction)).

- **C (Clang):** `==` is `oeq`, `!=` is `une`, `<` is `olt` ([CGExprScalar.cpp](https://github.com/llvm/llvm-project/blob/main/clang/lib/CodeGen/CGExprScalar.cpp)); so `nan != nan` is true.
- **Rust:** `==` is `RealOEQ`, `!=` is `RealUNE` ([base.rs](https://github.com/rust-lang/rust/blob/master/compiler/rustc_codegen_ssa/src/base.rs)); the same.
- **Python:** `x == x` is false and `x != x` is true for `nan`, "compliant with IEEE 754" ([Expressions](https://docs.python.org/3/reference/expressions.html#value-comparisons)).

So `!=` is exactly "not `==`", and `<`, `<=`, `>`, `>=` are all false with a `nan`.

## What this means for Caracal

- **Checks:** each `+ - *` and negation on i64 uses the `with.overflow` intrinsic and branches to a block calling a `cold noreturn` panic function with both numbers and the place. The numbers are only gathered on that cold path, so the fast path stays one add and one branch.
- **One panic function per kind** (overflow, division by zero, failed `assert`) in Caracal's runtime: it writes the message to stderr with `WriteFile`, then `ExitProcess` with one fixed code. A trap gives no message, so it's out.
- **`//` and `%`:** check `b == 0` (panic "division by zero") and `a == i64.min and b == -1` before `sdiv`/`srem`, then the sign fix-up. Julia's single-division trick can come with the optimiser work.
- **Decimals:** `/` by zero gives `inf` or `nan` as IEEE says, matching the decided "decimals become `inf`"; `//` and `%` follow CPython's `_float_div_mod`. The runtime brings its own `fmod` and `floor`.
- **Loops:** test before adding, as above; no flag needed.
- **Locals:** one `alloca` each in the entry block; `and`/`or` with branches; `==` is `oeq`, `!=` is `une`, the rest ordered.

### Design questions for the user

**A. What a run-time error prints.** For `x += 1` overflowing at `game.car:12:7`:

- **A1, the compiler's message shape** (Rust's look, already Caracal's):
  ```
  error at run time: 255 + 1 doesn't fit in u8
   --> game.car:12:7
  ```
  Pro: one shape for every message Caracal prints; editors and people learn it once. Con: two lines instead of one.
- **A2, one line,** as Swift and C compilers do: `game.car:12:7: overflow: 255 + 1 doesn't fit in u8`. Pro: short, easy to search for. Con: a second shape to learn.
- **Recommendation: A1,** with the source line and caret added once the program can carry its source text.

**B. stderr or stdout.** **B1, stderr** (Rust, Go, Zig, Python): output piped to a file stays clean and the error still shows. **B2, stdout:** one stream, the error lands right after the last print. **Recommendation: B1,** writing out any buffered `print` text first, so the order on screen stays right.

**C. The exit code.**

- **C1, 101** (Rust): rare enough not to clash with a program's own codes. Con: a number to remember.
- **C2, 2** (Go): small, but programs and shells often use 2 for "wrong arguments" *(from memory)*.
- **C3, 1** (Python): the usual failure code, but then a panic looks like any failure, and Caracal may want 1 for an uncaught error from `raises`.
- **C4, a trap's code** (Swift on Windows: `0xC000001D`): no runtime code needed, but no message, and Linux can't express it.
- **Recommendation: C1,** one named constant, the same on Windows, Linux and ClowderOS, kept apart from the code for an uncaught error.

**D. When the call stack comes.** The design says a panic prints "the call stack".

- **D1, now:** needs a table from addresses to functions and lines in every program, or reading the PDB. Pro: the full promise from day one. Con: a research step of its own, and debug info, before any program runs.
- **D2, the place now, the stack in its own step:** phase 2 prints file:line:column, which needs no debug info; the stack gets its own roadmap step with research (Go's built-in table vs Rust's PDB reading). Pro: the panic is already useful, and the stack gets designed properly. Con: the promise is half-kept for a while.
- **Recommendation: D2.**

**E. `i64.min % -1`.** **E1, 0** (Julia, Python): the true answer, and it fits. **E2, panic** (Rust): simpler, `//` and `%` fail together. **Recommendation: E1:** a panic should mean the answer doesn't fit, and here it does.

**F. A decimal divided by zero.** **F1, `inf` or `nan`** (IEEE, Julia, Rust, Go, C): no check, and it matches the decided "decimals become `inf`". **F2, panic as Python does:** catches a bug early, but costs a check on every decimal division and breaks formulas that rely on `inf`. **Recommendation: F1.**
