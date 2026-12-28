# Every use of a waiting list

Covers: `tests/waiting_table_test.cpp`

One of the table tests in [testing](testing.md).

`tests/waiting_table_test.cpp` takes a list still waiting for its type, `[0, 0]`, reaches it in every way, does everything there, then writes a decimal elsewhere in the same list (the user's go, Dec 27 2026; [why](../research/BLIND_READER.md)):

```
grid := [[0, 0], [0, 0]]
print(grid[0].len())      # a place, and a use of it
grid[1][0] = 2.5          # does the grid still take a decimal?
print(grid)
```

- **13 places:** the list, a row by a written or a run-time position, a deeper row, a list in a tuple in a list, a row reached through a slice, slices of a list, of a slice and of a row, an empty list and an empty row, a tuple in a list, and a list in a tuple variable.
- **27 uses:** nothing, its length, printing, changing a number, filling, replacing, `append`, `reserve`, `clear`, `shrinkToFit`, `remove`, reading, naming, loops, `+=`, an exchange, `mut` names, `==`. Each says which places it fits.
- **Whether the decimal is taken comes from the rules** ([lists](../design/lists.md)), each use marked `waits`, `settles` or `nothing`, where they don't say, with the rule beside it; never from the compiler.
- **What it prints comes from a twin:** the same lines with the type written, `grid: List[List[f64]] = …`, must print the same. So a wrong number is caught also where the rules don't say.
- **Known gaps** are listed in `gaps`: the rules say it waits, and it doesn't yet. Each is in phase 6 of `ROADMAP.md`. One that starts to wait fails the table until it is taken off the list, and from then on its numbers are compared with its twin's.
- **A new way to reach or to use a list joins it in its own step:** a line in `places` or `uses`. A rule decided for a use marked `nothing` changes its mark.
- **What it doesn't cover:** two uses before the decimal, a list inside a function or an `if`, a typed value in place of the decimal, and which message is given; `tests/waiting_rows_test.cpp` and the message files have some of these. Waiting structs, `Stack()`, settle by rules of their own.
- **Cost:** places × uses, 258 cases in one test, 2.5 s in a release build on the laptop (Dec 27 2026).
