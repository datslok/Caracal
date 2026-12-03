# Number types

Research for building every number type, `i8` to `u64` and `f32` (ROADMAP.md, phase 3), beside [NUMBER_RULES.md](NUMBER_RULES.md). Checked Dec 3 2026; anything unchecked is marked.

## 1. Negating an unsigned number

`-x` where `x` is a `u8`, whose answer fits only when `x` is 0.

| Language | `-x` on an unsigned value | Source |
|---|---|---|
| **Rust** | A compile error, E0600 "cannot apply unary operator `-` to type `u8`", with the note "unsigned values cannot be negated"; `wrapping_neg()` wraps | [Rust's test](https://rust.googlesource.com/rust/+/HEAD/tests/ui/numbers-arithmetic/unary-negation-unsigned-integer-error.stderr) |
| **Swift** | A compile error: prefix `-` comes from `SignedNumeric`, which the unsigned types don't adopt; `0 &- x` wraps | [SignedNumeric](https://developer.apple.com/documentation/swift/signednumeric) |
| **Zig** | Has `-%x`, wrapping negation; whether plain `-x` on a `u8` is a compile error *(unconfirmed)* | [Zig 0.1.1 docs](https://ziglang.org/documentation/0.1.1) |
| **C, Go** | Wraps silently: `-x` is `2⁸ - x` | *(from memory)* |

Decided: a compile error, as Rust and Swift do ([numbers.md](../design/numbers.md)).

## 2. How large a written whole number gets while compiling

`x: u64 = 18446744073709551615`, and sums of written numbers whose middle steps pass the type's range.

| Language | Size while compiling | Source |
|---|---|---|
| **Go** | "Numeric constants represent exact values of arbitrary precision and do not overflow"; a compiler must "represent integer constants with at least 256 bits". The gc compiler stops at 512 bits *(from memory)* | [spec, Constants](https://go.dev/ref/spec#Constants) |
| **Swift** | "Integer literals in Swift source code can express an arbitrarily large value" (`Builtin.IntLiteral`, since Swift 5.0) | [SE-0368](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0368-staticbigint.md) |
| **Zig** | `comptime_int`, "the type of integer literals"; "Integer literals have no size limitation" | [Zig docs](https://ziglang.org/documentation/master/) |
| **Rust** | Read as a `u128`: "If the value does not fit in `u128`, it is a compiler error"; out of its type's range, the `overflowing_literals` lint, deny by default | [Reference, literals](https://doc.rust-lang.org/reference/expressions/literal-expr.html) |
| **Odin** | Untyped constants convert to a type "without precision loss"; their own size not stated | [Odin overview](https://odin-lang.org/docs/overview/) |
| **Nim** | An unsuffixed literal is `int` or `int64`; a `uint64` past that needs `'u64` | [Nim manual](https://nim-lang.org/docs/manual.html) |

Decided: exact at any size, as Go, Swift and Zig ([numbers.md](../design/numbers.md)).

## 3. Printing an f32

- **Shortest digits for f32 too:** Schubfach works for any binary format; Java's `Float.toString` uses it since JDK 19, in `FloatToDecimal` beside `DoubleToDecimal`, by Raffaello Giulietti, checked against all 2³² floats ([the patch](https://mail.openjdk.org/pipermail/core-libs-dev/2019-February/058581.html), [JDK 19 heads-up](https://inside.java/2022/09/23/quality-heads-up/)). That the float case needs 64-bit products where the double needs 128 is *(from memory; checked when built)*. Ryu has a float version, `f2s.c`, beside `d2s.c` ([ulfjack/ryu](https://github.com/ulfjack/ryu); copied into GCC's libstdc++, [f2s.c](https://gnu.googlesource.com/gcc/+/trunk/libstdc++-v3/src/c++17/ryu/f2s.c)).
- **Testing every f32:** there are only 2³², so the whole range can be checked, as Java's was; too slow for the routine tests (seconds per suite), fine as a slow suite.
- **Where Julia's f32 switches to an exponent:** not found in its docs; `print` for `Float32` goes through Ryu's `writeshortest`, with the type mark ([Julia's Ryu.jl](https://sources.debian.org/src/julia/1.5.3%2Bdfsg-3/base/ryu/Ryu.jl)).
- **What others print for `0.1` as an f32:** `0.1` in Rust, Swift, Julia (`0.1f0`) and Java, all shortest-digits *(from memory)*; C's `printf("%g")` widens to double first and shows `0.100000001`.
- **So for Caracal:** the existing double printer's steps, at f32's size, with its own table of powers of ten from the same generator; the layout rules (`.0`, exponent limits, `inf`, `nan`) shared. Decided: a printed f32 reads `0.1`, no type mark (the user's choice, Dec 3 2026, [numbers.md](../design/numbers.md)).

## 4. Decimals worked out from written numbers while compiling

`dt: f32 = 1 / 120`, `print(0.1 + 0.2)`: a formula of written numbers only, which the compiler can work out before the program runs. Two families. Checked Dec 3 2026.

| Language | How it works out `0.1 + 0.2` | Source |
|---|---|---|
| **Go** | Exact: "numeric constants represent exact values of arbitrary precision". `fmt.Println(0.1 + 0.2)` prints `0.3`, while `x := 0.1; y := 0.2; x + y` prints `0.30000000000000004`. `go/constant` keeps a fraction of two big integers while each stays under 4096 bits (`maxExp = 4 << 10`), then switches to a big float | [spec](https://go.dev/ref/spec#Constants), [go/constant](https://go.dev/src/go/constant/value.go), [Go blog](https://go.dev/blog/constants), [the 0.3 question](https://kiwix.lema.org/stackoverflow.com_en_all_2023-11/questions/42153747/why-does-0-1-0-2-get-0-3-in-google-go) |
| **Mojo** | Exact: `FloatLiteral` is "infinite precision", a fraction of two unlimited integers (or nan, inf, -0.0), folded while compiling, becomes `Float64` at run time (Lattner's "Fixing simple literals", Mar 2025, seen only in a mirror) | [FloatLiteral](https://docs.modular.com/mojo/std/builtin/float_literal/FloatLiteral), [literals](https://docs.modular.com/mojo/reference/mojo-literals), [proposal mirror](https://github-users.yhajoa.workers.dev/avioligo/modular/blob/main/mojo/proposals/fixing-simple-literals.md) |
| **Carbon** | Literals are an unlimited integer or a fraction (proposal p0144) | [p0144](https://docs.carbon-lang.dev/proposals/p0144.html) |
| **Zig** | Neither: `comptime_float` is an `f128`, so close but rounded at every step; its forum argues whether that was right | [ziggit](https://ziggit.dev/t/fp-lilteral-constant-precision/10655), [issue 35693](https://codeberg.org/ziglang/zig/issues/35693) |
| **Odin** | Untyped constants become a type only "without precision loss"; their size while compiling not stated | [overview](https://odin-lang.org/docs/overview/), [untyped types](https://www.gingerbill.org/article/2021/03/07/untyped-types/) |
| **Swift, Rust, C++, Python, Julia** | In the type: each written number takes its type first, then each step rounds as the program would; `0.1 + 0.2` is `0.30000000000000004` | *(from memory)* |

- **The cost of exact:** a formula's answer depends on whether its numbers are written in place or held in variables. Go's tracker shows `i + 0.2 == 0.1 + 0.2` false with `i := 0.1` ([issue 2789](https://code.google.com/p/go/issues/detail?id=2789)); Russ Cox called it a question for the spec.
- **The cost of in the type:** a formula of several steps rounds at each (`1 / 3 * 3` in f32), at most a few last-place units, exactly as at run time.
- **Neither can stay exact through `sqrt`, `sin` or π:** a fraction can't hold them, so even Go and Mojo round there.
- **Caracal now:** a mix, each step in f64 then rounded to an f32 at the end, so `1 / 120` as an f32 is rounded twice ([BUILDLOG](../BUILDLOG.md), `f32-reading`).
