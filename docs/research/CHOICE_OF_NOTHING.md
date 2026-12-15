# An `if`/`else` whose sides give nothing

Dec 15 2026. With the colon gone, a function body lined up as

```
greet(loud) :=
    if loud then print(1)
    else print(0)
```

reads the same as the value body `sign(x) :=` / `if x > 0 then 1` / `else -1` (lines.md, Dec 8 2026). How do languages where `if`/`else` is a value treat sides that give nothing? Read through a fetching agent; none of the pages shows this exact case.

| Language | What the pages say |
|---|---|
| Rust | "An `if` expression evaluates to the same value as the executed block, or `()` if no block is evaluated"; "must have the same type in all situations"; else "`if` and `else` have incompatible types". A body's value is its final expression ([reference](https://doc.rust-lang.org/reference/expressions/if-expr.html), [book](https://doc.rust-lang.org/book/ch03-05-control-flow.html), [functions](https://doc.rust-lang.org/book/ch03-03-how-functions-work.html)) |
| F# | "The types of the expressions in each branch must match"; without `else` "the overall type is `unit`" ([docs](https://learn.microsoft.com/en-us/dotnet/fsharp/language-reference/conditional-expressions-if-then-else)) |
| Kotlin | A single-expression body after `=`; "`Unit` is an actual type, and you can use its value" ([functions](https://kotlinlang.org/docs/functions.html), [control flow](https://kotlinlang.org/docs/control-flow.html)) |
| Scala 3 | "`if`/`else` expressions always return a result", usable as a method's body ([book](https://docs.scala-lang.org/scala3/book/control-structures.html)) |
| Swift 5.9 | `if` is a value when it is a function's single expression; each branch "must produce the same type", as it "dramatically simplifies the compiler's work" and makes the branches easier to reason about ([SE-0380](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0380-if-switch-expressions.md)) |

## What follows for Caracal

- In each of these, "nothing" is a value of its own type (`()`, `unit`, `Unit`), so an `if`/`else` of two calls giving nothing is a value of that type, and a function whose body it is gives nothing. One reading, from the text; no special case. *(That `if c { f() } else { g() }` with `()` sides compiles as a body in Rust, and Kotlin's `= if (loud) println(1) else println(0)`, is from memory; the pages state the rules it follows, not the example.)*
- Sides of different types, a value and nothing, are an error in all of them.
