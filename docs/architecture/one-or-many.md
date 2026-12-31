# One thing or several, `T*`, in the compiler

Covers: `src/check/one_or_many.cpp`, `tests/one_or_many_test.cpp`, `tests/messages/check/fail_one_or_many.car`, `tests/messages/check/fail_misplaced_star.car`

How `f64*` is read and checked. Decided in `docs/design/one-or-many.md`.

- **Read** as a `severalType` node at the `*`, right after the type, only while a type is read (`readingType`), so `x * y` is untouched. `+` there is told as not built yet.
- **Its type is the list,** `List[f64]`, so lowering, copies and looks know nothing of it. What says "or one" is a mark beside the type: `FunctionInfo::parameterSeveral` and `returnsSeveral`, and `BuiltType::givesSeveral` for a function's written type (`severalAt`, check.cpp). Anywhere else a `*` is `misplaced-star`, with `List[f64]` as the fix.
- **One thing becomes a written list of one** (`asSeveral`), as if the caller had put the brackets round it, so numbers, tuples and a `T` in it meet their types as in `[x]`. It is marked `Operand::isAlone`, so messages speak of the thing, never of a list no one wrote.
- **What counts as one thing** (`isOneThing`): any value but a list, a function, nothing or a mistake. A list is always the several things.
- **Where:** an argument in `settleArguments`, which both a call and the look ahead for its body run (`takeOneAsSeveral`); a default where it is checked and where it is taken; a `return` before it meets its type; and the answer of a call through a function value (`BodyChecker::call`).
- **A function given to `f: T -> Picture*`** fits if what it gives is one or a list (`signatureFit`); for a blank, `U*`, its answer counts as the list of it (`givenWith`). A function value whose own type says `*` never fits where a plain list is asked, as its function may give one thing.
- **Lent alone and holding a list,** `count(shape)` with `shape` a variable, is not built yet (`refuseLentAlone`): the list of one would need a copy, or take the variable over. One made in the call, a kept one and one given back are moved in.
- **The help for a function mixing one and a list** (`sayGivesSeveral`) is given where one is what the other holds.
- **Its cost:** a list of one is made at each such call, one block of the heap where the optimiser doesn't take it away.
