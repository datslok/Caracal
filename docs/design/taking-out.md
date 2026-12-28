# Taking elements out of a list

Part of [Caracal's design](../DESIGN.md). Research, and what is still to decide: [TAKING_OUT.md](../research/TAKING_OUT.md).

**The user's choice, Dec 27 2026: `xs.remove(i)` takes out the element at position `i` and gives it back,** and `last` works there as in `xs[last]` (the user's own form):

```
xs := [10, 20, 30, 40]
x := xs.remove(last)      # x is 40, xs is [10, 20, 30]
y := xs.remove(1)         # y is 20, xs is [10, 30]
xs.remove(last - 1)       # the one before the last; its value is dropped
```

**Why:** one plain word, and the brackets hold what `xs[last]` and `xs[1]` hold: who can read an element can take it out. Against it: Python's `xs.remove(3)` takes out the value 3, so on a list of whole numbers that slip runs in silence. Weighed: `xs.removeLast()` and `xs.removeAt(1)`, where "At" says it is a position, but two names, and `xs.removeAt(xs.len() - 2)` for the one before the last; and `xs.pop()` and `xs.pop(1)`, the shortest, but "pop" says neither which one goes nor that `1` is a position. Left out: `remove xs[last]`, as what a list can do has a dot ([calls](calls.md)).

**The user's choice, Dec 28 2026: `xs.remove(i, keepOrder = false)` puts the last element in the gap,** so it costs the same however long the list is, and the order changes:

```
xs := [10, 20, 30, 40]
x := xs.remove(0, keepOrder = false)     # x is 10, xs is [40, 20, 30]
```

`keepOrder` is `true` when left out. Its name may be left out too, `xs.remove(0, false)`, as in every call ([arguments](arguments.md)).

**Why:** still one word for taking out, the safe way is what you get unasked, and the line says what is given up. The short form is as welcome, for a quick script nobody else reads (the user). Weighed: `xs.swapRemove(0)`, Zig's name, shorter, but a second name, which says how it works and not that the order changes; and nothing new, `xs[0], xs[last] = xs[last], xs[0]` then `xs.remove(last)`, which shows what moves, but takes two lines and knowing the trick.

- **The order is kept unless asked otherwise:** every later element moves one place down, so taking out the last one costs the same however long the list is, and another one grows with how many come after it.
- **The element itself is given,** moved out and not copied, a row or a struct holding lists too.
- **A position outside the list stops the program,** as `xs[7]` does, and so does an empty list.
- **`last` is a position in the list whose method it is given to,** in a list's own `remove` as inside `[ ]` ([intervals](intervals.md)). A struct's own method called `remove` has none: `last` inside it belongs to the brackets around it, as in `xs[bag.remove(last)]`, and is an error where there are none.
- **It changes the list, so it needs a variable or a part of one,** as every change does ([parameters](parameters.md)): `xs.copy().remove(last)` is an error.

**The user's choice, Dec 28 2026: `xs.removeWhere(x => x < 0)` takes out every element the test holds for** (the user's own name):

```
xs := [3, -1, 4, -5, 9]
xs.removeWhere(x => x < 0)                # xs is [3, 4, 9]
ships.removeWhere(s => s.fuel <= 0)
```

**Why:** `where` says that a condition follows, as in `where T: Adds` ([functions](functions.md)), and a condition holds for as many as it holds for, so nobody expects it to stop at the first (the user's reason). Weighed: `xs.remove(x => x < 0)`, no second name, but `remove(1)` gives one element, so one method would answer in two ways; `xs.removeAll(…)`, Swift's and Kotlin's name, but without a test it looks like `clear`; `xs.removeEvery(…)`, the user's idea too, which says that all go but not that a test follows; `xs.removeEach(…)`, but `each xs > 0` asks about all of them; and `xs.keepOnly(x => x >= 0)`, the test saying what stays, as in maths' {x ∈ xs | x ≥ 0}, but "remove the dead ships" has to be turned around. Left out: `filter`, which doesn't say whether the test picks what stays or what goes.

**The user's choice, Dec 28 2026: `removeWhere` gives back the elements it took out,** a list of them, empty where none went:

```
xs := [3, -1, 4, -5, 9]
gone := xs.removeWhere(x => x < 0)        # gone is [-1, -5], xs is [3, 4, 9]
```

**Why:** "when you remove something you can see exactly what you removed", and that shouldn't depend on its size or on what kind of thing it is (the user's reason); `xs.remove(i)` gives its element alike. Weighed: nothing, as in Swift, the simplest, and giving something back later breaks no program, but whoever needs what went writes the loop by hand; and how many went, as in C++, no second list ever made, but the elements themselves are lost.

## As built

- **The position has no name** (Dec 28 2026, told to the user, not reviewed), so it comes first: `xs.remove(keepOrder = false, 0)` is an error, as `0` stands in `keepOrder`'s place.
- **`keepOrder` may be any bool,** worked out as the program runs too, after the position and before the list changes: `xs.remove(i, keepOrder = careful)`. `last` means the same there as in the position (told to the user, not reviewed).
- **Taking out the last one leaves no gap,** so `xs.remove(last, keepOrder = false)` does what `xs.remove(last)` does.
- **`removeWhere`'s condition** (Dec 28 2026, told to the user, not reviewed) is asked about each element once, from the first to the last, and only looks at it. Any function that answers true or false will do: `x => x < 0`, one with a name, one in a variable. It has no name to be given by, as `append`'s value has none. What stays and what went both keep their order, so there is no `keepOrder` to give, and nothing is copied; the cost grows with the list's length, however many go.
- **A line of its own makes no list of what went:** those are freed at once.
- **A condition can't look at a list yet,** the same or another, `x => x == xs[0]`, nor at a struct holding one, `x => x > bag.limit`: no unnamed function can ([functions as values](function-values.md)). Until then a variable of its own does, `limit := bag.limit`. Once one can, looking at the list being changed must be refused.
- **Other languages' names are told** (told to the user, not reviewed): `xs.removeAll(…)`, `removeIf`, `eraseIf` and `deleteIf` get "did you mean `removeWhere`?" and its fix; `filter`, `retain`, `retainAll` and `keepIf`, whose test says what stays, are told to ask the opposite, with no fix, as the same test would take out the wrong ones.

## Later

**By value, `xs.remove(value = 3)`,** is the user's idea for later, not decided: `remove(1)` gives the element, but by value there is little to give back, so one method would answer in two ways (the user found it "a good point").
