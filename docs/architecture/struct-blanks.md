# Structs with blanks, in the compiler

Covers: `src/check/struct_blanks.cpp`, `tests/struct_blank_test.cpp`, `tests/blank_method_test.cpp`, `tests/blank_implements_test.cpp`

How `Pair[T] := struct` becomes `Pair[f64]`. Decided in docs/design/structs.md; [research](../research/STRUCT_BLANKS.md); other structs: [structs.md](structs.md).

- **A type is its definition and what its blanks are** (`BuiltType::blankTypes`), so `Pair[f64]` is one type however often it is named.
- **Each kind has a definition of its own** (`kindOf`, `FunctionInfo::oneKindOf`): a struct's as any other, every `T` in its fields made the kind's type (`giveFields`). Building one, its defaults, `==` and printing then need no code of their own. Made the first time it is asked for.
- **Read in this order:** every struct's blanks (`readStructBlanks`), then every struct's fields, then which structs hold themselves, then the fields of the kinds named so far (`giveWaitingFields`). So structs may name each other in any order, and no kind is worked out without end: `Pair[Node]` inside `Node` holds a `Node`, as some field holds each blank.
- **`Pair` alone is no type** (`structWithBlanks`): `Pair(1, 2.5)` finds its `T` as a function's call does ([generics.md](generics.md)), then is built as that kind (`buildKind`); `Pair[f64]` is read by `writtenKind`.
- **Written in place, `Pair(1, 2)` waits for the kind it meets,** as a written tuple does, and is one to the checker (`OperandKind::writtenTuple`, its `type` a struct): `partTypesAs` gives the types its fields take in a kind, so `fits`, `meets`, making it and a `return`'s redoing are the tuples' own. One whose fields could be no other kind's is built at once (`mayBeOtherKind`). With a default left out it is a call of the kind's filler (`buildWritten`), made once the kind is known, so a default that prints does so after the rest of that call's arguments.
- **A condition, `Sum[T: Adds]`,** is checked at the call for `Sum(a, b)`. For a written `Sum[bool]` it is kept by its place (`writtenConditions`) and checked last, as an operator's body may have to be checked first; a line inside a generic function is kept as it is where written, so its mistake is told once, about `T`.
- **A default** is checked once, where it is written, with `T` a placeholder ([interface-check.md](interface-check.md)).
- **Cost:** grows with the kinds a program uses.
- **A field may hold a blank inside its type,** `sides: (T, T)`, read and matched as a parameter's ([generics.md](generics.md)).
- **A method is a generic function of its own,** `swapped[T](self: Pair[T])` to the checker (`giveStructBlanks`): blanks named as the struct's, with its conditions, but new placeholders, so a `where T: Adds` asks only of that method's `T`; `self` is the pattern `Pair[T]`. So calls, a copy per kind and the check where written are the generics' own ([generics.md](generics.md)). Each kind lists its struct's methods (`giveFields`).
- **Operators with a blank** are generic functions too, found by the struct ([own-operators.md](own-operators.md)).
- **`implements`** is checked at the struct, its placeholders standing for every kind, as a function where it is written, so the copies it makes are scratch (`checkImplements`). With a `where`, the line's `Implemented::blanks` are the struct's with its conditions added, each with new placeholders, and the kind they make is checked. A call taking the interface is silent for a kind meeting the `where` (`promised`), as the struct has told it.
- **Not built yet:** a default for a `T`.
