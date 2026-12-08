# Generics: checking a function where it is written

Built Dec 8 2026: [interface-check.md](../architecture/interface-check.md).

Research for phase 4's steps "a function taking an interface uses only what it asks for" and `[T: Ordered]` (ROADMAP.md). Both are decided ([structs](../design/structs.md), [functions](../design/functions.md)); this file is about building them, and the questions that raises. Checked Dec 8 2026; **[local test]** marks what was run on MSYS2's GCC.

## 1. Who checks the body where it is written

| Language | When | Source |
|---|---|---|
| **Rust** | Once, where written: "the error here is in the definition of the generic function"; "It must work with all possible input types" | [E0277][e0277] |
| **Swift** | Once, where written: without `Equatable`, "binary operator '==' cannot be applied to two 'T' operands" | [book][sw-book] |
| **Carbon** | A *checked* generic "is typechecked once, without having to know the specific argument values"; a *template* one works as C++'s | [overview][carbon] |
| **C++** | Per call. **[local test]** `template<HasArea S> double f(S s){ return s.radius; }` compiles, called with a `Circle`; with a `Square` the error is inside `f` | |

## 2. How

- **A type standing for "any type that fits".** Swift's archetype: "A placeholder for a generic parameter", which "directly stores its conforming protocols" ([lexicon][sw-lex]). Rust's `TyKind::Param`, a name and an index ([guide][rs-param]).
- **What may be assumed about it** is only what the first line says. Rust keeps it as a list beside the body, the `ParamEnv`: "a list of in-scope where-clauses" ([guide][rs-env]).
- **`where`** is "another way to specify bounds" in Rust, the same thing as in the brackets ([reference][rs-gen]).
- **The message** names the missing condition. Rust: "consider restricting type parameter `T` with trait `PartialOrd`", with the new first line ([book][rs-book]).

## 3. Where the languages differ

- **Printing a `T`:** Swift's `print(_ items: Any...)` takes anything ([source][sw-print]). Rust asks for `T: fmt::Debug` ([E0277][e0277]).
- **`==` on a `T`:** asked for in Swift ([book][sw-book]), and in Rust and Go *(from memory)*.
- **A written number meeting a `T`, `2 * x`:**
  - Swift: allowed when the interface says so, and `Numeric` does: `protocol Numeric: AdditiveArithmetic, ExpressibleByIntegerLiteral` ([source][sw-int]).
  - Go: allowed if the number is "representable by a value of each type in T's type set" ([spec][go-spec]).
  - Rust: never; `T::from(2)` *(from memory)*.
- **Two written numbers for one `T`, `biggest(1, 2.5)`:** an error in Go until 1.21, which now picks the type "using the same approach as an operator with untyped constant operands" ([1.21][go-121]). Rust refuses `Point { x: 5, y: 4.0 }` ([book][rs-book]).
- **Two typed values of different types for one `T`:** an error in Swift, as "both `a` and `b` must be of the same type `T`" ([book][sw-book]).
- **A checked function calling an unchecked one:** Carbon decided to allow it, the design "future work" ([overview][carbon]). Rust and Swift have no unchecked ones.

## 4. For Caracal

- **A type of its own for each blank,** as `ThisType` already is one (`Context::thisType`): `T` in `[T: Adds]`, and one per parameter taking an interface. `a: Adds, b: Adds` then are two types, so `a + b` is refused with no rule of its own.
- **Checked once on a scratch body,** as an uncalled function is today (`checkUncalledDefinitions`), but with these types instead of "already reported". What an interface asks for answers each method, field and operator.
- **The copies calls make stay as they are,** one per type; a body refused where it is written makes no second message in a copy.
- **What it costs grows with** the functions taking an interface, one more pass each; not with the calls, the types or the copies. Nothing at run time.

## What it leaves Caracal to decide

- **Printing** (decided Dec 8 2026, anything, [structs](../design/structs.md)): works on anything (Swift), or asked for (Rust). `==` is already settled by the decided rule: it is asked for.
- **A written number, `2 * x`** (decided Dec 8 2026, one line for all operators, [structs](../design/structs.md); `writtenWhole -> ThisType`; `300 * x` with a u8 an error at its call, [functions](../design/functions.md)): how `Numeric` says that a `2` may meet its type; without it the decided `double(x: Numeric) := 2 * x` can't pass the check.
- **An untyped helper** (decided Dec 8 2026, checked too, [structs](../design/structs.md)): `describe(shape: HasArea) := helper(shape)`, where `helper(x)` has no type written. Refused, or `helper` checked with "something with an area" as its `x`, the error then at its line.
- **`biggest(1, 2.5)`** (decided Dec 8 2026, 1.0, and `n` too, [numbers](../design/numbers.md)): 1 becoming 1.0, as in a sum (Go), or an error (Rust); then the same for `Pair(1, 2.5)` ([STRUCTS.md](STRUCTS.md)). And `biggest(n, 2.5)` with `n` an i64.

[carbon]: https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/docs/design/generics/overview.md
[e0277]: https://doc.rust-lang.org/error_codes/E0277.html
[go-121]: https://go.dev/doc/go1.21
[go-spec]: https://go.dev/ref/spec
[rs-book]: https://doc.rust-lang.org/book/ch10-01-syntax.html
[rs-env]: https://rustc-dev-guide.rust-lang.org/typing-parameter-envs.html
[rs-gen]: https://doc.rust-lang.org/reference/items/generics.html
[rs-param]: https://rustc-dev-guide.rust-lang.org/ty-module/param-ty-const-regions.html
[sw-book]: https://raw.githubusercontent.com/swiftlang/swift-book/main/TSPL.docc/LanguageGuide/Generics.md
[sw-int]: https://raw.githubusercontent.com/swiftlang/swift/main/stdlib/public/core/Integers.swift
[sw-lex]: https://raw.githubusercontent.com/swiftlang/swift/main/docs/Lexicon.md
[sw-print]: https://raw.githubusercontent.com/swiftlang/swift/main/stdlib/public/core/Print.swift
