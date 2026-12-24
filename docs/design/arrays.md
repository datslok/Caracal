# Arrays: whole-array maths, numpy style

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

```
x := linspace(-5, 5, 1000)
y := gaussian(x, 1.0)                  # gaussian's x: f64 takes one number: applied to all 1000
u[1 .. last - 1] += (alpha * dt / dx^2) * (u[2 ..] - 2 * u[1 .. last - 1] + u[.. last - 2])
rotated := points @ R.T
```

- **Rule (the user's, Dec 11 2026): the list is the maths array, one type.** `List[f64]` grows with `append` and does whole-array maths; there is no separate array type and no converting between them:

  ```
  xs := linspace(0, 1, 1000)
  ys := sin(xs) * 2            # whole-array maths
  ys.append(0.0)               # and it grows
  ```

  **Why:** one thing to learn, and a function taking `List[f64]` takes anything. It costs no speed: indexing is a pointer and a length either way, and the extra capacity number is never read by a maths loop; only a `mut` call makes the compiler read the length again. Python's split is history: its list holds anything, so numpy had to add packed numbers as a library, and a `List[f64]` already is that. A second, fixed-size type would only add safety the [path rule](memory.md) already gives. Small fixed sizes known while compiling (`vec3`, `mat4`) stay their own types ([research](../research/LISTS.md), section 6).
- **Operators work element by element** on arrays; `@` is the matrix product. `==` and `!=` are tests, not operations: one answer for the whole list ([comparisons](comparisons.md), Dec 24 2026).
- **Rule (the user's, Dec 1 2026): a function runs per element only when its parameter says it takes one number.** A parameter with no type gets the whole array; whole-array functions (`len`, `sum`, `mean`) are used as they are. Never a guess:

  ```
  gaussian(x: f64, σ: f64) := exp(-x^2 / (2 * σ^2))
  gaussian(xs, 1.0)          # x takes one number: once per element, one fast loop
  spread(v) := max(v) - min(v)
  spread(heights)            # v has no type: the whole array
  ```
- **numpy's broadcasting rules:** a `(3, 1)` array plus a `(1, 4)` array gives `(3, 4)`.
- **Rule (the user's): `x.column` and `x.row` stand a list up or lay it down, for every pair at once; no numpy `newaxis`:**

  ```
  d := x.column - x.row               # d[i, j] = x[i] - x[j]
  grid.reshape(100, 100, 1) * colours # the rare case with more directions
  ```

  `x.column` is numpy's `x[:, None]`, shape `(n, 1)`; `x.row` is `x[None, :]`, shape `(1, n)`. **Why:** it reads like the maths (a column minus a row gives a table), and `newaxis` was found unintuitive; `reshape` covers the rare case in plain words.
- **A whole line becomes one loop, with no temporary arrays,** using the CPU's vector instructions. numpy makes a temporary array for every operation.
- **Rule (the user's, Dec 1 2026): the right side means its value before the line runs,** as in numpy. In the heat equation, `u` is read and changed in one line; a naive single loop would read neighbours it had already updated. Where the two sides overlap, the compiler computes the right side into one temporary first, then adds it in: two fast loops, never a wrong answer.
- **Rule (the user's, Dec 1 2026): only pure maths is fused.** A function that prints, appends or writes files still works on an array, but runs element by element in order, so its effects come out as written. The compiler tells the two kinds apart.
- **Loops are fast too.** You vectorise because it reads better, not because you have to.

**Why not Julia's dots** (`sin.(x) .* y`): numpy style keeps formulas reading like the paper they came from. Julia chose dots because a compiler can't, in general, guess which calls are per element or prove fusing safe ([Julia and Nim](../research/COMPARE_JULIA_NIM.md)); the three rules above make each case a rule the compiler checks instead of a guess.
