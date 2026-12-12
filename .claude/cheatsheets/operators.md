# Caracal for Python writers: conditions and operators

| Python habit | Caracal | Decision |
|---|---|---|
| `a < b > c` chains any way | chains only one way: `0 < x ≤ 1`, `a == b == c`; mixed directions are errors | syntax.md |
| `a and b or c`, `i + 1 % n`, `x / 2 * pi`, `not a == b` | maths order as usual; brackets needed: `and` with `or`; `%` with `+ - * / //`; after `/`, `//` (`a * b / c` is fine); `not` before a comparison (`a != b`) | syntax.md |
| `10 + a if c else b` | brackets round a side with an operator: `10 + (a if c else b)` or `(10 + a) if c else b`; `-x if x < 0 else x` is fine; chains work as in Python, best bracketed or split over lines | syntax.md |
| `if items:`, `while n:` | conditions, `and`, `or`, `not` take true or false: `while n != 0:` | syntax.md |
| `True`, `False` | `true`, `false`, of type `bool`; printed `true` | names.md |
