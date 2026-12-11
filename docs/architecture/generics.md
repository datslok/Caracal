# Generics, in the compiler

Covers: `src/check/generics.cpp`, `tests/generic_test.cpp`, `tests/blank_inside_test.cpp`

How `sum[T: Adds](a: T, b: T)` is read, and how a call knows what `T` is. Decided in docs/design/functions.md; what its body may do: [interface-check.md](interface-check.md).

- **Read as a function** whose name is followed by `[ ]` (`startsFunction`, `parseBlanks`): a `blank` node for each `T`, then a `condition` node for its interface; `where` holds the same nodes after the return type.
- **A blank** (`FunctionInfo::blanks`) has a placeholder, a type no value has, made as `ThisType`'s is (`newPlaceholder`), which its name means while the first line is read (`readBlanks`). Every blank must be in some parameter's type, or a call couldn't say what it is.
- **A parameter with a `T` in its type is one with its type left out** (`parameterPatterns`, the type as written with placeholders: `T`, `Pair[T]`, `(T, T)`): a copy per type ([calls.md](calls.md)), nothing looked up as the program runs.
- **The argument is laid beside the written type** (`addBlankArguments`): each part standing where a `T` does is one of that blank's arguments. A pair written in place gives its fields, as it isn't any kind yet; a variable's `Pair[i64]` gives the i64, which nothing may change (`BlankRule::same`).
- **`p: Pair`** (`bareStructAt`) is `Pair[T]` with a blank the function can't name (`Blank::unnamedOf`), asking what the struct's own does; each such parameter has its own.
- **What `T` is at a call** (`sharedType`): the first argument's type that every other one meets, so numbers join as in a sum; a `mut` argument keeps its own. The types written beside a `T`, as in `(T, f64)`, are then checked (`untakenAs`). `copyKey` puts each `T` in, and the call widens each argument to that. `blanksFine` tells a clash or a condition not met; `blanksFit` is the same question asked in silence, before a copy is made, and may say which blank missed which condition. A blank only a function given says, `T` in `f: () -> T`, is settled after the others (`settledByFunctions`, [function-values.md](function-values.md)).
- **In a copy** `T` is a name for its type (`defineBlanks`), and a written return type has it put in (`writtenReturn`). Where the function is written, and in defaults, it is the placeholder ([interface-check.md](interface-check.md)).
- **A method with blanks fits an interface** by the types asked for, joined as a call's arguments are (`checkMethodAsked`).
- **Cost:** matching grows with the type as written, never with the argument's.
- **A default for a `T`** is checked against the placeholders at the definition (`checkDefaults`). Left out, its filler solves its `T` from the given arguments and the defaults taken so far, this one beside them as if written (`blankDefaultType`); a blank only defaults hold is the placeholder until then (`sharedTypes`). Each `T` is bound once worked out (`bindBlanksBefore`); a default naming one that nothing in the call gives is `blank-default-unknown` at the call, and the `T` a broken name holding its receipt.
- **Not built yet:** a `T` in a function's type, `f: T -> T`.
