# Where a list is freed

Covers: `src/program/last_uses.h`, `src/program/last_uses.cpp`, `src/program/operands.h`, `tests/list_freeing_test.cpp`

How the compiler finds a list's last use, so its memory is freed right there ([the rule](../design/memory.md)). `findLastUses` reads one function of the checked program ([program.md](program.md)) and gives the places; lowering puts a free at each. The checker asks the like question for moves, is `a` used again after `b := a`?, with its own walk ([looks.md](looks.md)), as it must name the use.

- **Each list is owned by a variable or by nothing but its value,** as in `len([1, 2])` (`ListOwner`). The branches of an `if` that define one variable share one.
- **A value may lie in a list:** a tuple or struct read from one is its place in the block where it is large ([large-structs.md](large-structs.md)), so the list lasts until that value's last use, not its reading (`lyingIn`); a part of it likewise, and after a choice either list. A `mut` parameter given an element is a place whatever its type. `itemsOfValue` holds each value's lists.
- **A walk back keeps the set of lists used later.** The first use met, seen from the end, is the last one: freed after that instruction. A list never used is freed as soon as it is made.
- **Where two ways part,** an `if`, a choice, `and` or `or`, a list only one of them uses later is freed at the start of the other. Where that other way has no code of its own, an `if` without `else` or a right side skipped, the free is in `whenSkipped`, and lowering makes a block for it.
- **A list put in another belongs to that one** (`eachKept`: `makeList`, `appendToList`, `setListElement`), so it is no list of its own here, and goes with the outer one. What is dropped from inside a list, by `grid[1] = row`, `clear` or through a look, lowering frees on the spot, as no variable holds it.
- **An `=` starts a new list** under the same owner, so walking back past it takes the variable out of the set: the old list goes after its own last use, and at the `=` there is never one left to free.
- **A loop:** a list made before it that a round reads is needed by every round, so it is freed after the loop, however the loop ended. One made inside, or read only after the round's own `=` gave its variable a new list, is freed each round, also on the way to a `break` or `continue`. What a round needs from before it is found by a walk back of its own first (`noteLoops`), over each body as if nothing came after it. A list looped over counts as used by the whole loop.
- **A move is a use like any other,** and leaves the old variable an empty list, whose free does nothing ([lists.md](lists.md)). So a list moved on one path only needs no flag saying whether it still holds one.
- **A `return` uses nothing later,** so each list left is freed on the way in to the branch holding it, or after its last use before it. One holding what is returned is freed by the return itself, once the value is out and before the function leaves.
- **A run-time error frees nothing:** the program ends there.
- **Every `Op` is named in `eachOperand`** (`src/program/operands.h`, shared with lowering's large values), so the compiler warns about a new one left out; its list would otherwise be freed while still used.

## Its cost

- A function that makes no list is only looked through for a `makeList`.
- Otherwise one walk forward, which names the lists, and two back, however deep the loops: the first finds what each loop's rounds need, the second places the frees. The sets are bits, joined 64 lists at a time, so each branch or loop costs the function's lists / 64.

## Lowering the frees

- **`freeLists`** (`src/lower/body.cpp`) runs after each instruction, then `ListFreeing` (`src/lower/list_freeing.h`) gives back the block with its size, its room times its element's. A list without room has no block, so one test skips the call.
- **A list of lists** has the lists inside freed first, by one function per such type, `caracal.freeInside`, so its cost grows with the lists inside; a list of anything else has no loop.
- **The setting `freeLists`,** on by default: off, every list leaks, which is how the leak report's tests get something to report ([allocator.md](allocator.md)).
