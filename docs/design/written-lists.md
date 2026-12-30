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

## As built

Built Dec 30 2026, told to the user, not reviewed:

- **Expected** is what it is for [a struct as a tuple](struct-as-tuple.md): a variable's type, `=`, a parameter, a field, a default, a written return type, `append`, a slice written over; and inside another list, a tuple or a struct written there, `(List[f64], i64)` given `([n], 1)`.
- **Rows beside each other share a type as numbers do:** `[[n], [0.5]]` is a `List[List[f64]]`, as `[n, 0.5]` is a `List[f64]`; so is `[[n], a]` with `a` a `List[f64]`. A struct beside a tuple shares nothing.
- **Beside a `T`:** `ends([n], 0.5)`, for `ends[T](xs: List[T], y: T)`, has `T` an `f64`, as two numbers given alone do.
- **Still an error:** `if c then [n] else [0.5]` where no type is written, as a list with a type never widens there ([lists](lists.md)); returns of a function without a written type; and a list written in an unnamed function, `k => [k, 0]` given where `i64 -> List[f64]` is asked, `[1, 0]` too (`ROADMAP.md`, phase 7).
- **Messages:** where a type is expected, elements sharing none are told at the first that doesn't fit: "an element of a List[f64] is an f64, but this is a bool".
