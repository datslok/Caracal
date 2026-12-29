# Printing lists

Part of [Caracal's design](../DESIGN.md). How `print` writes a list, a list of structs and a grid; lists themselves are in [lists](lists.md). Research: [LIST_PRINTING.md](../research/LIST_PRINTING.md).

- **Rule (the user's, Dec 12 2026): a list past 1000 elements prints as a summary** (past 50 for structs and tuples, below), its first and last 3 and its length; `print(xs, all = true)` prints all of it; the 1000 is one named tuning value:

  ```
  print(linspace(0, 1, 1_000_000))
  # [0.0, 1e-6, 2e-6, ..., 0.999998, 0.999999, 1.0] (1,000,000 elements)
  ```

  (`linspace` isn't built yet; any list of a million prints so.)

  **Why:** a forgotten `print` in a loop would otherwise flood the terminal for seconds, and a quick look at big data stays readable, as numpy users know. Weighed: everything, as Python's lists, which can always be pasted back as code, rarely wanted at that size ([research](../research/LISTS.md), section 9).

  **The length in groups of three (the user's choice, Dec 12 2026),** `(1,000,000 elements)`. **Why:** 1000000 and 10000000 are hard to tell apart at a glance, and the leak report and the call stack write their counts so; a summary can't be pasted back anyway. Weighed: plain digits, as `print(1000000)` writes the number.
- **A list of structs or tuples prints on one line if it fits in 80 characters, otherwise one element a line (the user's choice, Dec 12 2026):**

  ```
  [
      Ball(x = 0.0, mass = 1.0),
      Ball(x = 2.5, mass = 1.0),
      Ball(x = 4.1, mass = 2.0)
  ]
  ```

  **Why:** short lists stay short, long ones read like a table, and both can be pasted back; Python's `pprint` does it at 80 too. Against it: the same `print` changes shape as the list grows. Weighed: always one line, one rule for every list but unreadable past a handful; always a line an element, a steady shape but four lines for `[(0, 0), (1, 2)]` ([research](../research/LIST_PRINTING.md)).

  **Past 50 elements it prints as a summary (the user's choice, Dec 12 2026),** its first and last 3, a line `...,` between them, and `] (100 elements)` at the end; `all = true` prints every one; the 50 is one named tuning value. **Why:** what matters is how much of the screen a list fills, and a struct takes a whole line, so 50 is about a screenful, as the 1000 is for numbers; pandas cuts past 60 rows. Against it: two limits to remember, and 100 structs need `all = true`. Weighed: 1000 for every list, one limit, but 900 structs scroll everything else away.
- **A list of lists prints as a list of structs does (the user's choice, Dec 13 2026):** on one line if it fits in 80 characters, otherwise one row a line:

  ```
  [[1, 2, 3], [4, 5, 6]]

  [
      [20.0, 80.0, 20.0, 80.0, 20.0, 80.0, 20.0],
      [30.0, 70.0, 30.0, 70.0, 30.0, 70.0, 30.0]
  ]
  ```

  **Why:** one rule for every list whose elements aren't single numbers, and short ones stay short. Against it: a 3 × 3 table fits on one line, so it doesn't look like one; but a list of lists is for rows of different lengths, and the maths grid `d[i, j]`, a type of its own, can still always print as a table, decided when it is built. Weighed: always a row a line (numpy), a steady shape, but four lines for `[[1], [2]]` and a second rule ([research](../research/LIST_PRINTING.md)).
- **A grid's rows print plain, each as it prints alone; lining up its columns is an option asked for** (the user's choice, Dec 13 2026). **Why:** a print is mostly a quick look at whether the numbers are sensible, and a closer look gets set up a bit anyway. Weighed: lined up unasked, as numpy does, easier to read down a column, but one long number widens all of its column.
- **A huge grid shows its corners: a row inside it is cut past 50 numbers, as its rows are** (the user's choice, Dec 13 2026), `[0, 1, 2, ..., 997, 998, 999] (1,000 elements)`. **Why:** it always fits a screen, with one limit both ways. Against it: 5 rows of 60 are cut too, without `all = true`. Weighed: rows whole up to 1000, as a list alone, 6000 numbers for 1000 by 1000.
- **`aligned = true` lines up a grid's columns** (the user's choice, Dec 13 2026): `print(grid, aligned = true)` finds each column's width itself and always gives a row a line, as columns only show that way; `decimals` works beside it.

  ```
  [
      [ 5, 120,    7, 1500],
      [12,   8, 1430,    2]
  ]
  ```

  **Why:** it is asked for when looking closer, and guessing a width first gets in the way. Weighed: `width = 5`, nothing new to learn and two grids lining up with each other, but a width too small pushes a row out of line; it can still be added to lists.

## As built

- **Printing (Dec 12 2026, told to the user, not reviewed):** `print(xs, decimals = 2)` gives each element two decimals, as a tuple's parts; a whole number's list ignores it, as a whole number does. `width` is refused as on a tuple, "`width` lines up single values, but this is a List[f64]", with the help to give its elements apart. `all` takes any bool, also one known only when running; anything else is "`all` takes true or false, but this is a whole number", and `all` beside no list is "`all` is for lists, but nothing here is a list", with the help "take out `all = true`".
- **Printing a list of structs or tuples (Dec 12 2026, told to the user, not reviewed):** the 80 counts the list's own text, not what the same `print` writes before it; characters, not bytes, so `θ` is one. A summary that fits in 80 stays on one line, `[(0, 1), (1, 1), (2, 1), ..., (48, 1), (49, 1), (50, 1)] (51 elements)`. `decimals` reaches every decimal inside. A list of structs holding an interval says what the struct alone does, "printing an interval isn't built yet".
- **A struct or tuple holding a list (Dec 13 2026, told to the user, not reviewed)** prints on one line however long, `Mesh(id = 1, points = [0.5, 2.0])`, each list in it cut past 50 elements as a grid's row is; `all = true` and `decimals` reach them.
- **`aligned` (Dec 13 2026, told to the user, not reviewed):** the numbers end at the same place, as `width` does, so decimals line up on their points only with `decimals`. A short row ends earlier. Only the rows and numbers a summary shows count for a width. It takes any bool, as `all` does, and leaves the other values of the same `print` alone. For anything but a list of lists of numbers or bools: "`aligned` lines up a list of lists of numbers, but nothing here is one", with the help to take it out; not while nothing says yet what a list holds, as it may be a grid (the user's go, Dec 20 2026). `width` on a grid now points to it.
