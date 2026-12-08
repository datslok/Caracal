# Generics, in the compiler

Covers: `src/check/generics.cpp`, `tests/generic_test.cpp`

How `sum[T: Adds](a: T, b: T)` is read, and how a call knows what `T` is. Decided in docs/design/functions.md; what its body may do: [interface-check.md](interface-check.md).

- **Read as a function** whose name is followed by `[ ]` (`startsFunction`, `parseBlanks`): a `blank` node for each `T`, then a `condition` node for its interface; `where` holds the same nodes after the return type.
- **A blank** (`FunctionInfo::blanks`) has a placeholder, a type no value has, made as `ThisType`'s is (`newPlaceholder`), which its name means while the first line is read (`readBlanks`). Every blank must be some parameter's type, or a call couldn't say what it is.
- **A parameter that is a `T` is one with its type left out** (`parameterBlanks`): a copy per type ([calls.md](calls.md)), nothing looked up as the program runs.
- **What `T` is at a call** (`sharedType`): the first argument's type that every other one meets, so numbers join as in a sum; a `mut` argument keeps its own. `copyKey` gives it to every `T`, and the call widens each argument to it. `blanksFine` tells a clash or a condition not met; `blanksFit` is the same question asked in silence, before a copy is made.
- **In a copy** `T` is a name for its type (`defineBlanks`), and a written return type has it put in (`writtenReturn`). Where the function is written, and in defaults, it is the placeholder ([interface-check.md](interface-check.md)).
- **A method with blanks fits an interface** by the types asked for, joined as a call's arguments are (`checkMethodAsked`).
- **Not built yet:** a blank inside another type, `p: (T, T)`; a default for a `T`.
