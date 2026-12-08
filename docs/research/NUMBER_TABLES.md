# Numbers in tables: digits after the dot, lined-up columns

Research for phase 3's last building step, "numbers lined up in a table's columns" (Dec 8 2026). Already decided: what `print` shows by itself, the shortest digits that read back ([numbers.md](../design/numbers.md)). Not built: text (phase 4), and `print` of more than one value, so a row is a tuple today, `print((t, x, y))`. Each claim comes from the page linked; *(run)* was tried in Python on this machine.

## 1. Asking for two digits after the dot

| Language | Spelling | Where it lives |
|---|---|---|
| Python | `f"{x:8.2f}"` | a small language inside text: `[options][width_and_precision][type]` ([string](https://docs.python.org/3/library/string.html#format-specification-mini-language)) |
| Nim | `fmt"{x:9.3f}"`; `formatFloat(x, ffDecimal, 4)` | text ([strformat](https://nim-lang.org/docs/strformat.html)); a function giving text ([strutils](https://nim-lang.org/docs/strutils.html#formatFloat)) |
| Rust | precision "how many digits after the decimal point", `{:.2}` | text ([fmt](https://doc.rust-lang.org/std/fmt/index.html)) |
| Zig | `"{d:.2}"` | text ([zig.guide](https://zig.guide/standard-library/advanced-formatting/)) |
| Odin | `%8.2f` or `{:6.2f}` | text ([fmt](https://pkg.odin-lang.org/core/fmt/)) |
| Julia | `@printf "%.2f" x` | C's text codes, a macro ([Printf](https://docs.julialang.org/en/v1/stdlib/Printf/)) |
| Swift | `x.formatted(.number.precision(.fractionLength(2)))` *(from memory; Apple's page didn't load)* | a method giving text |
| Mojo | none found on its format pages ([format](https://mojolang.org/docs/std/format/)) | |
| numpy, pandas, Polars, MATLAB | `set_printoptions(precision=2)`, `display.precision`, `float_precision=3`, `format short` | a setting, by name, for everything shown ([numpy](https://numpy.org/doc/stable/reference/generated/numpy.set_printoptions.html), [pandas](https://pandas.pydata.org/docs/user_guide/options.html), [Polars](https://docs.pola.rs/api/python/stable/reference/api/polars.Config.set_float_precision.html), [MATLAB](https://www.mathworks.com/help/matlab/ref/format.html)) |

- **General languages put it in text, as codes; the tools scientists read numbers in use a named setting.** Python's codes need cheat sheets, of which there are many ([one](https://cheatography.com/brianallan/cheat-sheets/python-f-strings-number-formatting/pdf)).
- **Rounding the number itself isn't enough:** `round(100 * x) / 100` prints 2.50 as `2.5`, so columns don't line up. `projectile.car` does this for now.
- **The digits are the true value's, correctly rounded:** 2.675 is stored just below, so `.2f` gives `2.67` in Python *(run)*. A true tie goes to the even digit: `0.125` gives `0.12` *(run)*, and Rust says "round half-to-even". Caracal's `round` breaks ties the same way.
- **A small negative keeps its sign:** `-0.001` gives `-0.00` in Python *(run)*; to settle when built.
- **`inf` and `nan` stay words** *(run)*; a whole number ignores the precision in Rust ("For integral types, this is ignored"), while Python's `.2f` gives `3.00` *(run)*.

## 2. Lining columns up

- **A width by hand** (Python, Nim, Rust, Zig, Odin, C): `8` means at least 8 characters, numbers to the right by default. A longer number is printed whole and pushes its row out of line *(run)*; Fortran prints asterisks instead ([edit descriptors](https://fortranwiki.org/fortran/show/Edit+descriptors)).
- **Right-aligned with the same digits after the dot, the dots line up by themselves;** Polars' page gives exactly this recipe. R uses "the same number of decimal places … throughout a vector" ([print](https://stat.ethz.ch/R-manual/R-devel/library/base/html/print.default.html)).
- **Widths worked out from the rows:** Go's `tabwriter` makes each column as wide as its widest cell, so it "must buffer input internally, because proper spacing of one line may depend on the cells in future lines", and the program must call `Flush` ([tabwriter](https://pkg.go.dev/text/tabwriter)). Nothing shows while a long simulation runs.
- **A table as a value:** MATLAB's `table(t, x, y)` takes its headings from the variables' names ([table](https://www.mathworks.com/help/matlab/ref/table.html)); Odin's `core:text/table` is filled row by row, then written plain, as Markdown or as HTML ([table](https://pkg.odin-lang.org/core/text/table/)). Both need all rows in memory, so lists (phase 4).

## 3. How the digits are made

- Schubfach, which `print` uses, gives the shortest digits, and rounding those again can be wrong: two roundings. Fixed digits need the exact value: big whole numbers (simple, small, slow only for extreme sizes) or Ryu Printf (fast, exact, with tables; [ryu](https://github.com/ulfjack/ryu)).

## What it means for Caracal

- **Digits after the dot and lining up are two decisions,** in that order. The first must work before text exists and still fit once it does.
- **Follow everyone on the value:** correctly rounded from the true value, ties to even, zeros kept, `inf` and `nan` as words.
- **Open for the user, one at a time:** how two digits are asked for; how a row of several values is printed and lined up.
