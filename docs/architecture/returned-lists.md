# Lists given back, in the checker

Covers: `src/check/returned_lists.cpp`, `tests/returned_list_test.cpp`

How a function hands a new list to its caller ([the rules](../design/returned-lists.md)). The rest of a function's returns is `returns.cpp` ([checker.md](checker.md)).

- **Handed over:** `return xs` is a `takeLocal` of `xs` (a `takePlace` for a field), then the `returnValue`, so the caller gets the three numbers and `xs` is left an empty list, whose free does nothing ([last-uses.md](last-uses.md)). Everything else the function made is freed as at any return. The caller's side needed nothing new: a call giving a list makes one there, as a struct's filler did already (`makes` in `last_uses.cpp`). Its cost never grows with the list.
- **What may go** (`mayGiveBack`) is what may be moved (`mayMove`, [lists.md](lists.md)), but for two things. A list some loop runs over may, as the loop ends there. A parameter's may not, a `mut` one's neither, until giving back an input is built. A choice with no name is asked side by side. Nothing in the body runs after it, so no move is noted for later uses.
- **A type nothing says yet,** `return []` or `return [1, 2]`, also a variable still waiting: a written one is put in a nameless variable, so either is a `WaitingList` ([lists.md](lists.md)), and its `takeLocal` and `returnValue` are noted with it, to be retyped when it settles (`returnWaiting`). It stands among the `pendingReturns` beside written numbers, named by its variable (`PendingReturn::waitingList`).
  - **Settled** by the first `return` with a type (`settlePendingList`), by something later in the body (`row.append(0.5)` after `if n == 0: return row`), or by a call of itself, which takes what the returns so far say together (`pendingListGuess`, `kindOfBranches`, as for the branches of an `if`). At the body's end the same is asked once more, so `finishReturns` runs before the waiting lists are settled for good.
  - **Nothing said by any:** told once, at the first (`reportUntypedReturns`); the function's calls are then silent.
  - Its cost grows with the returns waiting, joined again at each, as for written numbers.
- **From a struct still waiting,** `return s.items` of a `Stack()`: the return type holds the struct's stand-in, replaced once something settles it (`takeSettledStructs`).
