# Caracal for Python writers: numbers, maths and printing

| Python habit | Caracal | Decision |
|---|---|---|
| `x ** 2`, `2 ** -1`, `10 ** k` | `x^2`; `10^-3` is `0.001` (a written negative power gives a decimal); `10^k` with `k` negative stops: `10.0^k` | syntax.md, powers.md |
| `.5`, `5.` | `0.5`, `5.0`: digits on both sides of the dot; `3e8` is a decimal | numbers.md |
| `int(x)`, `float(x)` | `x -> f32`; decimal to whole only by `floor`, `round`, `trunc` | numbers.md |
| `np.clip(x, 0, 255)`, `max(0, min(x, 255))` | `clamp(x, 0 .. 255)`, an interval (built in); `clamp(x, 0.0 ..< 1.0)` gives the last decimal below 1; an empty interval stops | maths.md |
| `x*x*x` for speed | `fastPower(x, 3)`: whole powers, decimals maybe a few last digits off; `x^3` is the nearest | maths.md |
| `f"{x:8.2f}"`, `print(a, b, sep=",")`, long lists | `print(a, b, decimals = 2, width = 8)`; no `sep` or `end`, no text yet; a list past 1000 summarised, of structs or a grid's rows and columns past 50 (`all = true`: in full); `print(grid, aligned = true)` lines up a grid's columns | numbers.md, lists.md |
| ints grow without limit | whole-number overflow stops the program; `wrap(a * b + c)` goes round instead (only the text in its brackets; `wrap(300 -> u8)` is 44) | numbers.md, wrapping.md |
| `1.0 / 0.0`, `math.sqrt(-1.0)` raise; `float("inf")`, `math.nan` | gives `inf` (`0.0 / 0.0` and `sqrt(-1.0)` are `nan`; a written `0.0` warns); `inf`, `∞`, `nan`, `pi` and `π` are built in; whole division by `0` stops the program | numbers.md, maths.md |
| `f32 * f64` mixes | an error until one side converts; comparing them is fine, by true value; a whole number goes where a decimal is expected, as in Python (`n * 0.5`, `half(n)`) | numbers.md, comparisons.md |

**Maths symbols:** `≤ ≥ ≠ ∈ √ ↦ ∞` mean the same as `<= >= != in sqrt => inf`; `∂ ∇` are reserved; superscripts are powers (`r²` is `r^2`, `x⁻¹` is `x^-1`, one letter too: `2ⁿ` is `2^n`), never part of a name.
