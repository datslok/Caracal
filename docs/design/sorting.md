# Sorting

Part of [Caracal's design](../DESIGN.md). Research, and what is still to decide: [SORTING.md](../research/SORTING.md).

**The user's choice, Dec 27 2026: `xs.sort()` puts the list itself in order, and `xs.sorted()` gives a new one,** the list left as it was. Not built yet:

```
times := [12.4, 9.8, 11.1]
fastest := times.sorted()       # [9.8, 11.1, 12.4], times untouched
times.sort()                    # times is now in order

fastest := times.sort()         # error: gives no value
times.sorted()                  # error: makes a list and does nothing with it
```

**Why:** looking at things in order without changing them is common, and one short line; both have a dot, as `xs.copy()` has ([calls](calls.md)). The two words are two letters apart, so mixing them up is an error both ways. Against it: `sorted` copies without the word `.copy()` ([memory](memory.md)), though its name says a new list comes, and the copy is cheap beside the sorting. Weighed: `sort` alone, one word and every copy seen, but two lines more wherever the old order is kept; and `sorted(xs)` beside `xs.sort()`, which look less alike, but in two formats, for no reason but that Python has them. Left out: `sorted` alone, as both together do all it does.
