---
paths:
  - "**/*.car"
  - "docs/design/**"
  - "README.md"
---

# Writing Caracal: where it differs from Python

Caracal reads like Python; the sheets below list the places your Python habits are wrong, one sheet a topic. **Before writing or changing Caracal, read the sheet of every topic it touches.** Each row links to its decision in `docs/design/`, which wins if a sheet disagrees.

| Topic | Sheet | The Python habits it covers |
|---|---|---|
| Syntax, names, modules, tests | [syntax](../cheatsheets/syntax.md) | `x = 5` creating, `def`, globals, dicts, long formulas, `snake_case`, imports, `def test_`; keywords, what stays as in Python, one-line bodies, borrowings from other languages |
| Conditions and operators | [operators](../cheatsheets/operators.md) | chained comparisons, `and`/`or` and `%` without brackets, `a if c else b`, written `if c then a else b`, `if items:`, `True` |
| Numbers, maths, printing | [numbers](../cheatsheets/numbers.md) | `**`, `.5`, `int(x)`, clipping, overflow, `inf` and `nan`, mixing `f32` and `f64`, f-strings and `print`; maths symbols (`≤`, `√`, `r²`) |
| Tuples, intervals, lists, slices | [collections](../cheatsheets/collections.md) | tuples, `range`, `u[-1]` and slices, copies and moves, changing a list while a name still looks at it |
| Loops over a list, taking elements out | [lists](../cheatsheets/lists.md) | changing a loop's variable, growing a list inside its own loop, `xs.pop()`, `del xs[i]`, `xs.remove(value)` |
| Functions, structs, interfaces, parameters | [functions](../cheatsheets/functions.md) | `lambda`, `class`, `_private`, untyped functions, raising, changing or storing an argument, `__mul__` |

A decision that changes how Caracal differs from Python updates its row in the topic's sheet; a new topic gets a sheet and a line here (the docs check names a sheet missing from this table).
