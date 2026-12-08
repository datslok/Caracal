# Operators on your own types, in the compiler

Covers: `src/check/own_operators.cpp`, `src/check/own_order.cpp`, `tests/own_operator_test.cpp`, `tests/own_order_test.cpp`

How `(v: Vec2) * (k: f64) := ...` is read, and how `v * 2` finds it. Decided in docs/design/structs.md.

- **Read as a function** (`parseOperatorDefinition`): `operatorDefined` looks once along a line starting with a bracket or a sign. It is a definition if its brackets lead to a `:=`, or its first side is written `(v: ...)`, as no value is. The nodes are a function's: `functionStart` at the line's first token, `parametersStart` at the operator, one `typedParameter` a side. `failUndefinable` says which operators can be defined.
- **A definition with a symbol and no name** (`FunctionInfo::symbol`; `Context::nameOf` gives either for a message). Every type is written, so it has its one copy from the start.
- **Found by its sides** (`Context::operators`, filled by `addOperator`): listed under its symbol, how many sides it has and each struct it takes, so a lookup grows with one struct's versions, not the program's. `fittingVersions` gives those whose types the sides fit; if none, those where a typed whole number meets a decimal (`meets`, as between numbers), which `ownOperator` converts before the call. When several fit a written number or tuple, the version with the types it has alone wins (`2` an i64, `2.0` an f64). Several left: the line is `no-such-operator`, naming two.
- **Used as a call** (`ownOperator`, from `arithmetic` and `prefix`): `callFunction` with the sides as arguments. `+=` goes through `arithmetic` too, so it is `+`. An operator whose return type is left out pauses the body using it, as a call does (`operatorNeededAt`).
- **`==` by hand** (`ownEquality`, from `structComparison`) always returns a bool, so it never pauses; comparing tuples and other structs part by part reaches it too. `!=` is its opposite; a chain goes on from the right side.
- **`<` and the other three** (`orderComparison`), decided in docs/design/comparisons.md: both sides are worked out, then `<` or a `<=` by hand is called, its sides swapped for `>` and `>=`. With no `<=` by hand, `<` is followed by an `or` and `structComparison`'s `==`. For a placeholder the `==` is left out: every type that fits has one.
- **Missed ties** (`warnOfMissedTies`): `fieldsComparedBy` reads an operator's body for `a.field`, giving up at a side used whole; a field `==` looks at and `<` doesn't is told. `lessEqualLine` writes the line to add when `<` is one comparison of two fields.
- **Not found** (`versionHelp`): the swapped line for a number on the other side of `*` or `+`, a conversion, the versions there are, or the line to write. A symbol with a mistaken definition stays silent (`brokenOperators`), as does every one after a line that couldn't be read and may define one (`unreadOperator`).
- **The call stack** shows it as written, `(v: Vec2) * (k: f64)` (`Function::symbol`).
