# Methods and `mut` parameters in the compiler

Covers: `src/check/methods.cpp`, `tests/method_test.cpp`

How a call reaches a struct's method, and how a function changes the caller's variable. Decided in docs/design/structs.md and docs/design/parameters.md.

- **A method is a definition of its own** (`FunctionInfo::methodOf`, listed in its struct's `methods`), collected with its struct (`collectMethods`), its name belonging to the struct and not the file. From there it is a function like any other ([calls.md](calls.md)): copies, defaults, named arguments. `self` is its first parameter, given the struct's type (`readSelf`); a method without it is told, then read as if it had it.
- **`c.area`** is a `method` operand holding `c` until the brackets come (`methodOn`); `withReceiver` then puts `c` first among the arguments. Left uncalled, it is `not-a-value`, also alone on a line.
- **One name, one thing** (`addMember`): a field and a method, or two methods, of one name are `already-defined`.
- **`mut` makes no node:** the checker reads the word from the tokens after the parameter's name (`FunctionInfo::parameterMuts`). Inside the function such a parameter is a variable (`LocalRole::variable`).
- **Given by address** (`Local::byAddress`): the call emits `addressOf`, the place of a variable or of a part inside it, and lowering uses the pointer it gets as the parameter's slot. So a change costs what is changed, whatever holds it; a method changing a part never reads the part first. A filler of defaults hands the address on.
- **What may be given** (`changeableLocal`, shared with `=`): a variable, a part of one, a `mut` parameter, or an element of a list that may change ([lists.md](lists.md)); else `mut-needs-variable` or `parameter-cant-change`, whose help writes the `mut`.
- **The overlap rule** (`mutArgumentsApart`): the places given to two `mut` parameters of one call may not be the same, nor one inside the other (`mut-overlap`); it compares each pair. Everything a call only looks at is small so far (it holds no list), so it may overlap: lowering copies it first if it is passed by address ([large-structs.md](large-structs.md)).
- **Left to right** (`readWaitingVariables`): a name's value is read only when something uses it, so `x + bump(x)` would add the new `x`. Before a call with a `mut` parameter, every variable still waiting in the line is read (`Operand::readAs`), and before an `and` or `or`, whose right side may never run. Each is read once; programs without `mut` do none of it (`Context::anyMut`).
- **The call stack** names the struct, `Box.split` (`Function::structName`).
- **Not yet:** `noalias` and the other promises to LLVM (ROADMAP.md); `keep`.
