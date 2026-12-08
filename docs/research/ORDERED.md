# Ordering your own types: `<` and `Ordered`

Built Dec 8 2026: [own-operators.md](../architecture/own-operators.md).

Research for phase 4's step "defining `<` on your own types, with `Ordered`" (ROADMAP.md). `Ordered`'s line is decided ([interfaces](../design/interfaces.md)). Read in the languages' own sources, Dec 8 2026; Mojo's row from a search's summary of its reference.

## 1. What one definition gives

| Language | You write | `a > b` | `a <= b` | Source |
|---|---|---|---|---|
| **Swift** | `<` | `b < a` | not `b < a` | [Comparable][sw] |
| **Julia** | `<` or `isless` | `b < a` | `a < b` or `a == b` | [operators][jl] |
| **Nim** | `<` and `<=` | `b < a` | your own | [comparisons][nim] |
| **Python** | each; `a > b` can use `b < a` | reflected | your own: "no other implied relationships" | [data model][py] |
| **Mojo** | `<`; the other three can be replaced | given | given | [Comparable][mojo] |

Swift lets a type replace any of the four too: all are in the protocol, three with a default. Its `Comparable` includes `==`.

## 2. Where the two ways to make `<=` differ

- **`nan` inside:** `nan < 1.0` and `1.0 < nan` are both false. "Not `b < a`" then says `Mass(nan) <= Mass(1.0)` is true; "`a < b` or `a == b`" says false, as for plain numbers.
- **Level in order, but not equal:** players ordered by score, two with 10 points and different names. "Not `b < a`" says true; "`a < b` or `a == b`" says false, as Caracal's own `==` compares every field.
- **An order where some pairs have none,** as sets by "is inside": "not `b < a`" says true for two unrelated sets, "`a < b` or `a == b`" false.

## 3. `nan` and who counts as ordered

- **Swift:** `nan` is an exceptional value, and "Exceptional values need not take part in the strict total order" ([Comparable][sw]).
- **Rust:** two traits. `max` asks for `Ord` ([cmp][rs]), which decimals don't have, only `PartialOrd` ([tip 14][rs-tip]).
- **Julia:** two functions. `<` on decimals follows IEEE; `isless`, used by `max`'s fallback and `sort!`, puts `NaN` "after regular values" ([operators][jl]).

## What it leaves Caracal to decide

- Whether `<` gives `>`, `<=` and `>=`, and which `<=` (decided Dec 8 2026, all three, "`a < b` or `a == b`", [comparisons](../design/comparisons.md)).
- Whether an `f64` is `Ordered`, with `nan`: it follows from a decided rule, numbers fitting an interface by their built-in operators ([interfaces](../design/interfaces.md)), so yes, as in Swift.
- Whether `Ordered` is built in, or written in each program (decided Dec 8 2026, built in, [interfaces](../design/interfaces.md)).

[jl]: https://raw.githubusercontent.com/JuliaLang/julia/master/base/operators.jl
[mojo]: https://mojolang.org/docs/std/builtin/comparable/Comparable/
[nim]: https://raw.githubusercontent.com/nim-lang/Nim/devel/lib/system/comparisons.nim
[py]: https://raw.githubusercontent.com/python/cpython/main/Doc/reference/datamodel.rst
[rs]: https://raw.githubusercontent.com/rust-lang/rust/master/library/core/src/cmp.rs
[rs-tip]: https://lib.rs/blog/tips/tip-14
[sw]: https://raw.githubusercontent.com/swiftlang/swift/main/stdlib/public/core/Comparable.swift
