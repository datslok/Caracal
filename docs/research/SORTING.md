# Sorting

Research for sorting lists, and how a sort is told what to go by. What is decided: [sorting](../design/sorting.md). Checked Dec 27 2026 through a web search's summaries, not by reading the pages themselves, unless marked *(from memory)* or run.

## In place, or a new list

| Language | Changes the list | Gives a new one |
|---|---|---|
| Python | `xs.sort()` | `sorted(xs)` |
| Kotlin, Swift | `sort` *(from memory)* | `sorted` *(from memory)* |
| Julia | `sort!(xs)` *(from memory)* | `sort(xs)` |
| Rust | `xs.sort()` | none built in: copy, then sort *(from memory)* |

- **Python's slip:** `a = b.sort()` leaves `a` holding `None`; Google's course calls it "a very common misunderstanding" ([course](https://developers.google.com/edu/python/sorting)).
- **In Caracal that is an error already** (run, with a `sort` written by hand): "this call gives no value".
- **The opposite slip runs in silence** (run): `sorted(xs)` alone on a line sorts a copy and drops it, as a call's answer may be dropped ([function values](../design/function-values.md)).

## What to go by

- **A function giving what to compare:** Python's `key` ([how-to](https://docs.python.org/3.10/howto/sorting.html)), Julia's `by` ([docs](https://docs.julialang.org/en/v1/base/sort)).
- **Several, one after another:** a tuple in Python and Julia *(from memory)*, going by their dictionary order, which Caracal's tuples don't have ([comparisons](../design/comparisons.md)).
- **Largest first for one of them:** Python's `reverse` turns the whole sort round, so its how-to sorts twice, the last thing first. Kotlin chains `compareBy { it.a }.thenByDescending { it.b }` ([forum](https://discuss.kotlinlang.org/t/how-to-change-the-order-of-compareby-in-kotlin/4696)); Swift gives a list of comparators, each with its `order` ([docs](https://developer.apple.com/documentation/foundation/keypathcomparator.md)).
- **A function comparing two:** Rust's `sort_by`. It can contradict itself, and a sort must stay safe then ([sort safety](https://github.com/Voultapher/sort-research-rs/blob/main/writeup/sort_safety/text.md)).
- **Rust's `sort_by_key` can't give a look at a field,** only a value, so text is copied or `sort_by` used ([forum](https://users.rust-lang.org/t/lifetime-problem-with-sort-unstable-by-key/21748)).

## `nan`

- **Julia puts `NaN` last,** by `isless`; sorting by `<` instead gives a scrambled list ([docs](https://docs.julialang.org/en/v1/base/sort)). Every comparison with `nan` is false, so a sort going by `<` alone can't place it.

## Equal elements, and how it is done

- **Kept in the order they had ("stable"):** Python, and Julia by default.
- **Rust has both:** `sort`, stable, with room for up to half the list beside it ([driftsort](https://github.com/Voultapher/sort-research-rs/blob/main/writeup/driftsort_introduction/text.md)), and `sort_unstable`, faster for whole numbers unless long parts are already sorted ([ipnsort](https://github.com/Voultapher/sort-research-rs/blob/main/writeup/ipnsort_introduction/text.md)).

## To decide, one at a time

- In place, a new list, or both: both, `xs.sort()` and `xs.sorted()` (the user's choice, Dec 27 2026).
- How a sort is told what to go by: one thing, several, largest first. Offered Dec 27 2026, not answered yet; both tried as a sort written by hand:
  - **What to look at,** `players.sort(p => p.score)`, recommended: short, and it can't contradict itself. Largest first and "then by level" need a way of their own, the next question: `-p.score` works for an f64, but a u8 "can't be negative".
  - **Which of two comes first,** `players.sort((a, b) => a.score < b.score)`: any order with nothing new, `>` for largest first. Longer, and slips are silent: `a.score > b.score or a.level < b.level` put 20 points before 50, and going by `<` on tuples left `[(2, 0), (1, 5), (1, 3)]` as it was.
  - **Left out:** the field's name alone, `players.sort(score)`, as it can't say something worked out or a part without a name.
- Where `nan` goes.
- Whether equal elements keep their order.
