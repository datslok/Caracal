# Taking elements out of a list, and putting one in

Research for removing and inserting. What is decided: [taking out](../design/taking-out.md). Checked Dec 27 2026 through a web search's summaries, not by reading the pages themselves, unless marked *(from memory)* or run.

## What Caracal has today (run Dec 28 2026)

- **One element goes by its position:** `xs.remove(i)`, `xs.remove(last)`, and `xs.remove(i, keepOrder = false)`.
- **Several go in a loop by hand,** `i` moving on only when nothing was taken out. It works on structs holding lists too, but each `remove` moves every later element, so its cost can grow with the square of the length.
- **The loop that looks right stops:** `for i in 0 .. ns.len() - 1 do if ns[i] < 0 then ns.remove(i)` is "index 3 is out of range for a list of length 3".
- **A new list of the kept ones** works for numbers. For a struct holding a list, `kept.append(s)` is "`s` belongs to the list it is in, so it can't be moved out", its help `s.copy()`.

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

## Every element that fails a test, in one go

Checked Dec 28 2026 through a web search's summaries, unless marked.

| Language | Written | The test says | Gives back |
|---|---|---|---|
| Swift | `removeAll(where:)` | what goes | nothing |
| C++20 | `std::erase_if(v, test)` | what goes | how many went |
| Kotlin | `removeAll { }`, `retainAll { }` | what goes, what stays | whether any went |
| Rust | `retain(test)`, `extract_if` | what stays, what goes | nothing *(from memory)*, the ones that went |
| Nim | `keepIf(test)` | what stays | nothing *(from memory)* |
| Julia | `filter!(test, v)` | what stays *(from memory)* | the list *(from memory)* |
| Python | `xs[:] = [x for x in xs if test]` | what stays | nothing |

- **Swift's was proposed as `remove(where:)` and accepted as `removeAll(where:)`** ([decision](https://forums.swift.org/t/accepted-with-revision-se-0197-add-in-place-remove-where/9459)). A reviewer minded that its test means the opposite of `filter`'s ([review](https://forums.swift.org/t/se-0197-add-in-place-remove-where/8872)). It doesn't give back what went; people asked for that later ([forum](https://forums.swift.org/t/updating-removeall-where-to-return-removed-elements/20728)).
- **`filter` doesn't say whether the test picks what stays or what goes:** Julia has a thread called "The filter function is non-intuitive" ([forum](https://discourse.julialang.org/t/the-filter-function-is-non-intuitive/45674); only its title was seen).
- **Removing inside a loop skips elements in Python** ([thread](https://discuss.python.org/t/iterating-list-in-for-loop-with-deletions-skips-members/12963.md)), and deleting by position on the way back costs the square of the length ([issue](https://bugs.python.org/issue41774)).
- **The order is kept, in one pass:** Swift ([forum](https://forums.swift.org/t/does-removeall-where-on-arrays-guarantee-preserved-order-of-elements/15313)), Rust's `retain_mut` ([a copy of its docs](https://docs.rs/retain_mut/0.1.9)).
- **What they give back:** Kotlin ([removeAll](https://kotlinlang.org/api/core/kotlin-stdlib/kotlin.collections/remove-all.html), [retainAll](https://kotlinlang.org/api/core/kotlin-stdlib/kotlin.collections/retain-all.html)), C++ ([erase_if](https://manpages.opensuse.org/Tumbleweed/stdman/std::erase,std::erase_if%28std::vector%29.3.en.html)). Nim's `keepIf`: [sequtils](https://nim-lang.org/docs/sequtils.html).
- **In Caracal `keep`, `where` and `test` are keywords (run):** `xs.keep(…)` and `xs.remove(where = …)` are errors today.

## To decide, one at a time

- How taking out the last one, and one at a position, are written: `xs.remove(last)` and `xs.remove(1)` (the user's choice, Dec 27 2026).
- The quick way that changes the order: `xs.remove(0, keepOrder = false)` (the user's choice, Dec 28 2026).
- Every element a test holds for, in one go: `xs.removeWhere(x => x < 0)`, giving back the ones that went (the user's choices, Dec 28 2026).
- By value, once `x in xs` is decided: `xs.remove(value = 3)` is the user's idea. Open: what it gives back, whether one or every such value goes, and what happens when there is none.
- How one is put in at a position, `insert`.
