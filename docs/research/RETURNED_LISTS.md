# Lists returned from functions

Research for phase 4's step "a list returned from a function" (ROADMAP.md): a function giving back one of its big inputs, `biggest(a, b) := if a > b then a else b`, without a hidden copy. What is decided: [memory](../design/memory.md), [parameters](../design/parameters.md). Checked Dec 14 2026.

| | Giving back an input | What the first line says |
|---|---|---|
| Rust | a look | `longest<'a>(x: &'a str, y: &'a str) -> &'a str`; without `'a`, E0106: "the signature does not say whether it is borrowed from `x` or `y`" ([lifetimes][rust]) |
| Mojo | a look | `-> ref[a, b] String`: "you **must** provide an origin specifier for a `ref` return value" ([lifetimes][mojo]) |
| Hylo | a look, but not from a function | a `subscript`, called with `[ ]`: `min[one, two]` ([subscripts][hylo]); a function must copy ([ownership](OWNERSHIP.md), section 3) |
| Nim | a look, experimental | no origin: it "must borrow from a location that is derived from the first parameter" ([view types][nim]) |
| C++ | a look, unchecked | `const T& max(const T& a, const T& b)` ([max][cpp]) |
| Swift | an error: a borrowed input can't be given away ([ownership](OWNERSHIP.md), section 3) | a way to write what a result depends on was proposed; that pull request is closed, unmerged ([2750][swift]), and what followed it wasn't found |

- **How long the inputs are held:** all that the result may come from, until its last use. Rust: "valid as long as both of the parameters are valid"; Mojo "extends the lifetime of _both_ values as long as the returned reference is live".
- **May the look change it:** in Mojo, only "if **both** `a` and `b` are mutable".
- **Unchecked, it is a known bug:** C++'s `const int& r = std::max(n + 2, n * 2);` is marked "r is dangling" on its own reference page.
- **Methods:** Rust ties a result to `self` with nothing written.

[rust]: https://doc.rust-lang.org/book/ch10-03-lifetime-syntax.html
[mojo]: https://mojolang.org/docs/manual/values/lifetimes
[hylo]: https://docs.hylo-lang.org/language-tour/subscripts
[nim]: https://nim-lang.org/docs/manual_experimental.html
[cpp]: https://en.cppreference.com/w/cpp/algorithm/max
[swift]: https://github.com/swiftlang/swift-evolution/pull/2750

## In a function's type

Checked Dec 15 2026, for the step "`-> look` in a function's type" (ROADMAP.md).

- **Rust writes it in the type:** lifetimes may be left out "in function item, function pointer, and closure trait signatures" ([elision][elision]), so `fn(&Vec<i64>) -> &Vec<i64>` gives a borrow and `fn(&Vec<i64>) -> Vec<i64>` a value of the caller's own: two types, and a function of one doesn't fit the other *(from memory)*. A left-out lifetime there stands for any lifetime, `for<'a> fn(&'a T) -> &'a T` ([dev guide][late]).
- **Rust's unnamed functions can't write it:** "Rust does not currently allow the signature of such a closure to be written explicitly" ([RFC 3216][binder]); the type is worked out from the function it is given to.
- **Mojo:** a `ref` return needs its origin in the first line ([lifetimes][mojo]); how a function type passed as a value writes one wasn't found. A trait asking for a ref return breaks if the method names a narrower origin, `ref [self.a]` against `ref [self]` ([forum][mojotrait]).

[elision]: https://doc.rust-lang.org/reference/lifetime-elision.html
[late]: https://rustc-dev-guide.rust-lang.org/early_late_parameters.html
[binder]: https://rust-lang.github.io/rfcs/3216-closure-lifetime-binder.html
[mojotrait]: https://forum.modular.com/t/how-to-return-a-mutable-reference-to-a-struct-member-in-a-trait/2074

## What a piece of a list is called (Dec 22 2026)

For the word in a written return type ([given back to change](../design/given-back-to-change.md)). Every language here with a type for it keeps it apart from the list that grows, but Go.

| Word | Where |
|---|---|
| slice | Rust's `[T]`, "a contiguous sequence of elements in a collection" ([book](https://doc.rust-lang.org/book/ch04-03-slices.html)); Zig's `[]T`; Go's, which `append` also grows ([RANGES.md](RANGES.md)) |
| span | C++'s [`std::span`](https://www.cppreference.com/w/cpp/container/span.html), Mojo's [`Span`](https://docs.modular.com/mojo/std/memory/span/Span), Swift's [`Span`](https://developer.apple.com/documentation/swift/span.md) and `MutableSpan`; C#'s `Span<T>` *(from memory)* |
| view | numpy's name for a slice that shares its numbers, Julia's `view(u, 2:4)` *(both from memory)* |
