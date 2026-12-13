# Printing a list of structs

Part of [the research](../INDEX.md), for `print(ps)` on a list of structs or tuples (ROADMAP.md). The open question: one line, or a line an element. Numbers were decided from [LISTS.md](LISTS.md), section 9. Checked Dec 12 2026 where a source is linked.

## How others lay it out

| Who | Layout | Chosen by |
|---|---|---|
| Python's `print` | one line, whatever its length *(from memory)* | nothing |
| Python's `pprint` | "keeps objects on a single line if it can, and breaks them onto multiple lines if they don't fit", then each item on its own line; dataclasses since 3.10 ([pprint][py-pprint]) | a width, 80 columns by default |
| Node's `util.inspect` | one line while it fits `breakLength`, 80 ([util][node]; read in a summary) | a width |
| Rust's `{:?}` and `{:#?}` | one line; a line a field, with trailing commas ([std::fmt][rs-fmt]) | asked for |
| Julia's REPL | a line an element, numbers too ([arrays][jl-arrays]) | always |
| numpy's records | `array([('Rex', 9, 81.), ('Fido', 3, 27.)], …)`, a short one on one line ([records][np-rec]); lines wrapped at 75 ([set_printoptions][np-print]) | a width |

**When each element is a row, the cut comes sooner:** pandas shows at most 60 rows, and past that 10 ([options][pd-options]); numpy's 1000 counts numbers ([set_printoptions][np-print]).

## What Caracal has today

- **Pasting back** (structs.md) works with a line an element, but not with a comma after the last one: `[1, 2,]` is a syntax error (tried Dec 12 2026), so a printed list can't end with one.
- **The summary past 1000 elements** (list-printing.md) was decided so a forgotten `print` doesn't flood the terminal; a thousand structs a line each would.

## A list of lists

For `print(grid)`, checked Dec 13 2026.

- **numpy** always prints a row a line, its numbers lined up in columns, even 4 rows of 3: `[[ 0  1  2]`, ` [ 3  4  5]`, … ([quickstart][np-quick]). Too large, it "only prints the corners": the first and last 3 rows, and 3 numbers at each end of a row. Its 1000 counts every number of the array, not its rows ([set_printoptions][np-print]).
- **Python's `print`** writes `[[1, 2], [3, 4]]` on one line whatever its length *(from memory)*; `pprint` breaks it only past 80 characters ([pprint][py-pprint]).
- **What today's rules would do alone:** a 1000 by 1000 grid shows 6 rows past 50, but each of them whole, as a row of 1000 isn't past 1000: 6000 numbers.
- **The maths grid,** `d[i, j]`, one block with a shape ([lists](../design/lists.md)), is another type; a list of lists is for rows of different lengths.

[py-pprint]: https://docs.python.org/3/library/pprint.html
[node]: https://nodejs.org/api/util.html
[rs-fmt]: https://doc.rust-lang.org/std/fmt/index.html
[jl-arrays]: https://docs.julialang.org/en/v1/manual/arrays/
[np-quick]: https://numpy.org/doc/stable/user/quickstart.html#printing-arrays
[np-rec]: https://numpy.org/doc/stable/user/basics.rec.html
[np-print]: https://numpy.org/doc/stable/reference/generated/numpy.set_printoptions.html
[pd-options]: https://pandas.pydata.org/docs/user_guide/options.html
