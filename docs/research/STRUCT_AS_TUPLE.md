# A struct where a tuple with names is expected

Research, Dec 30 2026, for the question: may a `Vec2` pass where `(x: f64, y: f64)` is expected? Decided the same day, yes ([struct-as-tuple.md](../design/struct-as-tuple.md)). It came from [shapes in a window](WINDOW_SHAPES.md). *(summary)* marks a page of which that part was seen only through a fetch tool's summary, not word for word.

## How others do it

| Language | A struct as a tuple or a type without a name |
|---|---|
| Go ([spec](https://go.dev/ref/spec) *(summary)*) | **Yes, by itself:** a value goes where a type with "identical underlying types" is expected, if one of the two has no name. The fields must match in names, types and order. Two structs with names never mix |
| TypeScript ([handbook](https://www.typescriptlang.org/docs/handbook/type-compatibility.html)) | **Yes, by itself,** and extra fields are fine: "Only members of the target type are considered". The reason given is how JavaScript is written |
| D ([spec](https://dlang.org/spec/struct.html#alias-this) *(summary)*) | Only if the struct says so: `alias this` names the one member it passes as |
| Scala 3 ([named tuples](https://docs.scala-lang.org/scala3/reference/other-new-features/named-tuples.html)) | None described. A type can be worked out from a case class, `NamedTuple.From`; a named tuple passes as a plain one by itself |
| C# ([tuples](https://learn.microsoft.com/en-us/dotnet/csharp/language-reference/builtin-types/value-tuples), [deconstruct](https://learn.microsoft.com/en-us/dotnet/csharp/fundamentals/functional/deconstruct)) | None described. A type may define `Deconstruct`, which unpacks it into variables |
| Swift ([types](https://raw.githubusercontent.com/swiftlang/swift-book/main/TSPL.docc/ReferenceManual/Types.md)) | None described |
| Nim ([manual](https://nim-lang.org/docs/manual.html#types-tuples-and-object-types) *(summary)*) | Tuples are known by their fields, objects by their name; passing one as the other wasn't found |
| Zig ([0.14's notes](https://ziglang.org/download/0.14.0/release-notes.html) *(summary)*) | Took a kind of struct without a name out of the language, partly as turning one struct into another through pointers surprised people |

- **Go's reason isn't in its spec.** What its rule does: two types with names stay apart, and a type without one asks only for its fields.
- **Zig's trouble was with pointers,** so it speaks for leaving `mut` out, not against copying two numbers.
- **Mojo's page** on conversions wasn't found.

## In Caracal before the rule

Each line run Dec 30 2026, with `v := Vec2(1, 2)`, `t := (x := 1.0, y := 2.0)` and `at(center: (x: f64, y: f64))`:

| Line | Gives |
|---|---|
| `at(v)`, `q: (x: f64, y: f64) = v` | an error, "this is a Vec2" |
| `w: Vec2 = t`, `w: Vec2 = (1, 2)` | an error, "this is a tuple" |
| `v == t`, `x, y := v`, `[t, v]` | errors |
| `at((v.x, v.y))` | works |
| `at(p.asTuple())`, with `asTuple(self) := (x := self.x, y := self.y)` in the struct | works |
| `total[T: HasPlace](ps: List[T])`, given `[v, v]` and `[t, t]` | works for both |

## If it passes by itself, what follows from decided rules

- **By name, never by place:** swapped coordinates are what [tuples' names](../design/tuples.md) are there to catch, so a struct with `y` first still gives its `x` as `x`. For the same reason not where the tuple type has no names, `(f64, f64)`.
- **Exactly the tuple's fields:** a `Vec3` would lose its `z` in silence.
- **Each field as a tuple's part is taken today:** an `i64` becomes an `f64`, an `f32` doesn't ([numbers](../design/numbers.md)).
- **Not to a `mut` parameter,** which converts nothing, as it changes the variable itself (the same rule).
- **Not a struct holding a list:** the tuple is a copy, and a big value is never copied in silence ([memory](../design/memory.md)).
- **Not once a field is `private`,** when that is built.
- **Everywhere such a type is expected,** not only in calls: `trail.append(p.position)` on a `List[(x: f64, y: f64)]` too. A whole `List[Vec2]` doesn't become one, as each element would be copied.
- **Cost:** the fields are read as `(v.x, v.y)` reads them; while compiling, one comparison of names where a struct meets a tuple type.

**Outside the question,** each stays an error and can be loosened later: a tuple becoming a struct, which would have to run the struct's `check`; `v == t`; `x, y := v`.

**Settled as it was built (Dec 30 2026):** an operator with versions for both a `Vec2` and such a tuple takes the exact one, and a blank inside the tuple type, `(x: T, y: T)`, takes the field's type.
