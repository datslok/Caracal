# Taking elements out of a list, and putting one in

Research for removing and inserting. What is decided: [taking out](../design/taking-out.md). Checked Dec 27 2026 through a web search's summaries, not by reading the pages themselves, unless marked *(from memory)* or run.

## What Caracal has today (run)

- A list has `append`, `reserve`, `clear`, `shrinkToFit`, `copy` and `len`: nothing takes one element out.
- **By hand, a new list is built without it,** every kept element appended again.
- **A struct holding a list has to be copied for that:** `kept.append(s)` is "`s` belongs to the list it is in, so it can't be moved out", its help `s.copy()`. So removing one ship copies every other ship's lists.

## How others do it

| Language | The last one | At a position, order kept | At a position, the last one put in the gap | By value |
|---|---|---|---|---|
| Python | `xs.pop()` | `xs.pop(i)`, `del xs[i]` | none *(from memory)* | `xs.remove(x)` |
| Rust | `pop()`, an `Option` | `remove(i)` | `swap_remove(i)` | none *(from memory)* |
| Swift | `removeLast()`; `popLast()`, an optional | `remove(at: i)` | none *(from memory)* | none *(from memory)* |
| Kotlin | `removeLast()` *(from memory)* | `removeAt(i)` | none *(from memory)* | `remove(x)` |
| Zig | `pop` | `orderedRemove(i)` | `swapRemove(i)` | none *(from memory)* |
| Odin | `pop` | `ordered_remove` | `unordered_remove` | none *(from memory)* |
| Julia | `pop!` | `deleteat!` | none *(from memory)* | none *(from memory)* |

- **A number can be a position or a value:** Python's `xs.remove(2)` takes out the value 2, `del xs[2]` what stands at position 2 ([Sentry](https://sentry.io/answers/removing-items-from-python-lists-del-vs-pop-vs-remove/)). Kotlin made `remove(index)` an error and points to `removeAt` ([docs](https://kotlinlang.org/api/core/kotlin-stdlib/kotlin.collections/remove.html)).
- **An empty list:** Swift's `removeLast()` stops the program, its `popLast()` gives `nil` ([removeLast](https://developer.apple.com/documentation/swift/array/removelast().md), [popLast](https://developer.apple.com/documentation/swift/array/poplast().md)). Rust's `pop` gives `None` ([Rust](https://www.zetcode.com/rust/vectors/)).
- **What it costs:** order kept, every later element moves one place, so removing many one by one grows with the square; Rust's `retain` removes all that fail a test in one go ([forum](https://users.rust-lang.org/t/how-to-delete-element-when-iterating-a-vec/65862)). Filling the gap with the last one costs the same however long the list, but changes the order ([Zig](https://www.mintlify.com/ziglang/zig/api/array-list), [Odin](https://pkg.odin-lang.org/base/builtin)).

## To decide, one at a time

- How taking out the last one, and one at a position, are written: `xs.remove(last)` and `xs.remove(1)` (the user's choice, Dec 27 2026).
- The quick way that changes the order: `xs.remove(0, keepOrder = false)` (the user's choice, Dec 28 2026).
- Every element that fails a test, in one go.
- By value, once `x in xs` is decided: `xs.remove(value = 3)` is the user's idea. Open: what it gives back, whether one or every such value goes, and what happens when there is none.
- How one is put in at a position, `insert`.
