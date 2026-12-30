# A written list where a type is expected

Research, Dec 30 2026, for the question: does `ns: List[f64] = [n, n]`, `n` an `i64`, convert each element? Decided the same day, yes ([written-lists.md](../design/written-lists.md)). It came from [a struct as a tuple](STRUCT_AS_TUPLE.md). *(summary)* marks a page of which that part was seen only through a fetch tool's summary, not word for word.

## How others do it

| Language | A list written where a type is expected |
|---|---|
| C# ([collection expressions](https://raw.githubusercontent.com/dotnet/csharplang/main/proposals/csharp-12.0/collection-expressions.md)) | **Element by element:** it converts if "there is an implicit conversion from `Eᵢ` to `T`" for each element. Alone it has no type: "A collection expression does not have a natural type" |
| Java ([arrays](https://docs.oracle.com/javase/specs/jls/se21/html/jls-10.html), [subtyping](https://docs.oracle.com/javase/specs/jls/se21/html/jls-4.html) *(summary)*) | **Element by element:** each "must be assignment-compatible (§5.2) with the array's component type". An `int[]` is no `double[]` |
| Go ([spec](https://go.dev/ref/spec#Composite_literals)) | **Element by element,** each "assignable" to the element type; "there is no additional conversion", and none of the conditions under [assignability](https://go.dev/ref/spec#Assignability) lets an `int` variable be assigned to a `float64` |
| Rust ([coercions](https://doc.rust-lang.org/reference/type-coercions.html)) | **Element by element:** "Each sub-expression in the array literal is a coercion site". Numbers aren't among its coercions |
| C++ ([list initialization](https://en.cppreference.com/w/cpp/language/list_initialization)) | Element by element, but an `int` variable to a `double` is "narrowing", so an error; a constant is fine |
| Swift ([expressions](https://raw.githubusercontent.com/swiftlang/swift-book/main/TSPL.docc/ReferenceManual/Expressions.md)) | The type of its elements, for several "their closest common supertype"; what an expected type does isn't said there |

None of these pages describes a list in a variable converted element by element. So the languages differ in which single values convert, not in where: a written list asks of each element what a variable of that type would.

## In Caracal before the rule

Each line run Dec 30 2026, with `n := 3`, `v := Vec2(1, 2)`, `t := (x := 1.0, y := 2.0)`:

| Line | Gives |
|---|---|
| `ns: List[f64] = [2, 3]`, `= [n, 0.5]`; `[(n, 0), (0.5, 1)]` | works |
| `ns: List[f64] = [n, n]`, `total([n, n])`, `xs[0 ..] = [n, n]`, `g.append([n])` with `g` a `List[List[f64]]` | an error, "this is a List[i64]" |
| `ns: List[f32] = [n, 0.5]` | an error, "this is a List[f64]", though each element alone fits an `f32` |
| `ts: List[(x: f64, y: f64)] = [v, v]` | an error, "this is a List[Vec2]" |
| the same given `[v, t]`; `ns: List[f64] = [a, n]` with `a` a `u8` | an error at the `[ ]` itself, "a list's elements share one type" |

## What it asks of the compiler

- **The last two rows rule out converting the finished list:** its elements must stay apart until the type is known, as a written tuple's parts do already (`writtenTuple`). A variable among them is read, or a list moved, where the list is written.
- **Cost:** while compiling, one look at each element for the type given; while running, nothing but the conversions themselves.
