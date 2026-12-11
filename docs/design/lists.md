# Lists

Part of [Caracal's design](../DESIGN.md). A list, `[1.0, 2.0, 3.0]` of type `List[f64]`, is also the maths array ([arrays](arrays.md)); who owns it, windows and looks are in [memory](memory.md). Research: [LISTS.md](../research/LISTS.md).

- **Rule (the user's, Dec 11 2026): an empty `[]` takes its type from later use.** `results := []` waits; the first use that says what it holds settles it, here `List[f64]`:

  ```
  results := []
  for t in times:
      results.append(height(t))    # settles results as List[f64]
  ```

  A later use that disagrees is an error naming both lines. A `[]` nothing ever settles is an error: "`results` is never given anything, so its type is unknown". Where the type is known already, `results: List[f64] = []`, `f([])` or `return []`, it is taken from there.

  **Why:** starting empty and appending in a loop is how many simulation scripts begin, and Python's line works unchanged. Caracal already settles things from where they're used: `const g := 9.81` takes the type it meets, a function's `T` its later arguments. Weighed: Swift's rule, the type known on `[]`'s own line, which keeps each type readable there but makes this common line write a type ([research](../research/LISTS.md), section 5).
- **Following from earlier rules,** not decided apart: `[1, 2.5]` is a `List[f64]`, as a whole number goes wherever a decimal is expected ([numbers](numbers.md)); a 2-D grid is one block with a shape, `d[i, j]`, as [arrays](arrays.md)' broadcasting and `reshape` need, its type's name decided when grids are built; a list of lists, `List[List[f64]]`, stays for ragged rows.
