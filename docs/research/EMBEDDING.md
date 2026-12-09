# Embedding: `use Body` inside a struct

Research of Dec 9 2026 for `use Body`, which lends a struct another struct's fields and methods ([structs](../design/structs.md)). Widens [STRUCTS.md](STRUCTS.md) §7. Facts checked at the linked page unless marked *(unverified)* or *(from memory)*.

```
Body := struct
    position: Vec2
    velocity: Vec2
    step(self: mut, dt: f64) := self.position += dt * self.velocity

Ball := struct
    use Body
    radius: f64

b.position        # lent from Body
b.step(0.01)      # lent; step sees only the Body inside b
```

## What others do

- **Go: the shallowest name wins.** The outer struct's own name hides a lent one; two lent names at one depth are an error only where used, "ambiguous selector t.X" ([spec][go-sel], [tests][go-decls3]; clearer wording asked in [#14321][go-14321]). The part is called by its type's name, `t.Body` ([spec][go-struct]).
- **Go: lent methods count for interfaces,** by themselves ([spec][go-struct]). That went wrong: a lent `UnmarshalJSON` took over decoding the whole outer struct, its own fields silently unread ([#39470][go-39470]); the advice was a check written by hand. Removing embedding as "fragile inheritance" was declined only because it would break code ([#22013][go-22013]).
- **Go: no conversion.** Where a `Body` is asked, write `b.Body`, a copy. A lent method sees only the inner part: `p.M0()` is `((*p).T0).M0()`, never the outer struct's version ([spec][go-sel]).
- **Go 1.27: lent fields named when building,** `Line{name: "a"}`, but not both the part and one of its fields: "cannot specify promoted field x and enclosing embedded field C" ([#9859][go-9859], [spec][go-lit], [tests][go-lit-tests]). A bare type parameter can't be embedded; `Pair[int]` can ([spec][go-struct]).
- **Odin: every clash an error in the struct,** outer against lent and lent against lent, at any depth: "'x' is already declared in '...', through 'using' from 'T'" ([source][odin-src]). Users complain there is no way out but renaming ([forum][odin-forum]).
- **Odin: the part has a field name,** `using pos: Vec3`, and `e.pos` still works; a `Frog` with `using entity: Entity` passes where an `Entity` is asked, by pointer ([overview][odin]). `#subtype` gives that without lending names. Odin has no methods.
- **Odin's regret:** `using` as a statement is off by default, "bad practice outside of immediate refactoring"; on fields it stays ([overview][odin]).
- **Jai:** `#as using entity: Entity`, the `#as` allowing the cast ([post][jai-post]); filters `only`/`except` *(unverified)*.
- **Zig removed `usingnamespace`** in 0.15: distance between a name and its definition, tools can't see through it, "namespacing is good, actually"; it recommends calling through the field, `foo.counter.increment()` ([0.15.1][zig-015]).
- **Kotlin `class D(b: B) : B by b`:** forwarding asked per interface, the outer class's `override` wins, but the inner object never calls it ([docs][kt-deleg]).
- **V: Go's way,** the outermost method wins; no casting between a struct and its embedded part; "mixins, NOT base classes" ([docs][v-structs]).
- **C11** anonymous members: an ambiguous name is an error in the struct; Plan 9's extension converts the pointer and names the part by its type, "only when not ambiguous" ([GCC][gcc-unnamed]).
- **Without it:** Rust calls `Deref` as inheritance an anti-pattern ([patterns][rs-deref]); its delegation, `reuse Trait for S { self.0 }`, is experimental ([RFC 3530][rfc3530], [goal][rs-goal]). Swift's forwarding pitches were never accepted ([2016][sw-2016], [2022][sw-2022]). Nim prefers composition ([tutorial][nim-tut]); Mojo has none ([manual][mojo]); Julia leaves it to forwarding macros ([discourse][jl-fwd]); Carbon has single inheritance, mixins "future work" ([classes][carbon]).
- **Speed:** none measured anywhere; a part held by value is laid out inline. A part held by pointer (Go, Odin, Jai) adds a lookup and a nil risk.

## What it leaves Caracal to decide

- **The part's name:** its type's, `b.Body` (Go, V), or a field name, `use body: Body` (Odin, Jai, Kotlin). Two parts of one type need field names.
- **The outer struct's own name against a lent one:** the outer wins (Go, V; Kotlin with `override` written), or an error in the struct (Odin, C11).
- **Two lent names alike:** an error where used (Go), or in the struct (Odin, C11).
- **Lent methods and interfaces:** counted by themselves (Go, and #39470), or asked per interface (Kotlin, Rust's RFC).
- **A `Ball` where a `Body` is asked:** never, write `b.body` (Go, V, Zig), or passed as its part (Odin, Jai, Plan 9, Carbon); with values, a borrow of the part.
- **Building:** lent fields named directly (Go 1.27, V), not with the part too; or only the part.
- **Settled everywhere:** a lent method sees only its part. Value parts only (no pointer) avoids the nil and ownership questions.

[go-sel]: https://go.dev/ref/spec#Selectors
[go-struct]: https://go.dev/ref/spec#Struct_types
[go-lit]: https://go.dev/ref/spec#Composite_literals
[go-decls3]: https://go.googlesource.com/go/+/refs/heads/master/src/internal/types/testdata/check/decls3.go
[go-14321]: https://golang.org/issue/14321
[go-39470]: https://github.com/golang/go/issues/39470
[go-22013]: https://github.com/golang/go/issues/22013
[go-9859]: https://github.com/golang/go/issues/9859
[go-lit-tests]: https://tip.golang.org/src/internal/types/testdata/spec/structLits.go
[odin]: https://odin-lang.org/docs/overview/
[odin-src]: https://raw.githubusercontent.com/odin-lang/Odin/master/src/check_type.cpp
[odin-forum]: https://forum.odin-lang.org/t/excluding-a-struct-field-from-being-usingd/1312
[jai-post]: https://teiolass.gitlab.io/posts/metaprogramming_cards_2
[zig-015]: https://ziglang.org/download/0.15.1/release-notes.html
[kt-deleg]: https://kotlinlang.org/docs/delegation.html
[v-structs]: https://docs.vlang.io/structs.html
[gcc-unnamed]: https://gcc.gnu.org/onlinedocs/gcc/Unnamed-Fields.html
[rs-deref]: https://rust-unofficial.github.io/patterns/anti_patterns/deref.html
[rfc3530]: https://github.com/rust-lang/rfcs/pull/3530
[rs-goal]: https://rust-lang.github.io/rust-project-goals/2025h2/delegation.html
[sw-2016]: https://forums.swift.org/t/proposal-draft-automatic-protocol-forwarding/817
[sw-2022]: https://forums.swift.org/t/automatic-protocol-forwarding/61300
[nim-tut]: https://nim-lang.org/docs/tut2.html
[mojo]: https://mojolang.org/docs/manual/structs
[jl-fwd]: https://discourse.julialang.org/t/ann-announcing-forwardmethods-jl/100902
[carbon]: https://docs.carbon-lang.dev/docs/design/classes.html
