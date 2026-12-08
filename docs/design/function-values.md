# Functions as values

Part of [Caracal's design](../DESIGN.md). Handing a [function](functions.md) to another function, or keeping it in a variable. Research, and what is still open: [FUNCTION_VALUES.md](../research/FUNCTION_VALUES.md).

- **A function is a value** (the user's choice, Dec 1 2026). An unnamed one is passed straight in, such as `integrate(x => exp(-x^2), 0 .. 10)`. It uses `=>`, "maps to" (x ↦ x²); `->` belongs to types. `square(x: f64) := x^2` means the same as giving `square` an unnamed function, but for the script's variables (below).
- **Rule (the user's, Dec 8 2026): a variable used inside an unnamed function has the value it had when the function was made,** and a warning tells when it changed since:

  ```
  k := 2.0
  scale := x => k * x     # scale is x ↦ 2x from here on
  k = 10.0                # fine: k itself is an ordinary variable
  print(scale(1.0))       # 2.0, with a warning: `k` changed after `scale` was made
  ```

  The warning comes where the compiler can see both the change and a later use of the function; its help is to make the function again, or to give it `k` as an input, `(x, k) => k * x`. **Why:** it's the maths meaning, and what a number does already: after `y := k * 3`, changing `k` leaves `y` alone. The function carries its own `k`, so it can be returned or stored, and functions made in a loop each keep their own round's value; Python's and Go's all saw the last one, a common bug. Weighed: the variable itself, Python's way. One change of `k` then reaches every function using it and `x => total += x` can work, but a line far away changes what `scale` does, and `scale` can't outlive `k`.
  - **It can't change a variable outside itself:** `x => total += x` is an error. Allowing it later breaks no program.
  - **A big value is never copied for it** ([memory](memory.md)): `integrate(t => heights[t], …)` looks at `heights` during the call. One that is kept comes with lists.
  - **An unnamed function sees a script's variables, a named one only its `const`s** ([syntax](syntax.md)): the unnamed one is made at its own line, when they are set; a named one may be called above it.
