# Caracal for Python writers: loops over a list, and taking elements out

| Python habit | Caracal | Decision |
|---|---|---|
| `for x in xs: x = x * 2`, `for i in range(n): i = 2` | an error: a loop's variable can't change; `for x in mut xs` changes the list, `y := x * 2` is a value of your own | lists.md |
| `for x in xs: xs.append(...)` | an error: a list can't change size inside a loop over it; append after the loop, or loop by position, `while i < xs.len()`; `xs[i] = v` is fine | lists.md |
| `xs.pop()`, `xs.pop(1)`, `del xs[1]`; `xs.remove(3)` removing the value 3 | `xs.remove(last)`, `xs.remove(1)`: always a position, so `xs.remove(3)` takes out what stands at position 3; gives the element, moved, so `row := grid.remove(0)` needs no copy; an empty list or a wrong position stops the program; the order needn't stay: `xs.remove(i, keepOrder = false)`, the last one put in the gap, quick on a long list; by value isn't built | taking-out.md |
| `xs = [x for x in xs if x >= 0]`, `filter(f, xs)` | `xs.removeWhere(x => x < 0)`: the condition says what goes, not what stays; changes `xs` itself, the order kept, and gives back a list of those that went | taking-out.md |
