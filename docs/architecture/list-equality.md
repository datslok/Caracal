# Whole lists compared, in the compiler

Covers: `src/check/list_equality.cpp`, `tests/list_equality_test.cpp`

How `xs == ys` and `xs != ys` are checked and what they become. Decided in docs/design/comparisons.md ("Whole lists"); the plan and what is left: [COMPARING_LISTS.md](../research/COMPARING_LISTS.md).

- **Reached from `comparison`** (`listComparison`), before anything else, when either side is a list. Each side passes what an argument only looked at does (`mayLook`): a list still waiting for its type is settled, as by any read, and one changed since the line read it is told.
- **What type a side has** (`comparedListType`): a value its own; a written list the other side's, where that holds the true value of every number in it (`holdsNumber`, shared with an `if`'s written numbers), else the type it has alone. So `[0.1]` beside a `List[f32]` is an `f32`'s 0.1, and `[300]` beside a `List[u8]` stays an `i64` and is never equal. `[]` takes the other side's.
- **One hidden function per pair of list types** (`listEquality`, `Context::listEqualities`), made in the program where the pair is first compared, by a `BodyChecker` of its own with no definition and no names (`compareElements`). Its body: false if the lengths differ, then each pair of elements through `comparison`, false at the first that differs, else true. `!=` is its opposite, so a list holding `nan` differs from itself. A body emitting nothing for the program makes none.
- **To everything after the checker it is a call** looking at two lists: nothing copied, a list with no name freed after its last use. On the call stack it would be `==`.
- **A chain,** `xs == ys == zs`, goes on from the side itself (`chainParts`, read by `chainedList`), not from its value: a written list meets the next side as written, and `xs == ys == grow(ys)` is told, as `ys` may have moved (`noteListsChangedUnread`).
- **Not built yet:** elements that are no numbers or bools, and lists inside structs and tuples (told in `partsComparison`, at a part that is itself a list: a struct with an `==` of its own is compared by that, whatever it holds).

The cost grows with the elements up to the first difference, none for two lengths; compiling, with the pairs of types compared.
