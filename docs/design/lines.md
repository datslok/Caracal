# Long lines

Part of [Caracal's design](../DESIGN.md). How a line goes on to the next.

- **Rule (the user's, Dec 2 2026; widened Dec 8): brackets join lines, and so does an operator with an indent.** Inside `( [ {` a line goes on to the next. Without brackets, a formula goes on if the next line is indented more and an operator ends the first line or starts the next:

  ```
  energy := 0.5 * m * v^2
      + m * g * h
      - friction * distance
  total := kinetic +
      potential
  ```

  **Why:** a long formula looks as on paper, each sign beside its term, while an operator at the end shows that more is coming, also when typed line by line; inside brackets both already work. The indent keeps it safe: such a line was an error before ([research](../research/UNFINISHED_LINES.md)). Weighed: only one of the two, one way to write it.
- **Rule (the user's, Dec 8 2026): the line of an `if`, `elif`, `while` or `for` goes on the same way, indented one level more than its block:**

  ```
  if speed > limit
          and height > 0 then
      brake()
  ```

  Less is an error, "indent this more than the block below". **Why:** it works as formulas do, and the condition can't be mistaken for the block; Godot's style guide asks for the same two levels ([research](../research/UNFINISHED_LINES.md)). Weighed: brackets always, where the condition's end is seen but two more lines are spent; one level, one rule everywhere, but `and height > 0 then` lines up with `brake()`.
- **Rule (the user's, Dec 8 2026): `else` starts an indented line as an operator does, and a function that is just one value may have it below its `:=`, without `return`:**

  ```
  sign(x) :=
      if x > 0 then 1
      else if x == 0 then 0
      else -1

  energy(m, v, h) :=
      0.5 * m * v^2
      + m * g * h
  ```

  There the `else` and operator lines line up with the first; after an operator ending a line the next is indented more, as anywhere (as built, Claude's choice). An indented line may start with `then` too (as built, Claude's choice, Dec 13 2026). A body of more lines needs `return`, and the error says so. A body that is one call gives what the call gives, as `f() := g()` does. **Why:** it looks like a piecewise function on paper, and `square(x) := x^2` needs no `return` either. Weighed: only `sign(x) := if x > 0 then 1` with the `else` lines indented below, nothing new to learn, but the cases don't line up.
- **Rule (the user's, Dec 8 2026): a line that only works out a value is an error,** such as `- p` or `a + b` alone; a call is fine. **Why:** with the indent forgotten, `t := k` and `- p` below it ran, and `t` was silently `k`.
- **Rule (the user's, Dec 2 2026): a `\` at a line's end is an error,** with the help "wrap the expression in `( )`". **Why:** a backslash breaks silently when an invisible space follows it, and Python's style guide prefers brackets too ([PEP 8](https://peps.python.org/pep-0008/#maximum-line-length)); allowing it later breaks no program.
- **Rule (the user's, Dec 2 2026): a line going on inside a bracket is indented more than the line that opened it,** or starts with a closing bracket (`]` may line up with `values := [`). Any other line ends the bracket there, with an error at it ("this `(` is never closed"), and the rest of the file is checked as usual. **Why:** in Python one missing `)` swallows the file to its end, hiding every later mistake; this is how everyone indents anyway, and the formatter will too.
