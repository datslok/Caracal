# Taking elements out of a list

Covers: `src/check/remove_where.cpp`, `tests/list_remove_test.cpp`

How `xs.remove(i)` ([the rule](../design/taking-out.md)) is built. Lists otherwise: [lists.md](lists.md).

- **Its arguments** (`removeArguments`): the position has no name, and `keepOrder` goes by its place or its name, as in every call. It is any bool, checked as a condition is (`condition`), worked out after the position and before the list changes; left out, it is a `true` made there.
- **`last` in its brackets:** the parser takes it inside any `[ ]` and inside the brackets of any method called `remove` (`Parser::holdsPosition`, the name `parse::positionMethod`), as only the checker knows whose method it is. `listOfLast` finds the innermost of the two around it; where the only one is a struct's own `remove`, it is `last-outside-brackets`.
- **It changes the list in the middle of a line** (`listToShorten`), as a call of a function with `mut xs` does, so it does the same: the variables the line has named are read (`readWaitingVariables`), and a list or an element looked up before is refused or compared as the program runs (`noteChangedUnreadOnLine`, which such a call uses for each place it changes).
- **Otherwise as `append`:** `listToChange`, looks into the list cut (`noteResized`), plain names and the structs' checks told. A waiting list settles, as an element is read (`settleWhole`).
- **Handed on to a function's caller** it is `SizeChange::removes`, "takes elements out of `xs`"; in a loop over the list the helps are its own.
- **`removeFromList`** gives the element as a new value: to [last uses](last-uses.md) one nothing owns yet, so what is dropped is freed. Lowering checks the position as `xs[i]` does, reads the element, a large one into a place of its own, then fills the gap and writes the length: the later ones down by one `memmove` (`closeGap`), or, `keepOrder` false, the last one copied into it (`fillGap`). A bool known while compiling makes only its own way, another a branch. Its cost grows with the elements after `i`, or with one element's size; the room stays.

## Every one a condition holds for

`xs.removeWhere(f)` (`callRemoveWhere`) is a loop written into the body that calls it, one pass over the list.

- **The condition** is checked as a function given to a parameter `f: T -> bool` is (`signatureFit`), `T` the elements' type (`conditionOn`), so an unnamed one gets its copy, and one that changes or keeps its element is refused. The list settles first (`prepareCall`), and a condition whose answer isn't known yet has its body checked first (`conditionNeeds`, from `bodyNeededAt`). In the loop it is called as through a variable (`asked`).
- **Each round** either lifts the element out (`liftFromList`) and appends it to a nameless list, or moves it down to the end of those kept so far (`moveElementDown`), often onto itself; at last `cutList` writes the length and gives the nameless list. Between the two ends lie elements already moved, which nothing can reach: the condition can't see the list, and a run-time error ends the program.
- **On a line of its own** (the next node is the `expressionStatement`) there is no nameless list: an element holding lists is lifted out and freed there, any other just left behind.
- **The rest is `remove`'s:** `listToShorten`, so `remove`'s table of uses beside others speaks for both, the structs' checks once, after the last one is out.

## Tests

- **Tested beside other uses** by a table of its own (`everyUseBeforeARemoveInsideTheLine`, [every-use.md](every-use.md)) and in the random programs (`take_out`), where Python's is `pop`, and the quick way's a function of the prelude, `quick`; `removeWhere` is one too (`take_where`).
