# Where a list is freed

Covers: `src/program/last_uses.h`, `src/program/last_uses.cpp`, `tests/list_freeing_test.cpp`

How the compiler finds a list's last use, so its memory is freed right there ([the rule](../design/memory.md)). `findLastUses` reads one function of the checked program ([program.md](program.md)) and gives the places; lowering puts a free at each. It lives in `src/program/`, below both the checker and lowering, because moves will ask the same question: is `a` used again after `b := a`?

- **Each list is owned by a variable or by nothing but its value,** as in `len([1, 2])` (`ListOwner`). The branches of an `if` that define one variable share one.
- **A walk back keeps the set of lists used later.** The first use met, seen from the end, is the last one: freed after that instruction. A list never used is freed as soon as it is made.
- **Where two ways part,** an `if`, a choice, `and` or `or`, a list only one of them uses later is freed at the start of the other. Where that other way has no code of its own, an `if` without `else` or a right side skipped, the free is in `whenSkipped`, and lowering makes a block for it.
- **A loop:** a list made before it and used inside is needed by every round, so it is freed after the loop, however the loop ended. One made inside is freed each round, also on the way to a `break` or `continue`. A list looped over counts as used by the whole loop.
- **A `return` uses nothing later,** so each list left is freed on the way in to the branch holding it, or after its last use before it.
- **A run-time error frees nothing:** the program ends there.
- **Every `Op` is named in `usedBy`,** so the compiler warns about a new one left out; its list would otherwise be freed while still used.

## Its cost

- A function that makes no list is only looked through for a `makeList`.
- Otherwise one walk forward and one back, however deep the loops: the walk forward notes which lists each loop uses, so no loop is walked twice. The sets are bits, joined 64 lists at a time, so each branch or loop costs the function's lists / 64.

## Lowering the frees

- **`freeLists`** (`src/lower/body.cpp`) runs after each instruction, then `freeList` gives back the block with its size, its room times its element's. A list without room has no block, so one test skips the call.
- **The setting `freeLists`,** on by default: off, every list leaks, which is how the leak report's tests get something to report ([allocator.md](allocator.md)).
