# One thing or several: `T*` and `T+`

Part of [Caracal's design](../DESIGN.md). A function that takes, or gives back, one thing or a list of them. Research: [ONE_OR_A_LIST.md](../research/ONE_OR_A_LIST.md).

**The user's choice, Dec 31 2026: `T*` is none, one or several, and `T+` at least one,** as the Kleene star and plus of maths (ChatGPT's idea, pasted by the user). `*` is built first, `+` with [`plot`](plotting.md):

```
total(xs: f64*) := ...               # none is fine: an empty sum is 0
smallest(xs: f64+) := ...            # at least one: nothing has no smallest
animate(..., draw: T -> Picture*)    # an empty drawing is fine

total([])        # none
total(a)         # one
total([a, b])    # several
```

**Rule (the user's, Dec 31 2026): one thing is written plainly, several are always a list.** `total(a, b)` is an error, one argument too many, and so is a tuple, which is one thing with parts, as a point is. This changes the choice of Dec 30, that a function takes any number of arguments. **Why:** if you want several, you need a list of them, which is intuitive (the user's reason); it is one rule going in and coming out, and nothing has to be named because it stands after the several. Allowing `total(a, b)` later breaks no program. `min(a, b)` is no exception: it is a function of two numbers.

- **It is always a list once handed over:** inside the function `xs` is one, and what a function gives as `f64*` is one for its caller, `[0.0]` and never `0.0`.
- **The same going in and coming out.** Under a written `-> f64*` each `return` may give one or a list, as under `-> f64` a `return 0` gives `0.0`:

  ```
  roots(a) -> f64* :=
      if a < 0 then return []
      if a == 0 then return 0.0
      return [-sqrt(a), sqrt(a)]
  ```

- **Types stay optional:** `roots(a)` with a list on every `return` needs no `->`. Mixing one and a list without it stays an error, whose help says to write `-> f64*`, as it is most often a forgotten pair of brackets. A function given to `draw: T -> Picture*` writes nothing.
- **A list handed over is the several things,** never one thing wrapped again, as in Nim: for `rows: List[f64]*`, `[1.0, 2.0]` is an error and `[[1.0, 2.0]]` one row.
- **Only in a function's first line,** and for what a function given gives back. A variable or a field says `List[f64]`.
- **An empty list for `T+`** is an error while compiling where it is written `[]`, else it stops the program at that call or `return`.
- **`T?` is not decided:** how a value may be missing is a decision of its own ([names](names.md)).

**Why:** `min` beside `sum` shows a difference that is real in maths, and the first line then tells it. Weighed:

- **`OneOrMany[T]`,** understood the first time it is read and like `List[T]`, but it can't tell "at least one" from "maybe none".
- **`T...`,** one dot from an interval's `..`; **`T or List[T]`,** both types written out; **`many T`,** which hides that one is fine.
- **Against `T*` and `T+`:** in maths ℝ⁺ is also the positive numbers, and in C++ `T*` is a pointer.
