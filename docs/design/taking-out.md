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

- **The order is kept:** every later element moves one place down, so taking out the last one costs the same however long the list is, and another one grows with how many come after it.
- **The element itself is given,** moved out and not copied, a row or a struct holding lists too.
- **A position outside the list stops the program,** as `xs[7]` does, and so does an empty list.
- **`last` is a position in the list whose method it is given to,** in a list's own `remove` as inside `[ ]` ([intervals](intervals.md)). A struct's own method called `remove` has none: `last` inside it belongs to the brackets around it, as in `xs[bag.remove(last)]`, and is an error where there are none.
- **It changes the list, so it needs a variable or a part of one,** as every change does ([parameters](parameters.md)): `xs.copy().remove(last)` is an error.

**By value, `xs.remove(value = 3)`,** is the user's idea for later, not decided: `remove(1)` gives the element, but by value there is little to give back, so one method would answer in two ways (the user found it "a good point").
