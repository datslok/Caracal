# Arrays: whole-array maths, numpy style

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

```
x := linspace(-5, 5, 1000)
y := gaussian(x, 1.0)                  # gaussian takes one number: applied to all 1000
u[1 .. end - 1] += alpha * dt / dx^2 * (u[2 ..] - 2 * u[1 .. end - 1] + u[.. end - 2])
rotated := points @ R.T
```

- **Operators work element by element** on arrays; `@` is the matrix product.
- **Your own functions work on arrays automatically:** a function taking one number applies to every element. A function written for whole arrays (`len`, `sum`, `mean`) is used as it is.
- **numpy's broadcasting rules:** a `(3, 1)` array plus a `(1, 4)` array gives `(3, 4)`.
- **Rule (the user's): `x.column` and `x.row` stand a list up or lay it down, for every pair at once; no numpy `newaxis`:**

  ```
  d := x.column - x.row               # d[i, j] = x[i] - x[j]
  grid.reshape(100, 100, 1) * colours # the rare case with more directions
  ```

  `x.column` is numpy's `x[:, None]`, shape `(n, 1)`; `x.row` is `x[None, :]`, shape `(1, n)`. **Why:** it reads like the maths (a column minus a row gives a table), and `newaxis` was found unintuitive; `reshape` covers the rare case in plain words.
- **A whole line becomes one loop, with no temporary arrays,** using the CPU's vector instructions. numpy makes a temporary array for every operation.
- **Loops are fast too.** You vectorise because it reads better, not because you have to.

**Why not Julia's dots** (`sin.(x) .* y`): numpy style keeps formulas reading like the paper they came from.
