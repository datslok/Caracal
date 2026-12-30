# Where a list is freed

Covers: `src/program/last_uses.h`, `src/program/last_uses.cpp`, `src/program/operands.h`, `tests/list_freeing_test.cpp`

How the compiler finds a list's last use, so its memory is freed right there ([the rule](../design/memory.md)). `findLastUses` reads one function of the checked program ([program.md](program.md)) and gives the places; lowering puts a free at each. The checker asks the like question for moves, is `a` used again after `b := a`?, with its own walk ([looks.md](looks.md)), as it must name the use.

- **A tuple or struct holding lists counts as one list,** owned, moved and freed whole; where this page says list, it means either. What makes one (`makes`) is a `makeTuple` (not one that only looks, `onlyLooks`: its value lies in its parts' lists), a copy, an element or elements taken out, or any call giving one back; a struct's filler (`Function::keepsGiven`) is such a call, the lists it is given then its result's; a function's filler only hands on what it is given.
- **Each list is owned by a variable or by nothing but its value,** as in `[1, 2].len()` (`ListOwner`). The branches of an `if` that define one variable share one.
- **A value may lie in a list:** a tuple or struct read from one is its place in the block where it is large ([large-structs.md](large-structs.md)), so the list lasts until that value's last use, not its reading (`lyingIn`); a part of it likewise, and after a choice either list. A `mut` parameter given an element is a place whatever its type. `itemsOfValue` holds each value's lists. What a call gives back may lie in what it was given (`Function::looksInto`), so those last as long. A look named in every branch of an `if` may lie in any list its branches' looks do, or be a branch's own (`noteInPicked`).
- **A walk back keeps the set of lists used later.** The first use met, seen from the end, is the last one: freed after that instruction. A list never used is freed as soon as it is made.
- **Where two ways part,** an `if`, a choice, `and` or `or`, a list only one of them uses later is freed at the start of the other. Where that other way has no code of its own, an `if` without `else` or a right side skipped, the free is in `whenSkipped`, and lowering makes a block for it.
- **A list made on one way only, yet used after both have met,** by a look an `if` picked or a choice's value lying in it, is freed there, whichever way ran. So the other way starts by leaving it empty (`LastUses::empty`), and that free then does nothing. Which lists a way makes is told by their numbers: those made inside an `if` follow each other (`madeBefore`).
- **A list put in another belongs to that one** (`eachKept`: `makeList`, `makeTuple`, `appendToList`, `setListElement`, `writeWindow`, whose given list's elements move into the window and its block is freed there ([windows.md](windows.md)), `writePlace`, and a call's arguments for its `keep` parameters, `Function::keeps`), so it is no list of its own here, and goes with the outer one. What is dropped from inside a value, by `grid[1] = row`, `ship.points = row`, `clear` or through a look, lowering frees on the spot, as no variable holds it. So is a `mut` parameter's old list at its `=`: the caller owns it, so it has no number here either (`Local::holdsAnothers`); one moved out before left an empty list there, and its new owner frees it.
- **An `=` starts a new list** under the same owner, so walking back past it takes the variable out of the set: the old list goes after its own last use, and at the `=` there is never one left to free.
- **A loop:** a list made before it that a round reads is needed by every round, so it is freed after the loop, however the loop ended. One made inside, or read only after the round's own `=` gave its variable a new list, is freed each round, also on the way to a `break` or `continue`. What a round needs from before it is found by a walk back of its own first (`noteLoops`), over each body as if nothing came after it. A list looped over counts as used by the whole loop.
- **A move is a use like any other,** and leaves the old variable an empty list, whose free does nothing ([lists.md](lists.md)). So a list moved on one path only needs no flag saying whether it still holds one.
- **A `return` uses nothing later,** so each list left is freed on the way in to the branch holding it, or after its last use before it. One holding what is returned is freed by the return itself, once the value is out and before the function leaves.
- **A run-time error frees nothing:** the program ends there.
- **Every `Op` is named in `eachOperand`** (`src/program/operands.h`, shared with lowering's large values), so the compiler warns about a new one left out; its list would otherwise be freed while still used.

## Its cost

- A function that makes no list, and keeps none it is given, is only looked through for whatever `makes` one.
- Otherwise one walk forward, which names the lists, and two back, however deep the loops: the first finds what each loop's rounds need, the second places the frees. The sets are bits, joined 64 lists at a time, so each branch or loop costs the function's lists / 64.

## Lowering the frees

- **`freeLists`** (`src/lower/body.cpp`) runs after each instruction, then `ListFreeing` (`src/lower/list_freeing.h`) gives back the block with its size, its room times its element's. A list without room has no block, so one test skips the call.
- **What holds lists** has those freed first, by one function per type: `caracal.freeInside` goes through a list's elements, `caracal.freeParts` through a tuple's or struct's parts. So the code grows with the types and the time with the lists inside; a list of anything else has no loop.
- **A large value with no name** keeps its place in the frame until its lists are freed, which may be after its own last use, as a list read from it outlives that (`BodyLowerer`'s constructor).
- **A list left empty** (`leaveEmpty`) has no room in its variable, as after a move. One without a name is only a value, which the other way doesn't have, so it is kept in a place in the frame (`namelessSlots`).
- **The setting `freeLists`,** on by default: off, every list leaks, which is how the leak report's tests get something to report ([allocator.md](allocator.md)).
