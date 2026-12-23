# The plan: `-> mut List[i64]` and `-> mut slice List[i64]`

How the written types of [changing what a function gives back](../design/given-back-to-change.md) were built, planned from reading the checker on Dec 22 2026 and shown to the user that day; all of it built by Dec 23. How it works now: [lists given back](../architecture/returned-lists.md).

```
row(mut grid: List[List[i64]], i: i64) -> mut List[i64] := grid[i]
middle(mut u: List[i64]) -> mut slice List[i64] := u[1 .. 3]
pick(mut fleet: List[Ship], i: i64) -> mut Ship := fleet[i]
cell(mut u: List[i64], i: i64) -> mut i64 := u[i]
```

All four work with no type written; before the first step, writing it was a parse error.

## The rules, following what is decided

- **The caller goes by the first line alone,** as for `-> look`: what is held is every place in a `mut` input where a value of the written type may lie.
- **Every `return` must keep the promise,** told in the function: a slice under `-> mut List[i64]` ("say `mut slice`"), a new list (`-> List[i64]`), a part of an input without `mut`.
- **`mut slice` may give a whole list too;** the caller can't grow it.
- **`slice` becomes a keyword,** only before a list's type. No `.car` file in the repo uses it as a name (searched Dec 22 2026).

## What is there already

- **`-> look`, the way to follow:** the parser's `lookReturnType` (`statements.cpp`), `misplacedLook` (`expression.cpp`), `FunctionInfo::returnsLook` read in `readSignature` and checked in `checkWrittenLook` (`written_returns.cpp`), `looksAllowed` for what is held, set as the copy is made (`context.cpp`). `looksAllowed` takes every input; here only the `mut` ones count.
- **What the body tells today** (`windows_given_back.cpp`): `noteWayBack` sets `givesOnlyLooks`, `givesWholes`, `givesWindows` at each `return`, and `givesWayBack` asks them. Written, the first line sets them from the start and each `return` is held to them. `mayGiveInputBack` (`returned_looks.cpp`) refuses an input under a written `-> List[i64]`; its help could offer `-> mut` too.
- **Where it lies,** for a row that grows and for numbers: the second copy (`CopyInfo::givesPlaces`, `numbers_given_back.cpp`). `mayGivePlace` turns down every written return type, so `-> mut` must be let through there.
- **Interfaces** (`interfaces.cpp`, `givenBy`, `callAsked`) and **function types** (`BuiltType::givenBack`, `signatureAt`, `function_values.cpp`) carry a look already; `mut` and `slice` go beside it, in the type's key as well.
- **Known before the body:** changing what a call of the function itself gives, `not-built-yet` today as its returns aren't all known, may then work where the type is written (the bug round's `down(fleet, n - 1).fuel = 1`). It does, for lists and for structs holding lists.

## The steps, each committed and told on its own

- The words read, and lists and slices given back by functions and methods.
- Structs and tuples holding lists (built Dec 23 2026).
- Numbers, and structs and tuples without lists, by the second copy; with them a bare `-> mut T`, which may be either (built Dec 23 2026).
- Interfaces (built Dec 23 2026).
- Function types, `f: mut List[i64] -> mut slice List[i64]` (built Dec 23 2026).
- The random programs write them (built Dec 23 2026).
- Docs and cheat sheets (done Dec 23 2026). The lessons became a step of their own on the roadmap.

**After it:** inputs, `mut xs: slice List[i64]` ([slices as inputs](../design/slices-as-inputs.md)). Until then a slice given to a written `mut xs: List[i64]` works as today.

## What it costs

- **Running:** nothing new.
- **Compiling:** a walk of each input's type, once a copy, as for `-> look`; the second copy only for calls that change a number or a list's size, as today.
