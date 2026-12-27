# Caracal for Python writers: conditions and operators

| Python habit | Caracal | Decision |
|---|---|---|
| `a < b > c` chains any way | chains only one way: `0 < x ≤ 1`, `a == b == c`; mixed directions are errors | syntax.md |
| `a and b or c`, `i + 1 % n`, `x / 2 * pi`, `not a == b` | maths order as usual; brackets needed: `and` with `or`; `%` with `+ - * / //`; after `/`, `//` (`a * b / c` is fine); `not` before a comparison (`a != b`) | syntax.md |
| `a if c else b` | the question first: `if c then a else b`; brackets round a side with an operator after `else`, `if c then 10 + a else (b + 1)`, and round it all after one, `10 + (if c then a else b)`; `if x < 0 then -x else x` is fine; chains: `if c then a else if d then b else e`, best bracketed or split over lines | syntax.md |
| `if items:`, `while n:` | conditions, `and`, `or`, `not` take true or false: `while n != 0 do` | syntax.md |
| `True`, `False` | `true`, `false`, of type `bool`; printed `true` | names.md |
| `(1, 5) < (2, 0)` is true, the first difference deciding | false: `<` and `<=` ask every part, `low < p < high`; on tuples and lists, rows inside too; lists of two lengths, or both empty, stop the program; where empty is normal, `xs.len() == 0 or xs < ys` | comparisons.md |
| `np.array_equal(xs, ys)`; numpy's `xs == ys` per element | `xs == ys` is one answer for the whole list; per element is `each xs == ys`, more than one test in brackets, `each (xs > 0 and ys > 0)`; built: `==` and `!=`, not `each` | comparisons.md |
