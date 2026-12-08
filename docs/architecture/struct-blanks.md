# Structs with blanks, in the compiler

Covers: `src/check/struct_blanks.cpp`, `tests/struct_blank_test.cpp`

How `Pair[T] := struct` becomes `Pair[f64]`. Decided in docs/design/structs.md; [research](../research/STRUCT_BLANKS.md); other structs: [structs.md](structs.md).

- **A type is its definition and what its blanks are** (`BuiltType::blankTypes`), so `Pair[f64]` is one type however often it is named.
- **Each kind has a definition of its own** (`kindOf`, `FunctionInfo::oneKindOf`): a struct's as any other, every `T` in its fields made the kind's type (`giveFields`). Building one, its defaults, `==` and printing then need no code of their own. Made the first time it is asked for.
- **Read in this order:** every struct's blanks (`readStructBlanks`), then every struct's fields, then which structs hold themselves, then the fields of the kinds named so far (`giveWaitingFields`). So structs may name each other in any order, and no kind is worked out without end: `Pair[Node]` inside `Node` holds a `Node`, as some field holds each blank.
- **`Pair` alone is no type** (`structWithBlanks`): `Pair(1, 2.5)` finds its `T` as a function's call does ([generics.md](generics.md)), then is built as that kind (`buildKind`); `Pair[f64]` is read by `writtenKind`.
- **A condition, `Sum[T: Adds]`,** is checked at the call for `Sum(a, b)`. For a written `Sum[bool]` it is kept by its place (`writtenConditions`) and checked last, as an operator's body may have to be checked first; a line inside a generic function is kept as it is where written, so its mistake is told once, about `T`.
- **A default** is checked once, where it is written, with `T` a placeholder ([interface-check.md](interface-check.md)).
- **Cost:** grows with the kinds a program uses.
- **Not built yet:** a blank inside another type, `x: (T, T)`; methods and `implements`; a default for a `T`.
