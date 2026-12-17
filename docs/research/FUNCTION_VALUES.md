# Functions as values

How other languages do unnamed functions and functions passed around, read on Dec 8 2026 before building `x => x^2` ([functions](../design/functions.md)). *(Unconfirmed)* marks what was only seen in a summary of the page, *(from memory)* what wasn't read.

A function that uses a variable from around it, such as `k` in `x => k * x`, *captures* it.

## 1. What a captured variable means

```
k := 2.0
scale := x => k * x
k = 10.0
scale(1.0)          # 2.0, the k of then, or 10.0, the k of now?
```

| | `scale(1.0)` | Changing `k` inside |
|---|---|---|
| Python, Julia, C#, Nim, Go, Swift *(Nim unconfirmed; Go and Swift from memory)* | 10.0 | Yes; in Python only with `nonlocal` *(from memory)* |
| C++ `[k]` | 2.0 | Only its own copy, and only with `mutable` |
| C++ `[&k]` | 10.0 | Yes |
| Rust | `k = 10.0` is an error while `scale` is still used *(from memory)* | Yes, if nothing else uses `k` meanwhile |
| Rust `move` | 2.0 | Only its own copy |
| Mojo `{imm k}`, `{mut k}`, `{var k}` | a look, a change, a copy | `{mut k}` |
| Odin, Zig | no captures | |

- **The loop trap of "the variable itself":** Python's `squares.append(lambda: x**2)` over `range(5)` gives five functions all returning 16, as `x` "is accessed when the lambda is called — not when it is defined" ([FAQ][py]). Go had the same, "one of the most common Go mistakes", with "production problems at many companies", and planned a new variable per round for Go 1.22 ([blog][go]). Nim's `capture` macro exists for it ([sugar][nim-sugar]).
- **Its speed trap:** Julia puts a captured variable in a "heap-allocated box" with "run-time type dispatch for each occurrence"; its docs' cure is a copy, `let r = r` ([tips][jl-tips]).
- **Its memory trap:** "C++ closures do not extend the lifetimes of objects captured by reference" ([cppreference][cpp]). The Core Guidelines: by reference when "used locally, including passed to algorithms" (F.52), never when "returned, stored on the heap, or passed to another thread" (F.53, [guidelines][core]).
- **Without a garbage collector:** Odin has none, as "some form of automatic memory management is required" for closures under one procedure type ([FAQ][odin]). A Zig proposal says capturing the stack is "normally unsafe, since the lambda may have a lifetime longer than the calling function" ([#6965][zig]).
- **Said or worked out:** Mojo "requires captures to be explicit", a list in `{ }`; its one-line `lambda` looks (`imm`) by default ([closures][mojo-c], [lambda][mojo-l]). Rust works the mode out from the body ([reference][rs-c]). Hylo has `let`, `inout` and `sink` captures, only `sink` always listed ([tour][hylo]).

## 2. Passed to a call, or kept

- **Swift** made "only for this call" the default in Swift 3; keeping one needs `@escaping`. Lattner: "Most functional algorithms written in pure Swift will benefit because they are naturally noescape" ([SE-0103][103]).
- Caracal has that line already: a parameter is looked at, or says `keep` ([parameters](../design/parameters.md)).

## 3. What a function value is while running

- **A type per function:** in Rust a closure has "a unique, anonymous type", about "a struct which contains the captured values" ([closures][rs-c]); a named function is "zero-sized" ([items][rs-i]). Each caller gets its own copy, so the call can be inlined: no cost.
- **A pointer:** one type for every function of the same shape, needed for a list of them or a choice made while running. Rust turns named functions and closures that capture nothing into one ([pointers][rs-p]); captures need `Box<dyn Fn>` or C++'s `std::function` *(from memory)*.
- **Julia** doesn't always make a copy per function passed in: not when it is only handed on, unless `where {H}` asks ([tips][jl-tips]).

## 4. Writing one

| | One | Two | None |
|---|---|---|---|
| Julia | `x -> x^2` | `(x, y) -> x + y` | `() -> 4` |
| Nim, C# | `x => x * x` | `(x, y) => x + y` | `() => 4` |
| Mojo | `lambda (x: Int) -> Int: x + 1` | | |

- **Longer bodies:** a block in C# and Rust; one expression only in Mojo's `lambda` and Python's *(Python from memory)*.
- **A parameter without a type:** C++'s `auto` makes a version per type; Rust fixes one type at the first call, so using it with text and then a number is an error ([book][rs-b]); C# refuses `var parse = s => int.Parse(s);` ([C#][cs]).
- **Defaults:** C# allows them where the types are written ([C#][cs]).

## 5. What it means for Caracal

- **A copy per function passed in fits what is built:** `integrate(f, a, b)` leaves `f`'s type out, so it already gets a copy per type of `f`; a function's own type makes `f(x)` a direct call. The cost grows with the different functions passed in, none while running.
- **A copied small capture can't dangle,** has no loop trap and needs no overlap rule, the hole in DESIGN.md's "Still open".
- **A big capture needn't be copied:** for one call it can be looked at, `integrate(t => heights[t], …)`; a function that is kept would take the list over, or ask for `.copy()`.
- **A changing input in a function's type** (checked Dec 17 2026): Swift writes `(inout T) -> U` ([SE-0031][se31]); Mojo writes a convention such as `mut` before an argument, and its `def(...)` type gives types without names ([functions][mojo-f]); how `mut` goes inside one was not found. Rust's is `fn(&mut Vec<f64>) -> i64` *(from memory)*. With a copy per function passed in, `step(ps)` is a direct call either way.
- **Script variables:** a named function doesn't see them, since it may be called above their line. An unnamed one is made at its own line, when they are set, so it can.

## Open questions, in the order they're needed

Decided so far: [functions as values](../design/function-values.md).

- Whether an input's type may be written, `(x: f64) => x^2`, and whether the body may be an instruction, `b => b.x += 1`
- Whether `f: f64 -> f64` fits any function that takes an f64 and gives one, also one with its types left out
- Whether a function in a variable may be replaced by another, `f = cos` after `f := sin`, which needs the pointer form
- Printing and comparing functions; whether one passed as a value keeps its defaults and names; methods and built-in functions, `integrate(sin, …)`

[py]: https://docs.python.org/3/faq/programming.html
[go]: https://go.dev/blog/loopvar-preview
[nim-sugar]: https://nim-lang.org/docs/sugar.html
[jl-tips]: https://docs.julialang.org/en/v1/manual/performance-tips/
[cpp]: https://en.cppreference.com/w/cpp/language/lambda
[core]: https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines
[odin]: https://odin-lang.org/docs/faq/
[zig]: https://github.com/ziglang/zig/issues/6965
[mojo-c]: https://mojolang.org/docs/manual/functions/closures/
[mojo-l]: https://mojolang.org/docs/manual/functions/lambda/
[hylo]: https://docs.hylo-lang.org/language-tour/functions-and-methods
[103]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0103-make-noescape-default.md
[rs-c]: https://doc.rust-lang.org/reference/types/closure.html
[rs-i]: https://doc.rust-lang.org/reference/types/function-item.html
[rs-p]: https://doc.rust-lang.org/reference/types/function-pointer.html
[rs-b]: https://doc.rust-lang.org/book/ch13-01-closures.html
[cs]: https://learn.microsoft.com/en-us/dotnet/csharp/language-reference/operators/lambda-expressions
[se31]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0031-adjusting-inout-declarations.md
[mojo-f]: https://mojolang.org/docs/manual/functions/
