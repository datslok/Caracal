# The checked program

Covers: `src/program/`

What the checker (`checker.md`) makes and lowering (`compiling.md`) reads: every name resolved and every value typed.

- **Plain data, no pointers** (`program.h`): functions, the written numbers, the calls' arguments and tuples' parts, the paths to parts inside variables, and `print`'s styles, each a vector named by small numbers, and the table of built types (`types.h`). Each function holds its own instructions and locals, numbered from 0, so bodies can be checked in any order, one paused while another is checked. Lowering reads it and never calls the checker (`docs/LAYOUT.md`). Two types, `error` and `unknown`, stand for one the checker couldn't work out ([checker.md](checker.md)); a message stops the build before lowering, which throws if it meets one.
- **A body is a flat run of instructions.** An instruction giving a value is named by its index, and its operands are earlier instructions. Blocks are marked by start and end instructions, as WebAssembly's are: `ifStart`, `elseStart`, `ifEnd`; `loopStart`, `exitUnless`, `loopEnd`; `forStart` … `loopEnd`. So lowering reads a body front to back with a stack, and never recurses.
- **`elif`** is an `elseStart` followed by an `if` nested inside it, so the `if` ends with one `ifEnd` per `elif`, plus its own.
- **`and`, `or` and chains** skip their right side: `andStart` or `orStart` take the left value, the right side's instructions follow, and `shortCircuitEnd` gives the result. `0 < x <= 10` is `0 < x and x <= 10`, with `x` read once.
- **`if c then a else b`** is `choiceStart` with the condition, `a`'s instructions, `choiceElse`, `b`'s, `choiceFirst`, then `choiceEnd` with both values. After `choiceFirst` the code goes on where `a`'s stopped, to convert it: the type they share is known only once `b` is checked. A large struct chosen is its address, with no copy. One of lists, or of places with `mut`, is an `ifStart` instead ([looks.md](looks.md)).
- **Where each list is used last** is worked out from a body's instructions, never stored in them: [last-uses.md](last-uses.md).
- **Locals are variables lowering stores.** A function's parameters are its first locals. A name defined in every branch of an `if` is one variable afterwards: each branch's local points to the first branch's `storage`, the outermost `if`'s where they are nested (`shareStorage`). A look (`Local::isLook`) stores nothing: its place is a list's element, from its `lookAtElement` on ([lists.md](lists.md)). One named in every branch of an `if` keeps its address in the frame (`Local::pickedAs`, [looks.md](looks.md)).
- **The script** is a function of its own, with no parameters (`Program::script`). Its lines run when the program starts.
