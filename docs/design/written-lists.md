# A written list takes its type

Part of [Caracal's design](../DESIGN.md), beside [lists](lists.md) and [a struct as a tuple](struct-as-tuple.md). Research: [WRITTEN_LISTS.md](../research/WRITTEN_LISTS.md).

**Rule (the user's go, Dec 30 2026): a list written in place takes the type it is given, element by element,** each as if it were given alone:

```
ns: List[f64] = [n, n]                       # n an i64: [3.0, 3.0]
ts: List[(x: f64, y: f64)] = [v, t]          # v a Vec2, t such a tuple
total([n, n])                                # total(ns: List[f64])
```

A list in a variable never changes its type: `ns: List[f64] = ms` stays an error, `ms` a `List[i64]`.

**Why:** `[2, 3]` and `[n, 0.5]` fit a `List[f64]` already, so `[n, n]` failing beside them surprised. Nothing is copied that wasn't: the list is being made there, where one in a variable would be made anew, a cost nobody wrote. C#, Java and Go do the same ([research](../research/WRITTEN_LISTS.md)). No second option was found: an error in every such line has nothing for it.

**What follows from older rules:**

- **Where nothing is expected the list has its elements' type,** as before: `xs := [n, 0]` is a `List[i64]`, and `[v, t]` alone an error.
