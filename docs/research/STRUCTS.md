# Structs: what a user of the language sees

Research for phase 4's step "Structs, interfaces, `private`" (ROADMAP.md). Already decided: [structs](../design/structs.md), [functions](../design/functions.md), [tuples](../design/tuples.md). Checked Dec 8 2026 against references, proposals and compiler source; *(unconfirmed)* marks what no official source showed, *(from memory)* what wasn't re-read.

## 1. Building one

| | Form | A field left out |
|---|---|---|
| [Rust][rs-struct] | `Point {x: 1.0, y: 2.0}`, any order; tuple structs `Color(0, 0, 0)` | Error; constant defaults accepted ([RFC 3681][rfc3681]) |
| [Swift][sw-init] | `Size(width: 2, height: 2)`, names required | Only with a default; an optional starts `nil` |
| [Mojo][mj-life] | Both, `S(1, "a")`, `Complex(real=3.0, imag=0.0)` | Error if unset when `__init__` ends |
| [Julia][jl-ctor] | `Point(1, 2)` | Only if an inner constructor leaves it unset |
| [Nim][nim] | `Student(name: "Anton", age: 5)`, names required | Constant default, else zero; `requiresInit` forbids |
| [Odin][odin-expr] | Both, never mixed | By name, zero; by position, "Too few values" |
| [Zig][zig] | `.{ .b = 5 }` | Only with a constant default |
| [Go][go-spec] | `Point{1, 2}`, all fields; or by name; never mixed | By name, zero |
| [Python][py-dc] | Both, as a call | Only with a default |
| [C++20][cpp-agg] | `{1, 2}` or `{.x = 1, .y = 2}`, in declared order | Its default, else zero *(from memory)* |

- **By position across files is fragile:** `go vet` reports it for another package's struct, as a new field, "even if unexported", breaks the code ([composite][go-vet]). Swapping two fields of one type in the struct still compiles.
- **Defaults before plain fields:** Python refuses, "in a single class, or as a result of class inheritance"; named-only fields (`kw_only`) escape ([dataclasses][py-dc]). Swift mixes them freely, names being required, and works a default out per build ([SE-0242][se0242]).
- **Zig's warning:** with defaults `minimum = 0.25, maximum = 0.75`, writing only `.maximum = 0.20` makes a broken pair ([docs][zig]).

**Checking values (radius >= 0):**

- **Julia:** a constructor in the struct calls `new`: `OrderedPair(x, y) = x > y ? error("out of order") : new(x, y)`. The automatic one goes, so every object passes; a `mutable` struct's field can still be broken later ([constructors][jl-ctor]).
- **Swift:** an `init` in the struct removes the automatic one, so setup isn't "accidentally circumvented"; one in an extension keeps both ([book][sw-init]).
- **Python:** `__post_init__` runs once the fields are set ([dataclasses][py-dc]).
- **D:** an `invariant` block holds "at the exit of the struct constructor" and "at the entry and exit of all public or exported non-static member functions"; it "need not hold" for the default `.init`, and the spec says nothing of a field written from outside. Failing it is "typically the same as" a failed assert; whether it runs at all is a compiler switch ([struct][d-struct]).
- **Ada 2012:** a `Dynamic_Predicate` is checked "on assignments and explicit initializations" and on every parameter, but not when one element of an array changes; a `Type_Invariant`, for private types only, "on all initializations" and on what the type's own public subprograms give back ([contracts][ada-contracts]).
- **Rust, Go, Zig, Odin:** an ordinary function (`Circle::new`); private fields force its use in Rust.
- **A back door:** Kotlin's automatic `copy(number = -1)` skipped a private constructor's check; warned since [2.0.20][kt-20].

**A private field, built from another file:**

- **Rust:** an error, as all fields must be visible, "even those not explicitly named" ([reference][rs-struct]), defaults or not ([RFC 3681][rfc3681]).
- **Swift changed its mind:** one `private var z = 0` closed the automatic initialiser; from 6.4 such a field is left out of it and `S(x: 1, y: 2)` works ([SE-0502][se0502]). Without a value it still closes it.
- **Go:** zero by name; by position, "implicit assignment to unexported field" ([literals.go][go-lit]).

## 2. Operators on your own types

| | `v * 2` | `2 * v` | Follows |
|---|---|---|---|
| [Rust][rs-ops] | `impl Mul<f64> for Vec2` | `impl Mul<Vec2> for f64` | `!=` |
| [Swift][sw-ops] | `static func *` with both sides | A second one | `!=` |
| [Mojo][mj-op] | `__mul__` | `__rmul__`, if the left side can't | `!=`; never `+=` |
| [Python][py-data] | `__mul__` | `__rmul__`, likewise | `!=`; `+=` from `+` |
| [Julia][jl-op] | `*(v::Vec2, a::Real) = …` | A second method | `!=`, `>`; `+=` always `x = x + y` *(from memory)* |
| [Nim][nim-cmp] | A proc named `*` | A second proc | `!=`, `>`, `>=` |
| [Kotlin][kt-ops] | `operator fun times` | An extension on `Double` | `!=`; all orders from `compareTo`; `+=` from `+` |
| [C++20][cpp-ov] | `operator*` | A free function | `!=`; all orders from `<=>` |

- **None:** Zig; Go, "things are simpler without it" ([FAQ][go-faq]); Odin, "easily abused", with array arithmetic built in instead ([FAQ][odin-faq]).
- **None of these turns `v * 2` into `2 * v` by itself;** C++20 swaps sides only for comparisons. A matrix product doesn't commute.
- **Several versions of one operator are the norm** (`v * 2`, `v * w`), picked by type.
- **Rust's trap:** a generic `impl<T> Mul<Vec2<T>> for T` breaks the orphan rule ([E0210][e0210]).
- **Swift's cost:** many global operator versions gave "poor type checker performance" ([SE-0091][se0091]); "unable to type-check this expression in reasonable time" is still a message ([diagnostics][sw-diag]).
- **Never definable:** `=` and `&&` in Rust, `=` and `?:` in Swift. New operators: Swift, Nim.
- **`v[i]`:** one method reads, another writes: `__getitem__`, `__setitem__` in Mojo and Python.

## 3. Automatic `==`, printing, hashing, order

| | `==` | Printed | Hash | Order |
|---|---|---|---|---|
| Rust | `derive` ([cmp][rs-cmp]) | `derive(Debug)`; `{}` by hand, it "doesn't try to guess" ([book][rs-print]) | `derive` | `derive` |
| Swift | Declared ([SE-0185][se0185]) | Automatic, `Point(x: 21, y: 30)` ([source][sw-out]) | Declared | By hand |
| Mojo | Declared | Declared, `Point(x=1.5, y=2.7)` | Declared ([0.26.1][mj-261]) | By hand *(unconfirmed)* |
| Julia | By contents; `mutable`, by identity ([source][jl-op]) | Automatic, `Point{Float64}(1.0, 2.0)` | Automatic | None |
| Nim | Automatic ([system][nim-sys]) | Automatic, `(a: 23, b: 45)` ([source][nim-dollar]) | Automatic | None |
| Python | Automatic | Automatic, `Item(name='widget', …)` | If `frozen` | `order=True` ([dataclasses][py-dc]) |
| Go | Automatic if every field can ([spec][go-spec]) | `{1 2}`; `%+v` adds names *(from memory)* | As `==` | None |

- **Why Swift made `==` opt-in:** a type can't "fall into" a promise it can't take back, the source shows it, no unused code, recursive types are simpler ([SE-0185][se0185]).
- **Decimals:** Mojo warns that field by field "may not be appropriate for types with floating-point fields (due to NaN semantics)" ([0.26.1][mj-261]): a struct holding `nan` isn't equal to itself.
- **A cache field spoils `==`:** Python has `field(compare=False, repr=False)`; Swift left it for later.
- **`==` and hash must agree:** Python drops the hash when `__eq__` is written ([data model][py-data]).
- **Private fields** are printed by Rust's `Debug`, Swift and Go *(from memory)*.

## 4. Methods

- **Only in the struct:** Mojo; extensions are on its [roadmap][mj-road]. **Anywhere in the same crate:** Rust's `impl` blocks ([reference][rs-impl]).
- **On any type, anywhere:** Swift's extensions; Kotlin's, where a member of the same name wins ([extensions][kt-ext]). Julia warns of "type piracy", changing others' functions on others' types: clashes "hard to predict and diagnose" ([style guide][jl-style]).
- **A field and a method of one name:** an error in Go ([spec][go-spec]) and, since 2024, Zig, as `value.foo()` could mean either ([PR 21231][zig-names]). Rust allows it: `x.f()` is the method, `(x.f)()` the field ([reference][rs-field]).
- **`x.f(y)` and `f(x, y)` the same:**
  - **Nim, fully:** `"abc".len`, `len("abc")`. Limits: `x.p[T]` reads as `(x.p)[T]`, and a dotted call can't name its module ([manual][nim]).
  - **D, one way:** `t.f()` is `f(t)` if `T` has no member `f`, so structs keep "only the essentials"; local functions are skipped "to avoid unexpected name conflicts" ([spec][d-fn]).
  - **C++, proposed since 2014:** for it, editors complete after the dot, and calls chain; against both directions, people "will want to know when to spell it one way vs the other" ([P3021][p3021]).

## 5. Generic structs

- **Worked out when building:** Julia's `Point(1.0, 2.0)` is a `Point{Float64}`; `Point(1, 2.5)` is an error, two types for one `T` ([types][jl-types]). C++17 ([CTAD][cpp-ctad]); Rust, Swift, Mojo *(from memory)*. Written out in Go, `Pair[int]{1, 2}`, and Nim *(from memory)*.
- **A field with no type:** in Julia it takes anything, and "the compiler will not be able to generate high-performance code"; even `a::AbstractFloat` is slow, the cure being a blank, `MyType{T}` ([performance tips][jl-perf]). Swift and Nim take it from the default, `var width = 0.0`. None makes it a silent blank, as Caracal's untyped parameters are.

## 6. Interfaces

- **By shape, Go:** interfaces "can be added after the fact", "one of the most productive things about Go". `var _ I = T{}` checks that a type fits; a marker method, `ImplementsFooer()`, stops chance matches ([FAQ][go-faq]).
- **Declared:** Rust, Swift, Mojo, Kotlin.
- **Mojo tried both:** [0.24.2][mj-242] let structs fit by shape, yet advised listing traits, "for documentation and for communicating intentions", and later "default methods and extensions". [0.25.4][mj-254] warned, telling users to declare them or replace "empty, non-load-bearing traits"; [0.25.5][mj-255] removed it. A fuller reason *(unconfirmed)*.
- **"The same type as me":** Go's `Equal(Equaler) bool` isn't met by `Equal(T) bool` ([FAQ][go-faq]); Rust, Swift and Mojo write `Self` *(from memory)*. `Ordered` and `Numeric` need it, and operators in an interface.
- **Two interfaces, one method name:** by shape, one method serves both. Rust keeps two, `F::m(&x)`, `G::m(&x)` ([E0034][e0034]). Two ready-made bodies are an error in Mojo until the struct writes its own ([traits][mj-traits]).

**A list of mixed types:**

- **Rust `Vec<Box<dyn Draw>>`:** each item two pointers, to the value and to its table of methods ([reference][rs-dyn]); a lookup per call, no inlining ([book][rs-dynbook]).
- **Swift `[any Shape]`:** up to 3 words inline, else on the heap. A bare `Shape` hid that cost and was "too easy to reach for, especially by mistake", hence `any` ([SE-0335][se0335]).
- **Go `[]Shape`:** two words an item *(from memory)*; a `[]T` isn't a `[]Shape` ([FAQ][go-faq]). **Mojo:** not yet ([roadmap][mj-road]).

## 7. Embedding

- **Clashes:** in Go the shallowest name wins, and two at one depth are an error only where used ([spec][go-spec]), so a field added to a library's struct breaks few. In Odin an error in the struct, "already declared, through 'using' from" ([source][odin-type]).
- **The method sees only the inner part,** not the outer struct ([Effective Go][go-eff]), so it never calls the outer one's version.
- **What goes wrong:** lent methods make the outer struct fit interfaces by accident. An embedded type's `UnmarshalJSON` is lent, and the outer struct's own fields silently stay unread ([issue 39470][go-39470]). Removing embedding was proposed and declined ([issue 22013][go-22013]).
- **Building:** Go 1.27 takes `Line{name: "a"}` for a lent field, or the whole part, `Object: obj`, not both ([spec][go-spec]).
- **The part itself:** `job.Logger` in Go, the type's name; Odin names it, `using position: Vector3`, and also passes a `Frog` where an `Entity` is asked ([overview][odin]).
- **Regrets nearby:** Odin disallows `using` as a statement by default, "bad practice", but keeps it on fields ([overview][odin]). Zig removed `usingnamespace`: "a wild goose chase through different types and files" ([0.15.1][zig-015]). Jai's `using` works like Odin's *(from memory)*.

## 8. Messages worth copying

- **Missing field,** Rust: "missing fields `y` and `z` in initializer of `PluralFoo`", one message for all ([E0063][e0063]).
- **Unknown field,** Rust: "struct `Simba` has no field named `father`", note "all struct fields are already assigned" ([E0560][e0560]). Swift: "has no member …; did you mean …?" ([diagnostics][sw-diag]).
- **Method without brackets,** Rust: help "use parentheses to call the method" ([E0615][e0615]).
- **Wrong type,** Rust: "expected `f64`, found `&str`", at the value *(from memory)*.
- **Contains itself,** Rust: "recursive type `ListNode` has infinite size", the field marked "recursive without indirection", help `Option<Box<ListNode>>` ([E0072][e0072]). Go lists a ring, "A refers to B" ([decl.go][go-decl]).

## What it leaves Caracal to decide

Left out, worse in every case: a forgotten field silently zero; a field holding anything, slow; no operators, as `Vec2` is core.

- **Several versions of one operator** (decided Dec 8 2026, operators only, [structs](../design/structs.md)): a name is defined once ([syntax](../design/syntax.md)), yet `v * 2` and `v * w` need two bodies. Versions by type for operators only; for every function; or one body asking the type while compiling.
- **Declaring an operator, and `2 * v`** (decided Dec 8 2026, as it is used, [structs](../design/structs.md); `+=` always from `+`): a definition naming both sides (Julia, Swift), or methods plus a right-hand one (Python, Mojo). `+=` always from `+`, or replaceable for big values.
- **By position** (decided Dec 8 2026, always, as any call, [structs](../design/structs.md)): always, as any call (Python), or across files only where the struct allows it, as `Vec2` would.
- **Checking values** (decided Dec 11 2026, a `check` line after every build and every change, [checks](../design/checks.md))**:** a check after every build (Python), a constructor replacing the automatic one (Julia, Swift), or private fields and a function (Rust).
- **A private field, built from another file:** closed (Rust), or open when it has a default (Swift 6.4).
- **`==`, printing, hashing** (decided Dec 8 2026, `==` and printing automatic, with names, [structs](../design/structs.md); hashing and private fields still open): automatic (Nim, Python), or only printing, `==` asked for (Swift). Printed with names or without; private fields shown or hidden.
- **A list of mixed types:** `List[HasArea]` (Go), or a word marking the cost (Swift's `any`).
- **Embedding:** a clash an error in the struct (Odin) or where used (Go); lent methods count for interfaces or not; the part named by its type (Go) or a field name (Odin).
- **Methods** (decided Dec 11 2026, only in the struct, [structs](../design/structs.md); `x.f()` never finding `f(x)`, Dec 11 2026, [research](METHOD_CALL_SYNTAX.md))**:** only in the struct, or added elsewhere too; `x.f()` finding a free `f(x)` (D), or not.
- **A field and a method of one name** (decided Dec 8 2026: an error, [structs](../design/structs.md)): an error (Go, Zig), or told apart by brackets (Rust).
- **Fitting an interface** (decided Dec 8 2026, the optional line, [structs](../design/structs.md)): nothing written, or an optional line checked at the struct.
- **Generic structs** (decided Dec 9 2026, `Pair[T] := struct`, the 1 becoming 1.0, [structs](../design/structs.md); the field's type still open): `Pair(1, 2.5)` an error (Julia), or the 1 becoming 1.0; a field's type from its default, `mass := 1.0`, or always written.
- **A plain field after one with a default** (decided with it, as for parameters): an error, as for parameters, or allowed and then named.

[rs-struct]: https://doc.rust-lang.org/reference/expressions/struct-expr.html
[rs-field]: https://doc.rust-lang.org/reference/expressions/field-expr.html
[rs-impl]: https://doc.rust-lang.org/reference/items/implementations.html
[rs-dyn]: https://doc.rust-lang.org/reference/types/trait-object.html
[rs-ops]: https://doc.rust-lang.org/std/ops/
[rs-cmp]: https://doc.rust-lang.org/std/cmp/
[rs-print]: https://doc.rust-lang.org/book/ch05-02-example-structs.html
[rs-dynbook]: https://doc.rust-lang.org/book/ch18-02-trait-objects.html
[rfc3681]: https://rust-lang.github.io/rfcs/3681-default-field-values.html
[e0034]: https://doc.rust-lang.org/error_codes/E0034.html
[e0210]: https://doc.rust-lang.org/error_codes/E0210.html
[e0063]: https://github.com/rust-lang/rust/blob/master/tests/ui/error-codes/E0063.stderr
[e0560]: https://github.com/rust-lang/rust/blob/master/tests/ui/error-codes/E0560.stderr
[e0615]: https://github.com/rust-lang/rust/blob/master/tests/ui/error-codes/E0615.stderr
[e0072]: https://github.com/rust-lang/rust/blob/master/tests/ui/span/E0072.stderr
[sw-init]: https://docs.swift.org/swift-book/documentation/the-swift-programming-language/initialization/
[sw-ops]: https://docs.swift.org/swift-book/documentation/the-swift-programming-language/advancedoperators/
[sw-out]: https://github.com/swiftlang/swift/blob/main/stdlib/public/core/OutputStream.swift
[sw-diag]: https://github.com/swiftlang/swift/blob/main/include/swift/AST/DiagnosticsSema.def
[se0091]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0091-improving-operators-in-protocols.md
[se0185]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0185-synthesize-equatable-hashable.md
[se0242]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0242-default-values-memberwise.md
[se0335]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0335-existential-any.md
[se0502]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0502-exclude-private-from-memberwise-init.md
[mj-life]: https://mojolang.org/docs/manual/lifecycle/life/
[mj-op]: https://mojolang.org/docs/manual/structs/operator-support/
[mj-traits]: https://mojolang.org/docs/manual/traits/
[mj-road]: https://mojolang.org/docs/roadmap/
[mj-242]: https://mojolang.org/releases/v0.24.2/
[mj-254]: https://mojolang.org/releases/v0.25.4/
[mj-255]: https://mojolang.org/releases/v0.25.5/
[mj-261]: https://mojolang.org/releases/v0.26.1/
[jl-ctor]: https://docs.julialang.org/en/v1/manual/constructors/
[jl-types]: https://docs.julialang.org/en/v1/manual/types/
[jl-perf]: https://docs.julialang.org/en/v1/manual/performance-tips/
[jl-style]: https://docs.julialang.org/en/v1/manual/style-guide/
[jl-op]: https://github.com/JuliaLang/julia/blob/master/base/operators.jl
[nim]: https://nim-lang.org/docs/manual.html
[nim-cmp]: https://github.com/nim-lang/Nim/blob/devel/lib/system/comparisons.nim
[nim-sys]: https://github.com/nim-lang/Nim/blob/devel/lib/system.nim
[nim-dollar]: https://nim-lang.org/docs/objectdollar.html
[odin]: https://odin-lang.org/docs/overview/
[odin-faq]: https://odin-lang.org/docs/faq/
[odin-expr]: https://github.com/odin-lang/Odin/blob/master/src/check_expr.cpp
[odin-type]: https://github.com/odin-lang/Odin/blob/master/src/check_type.cpp
[zig]: https://ziglang.org/documentation/master/
[zig-015]: https://ziglang.org/download/0.15.1/release-notes.html
[zig-names]: https://github.com/ziglang/zig/pull/21231
[go-spec]: https://go.dev/ref/spec
[go-faq]: https://go.dev/doc/faq
[go-eff]: https://go.dev/doc/effective_go
[go-vet]: https://pkg.go.dev/golang.org/x/tools/go/analysis/passes/composite
[go-lit]: https://go.dev/src/cmd/compile/internal/types2/literals.go
[go-decl]: https://go.dev/src/cmd/compile/internal/types2/decl.go
[go-39470]: https://go.dev/issue/39470
[go-22013]: https://go.dev/issue/22013
[py-dc]: https://docs.python.org/3/library/dataclasses.html
[py-data]: https://docs.python.org/3/reference/datamodel.html
[kt-20]: https://kotlinlang.org/docs/whatsnew2020.html
[kt-ops]: https://kotlinlang.org/docs/operator-overloading.html
[kt-ext]: https://kotlinlang.org/docs/extensions.html
[d-fn]: https://dlang.org/spec/function.html
[d-struct]: https://dlang.org/spec/struct.html
[ada-contracts]: https://learn.adacore.com/courses/intro-to-ada/chapters/contracts.html
[cpp-agg]: https://en.cppreference.com/w/cpp/language/aggregate_initialization
[cpp-ov]: https://en.cppreference.com/w/cpp/language/overload_resolution
[cpp-ctad]: https://en.cppreference.com/w/cpp/language/class_template_argument_deduction
[p3021]: https://wg21.link/p3021r0
