# Maths functions

Part of [Caracal's design](../DESIGN.md): `sqrt`, `sin`, `cos`, `floor`, `round`, `trunc`, `clamp` and the fast whole power. That `floor`, `round` and `trunc` give whole numbers, and `->` never does: [numbers.md](numbers.md); `√` for `sqrt`: [names.md](names.md); `^`: [powers.md](powers.md). Research: [MATHS_FUNCTIONS.md](../research/MATHS_FUNCTIONS.md).

## Decimals to whole numbers

- **`round` breaks a tie toward the even neighbour** (the user's choice, Dec 6 2026): `round(0.5)` is 0, `round(1.5)` and `round(2.5)` are 2, `round(-2.5)` is -2. **Why:** no bias, halves going up as often as down, so sums of rounded values don't drift; IEEE 754's default, and Python's, numpy's and Julia's, so a Python habit gives the right answer. Away from zero (Rust, C) is school's way but biased; both are one instruction.
- **A decimal variable made whole is an `i64`; a whole number comes back as it is, its type kept; a written decimal gives a written whole number,** exact, taking the type it meets as any written number does (`tiny: u8 = round(2.5)` is 2). These follow from the rules for written numbers ([numbers.md](numbers.md)) and Python's `floor(5)` being 5.
- **`floor`, `round` and `trunc` of a decimal that doesn't fit stop the program,** as `->` does (the user's choice, Dec 6 2026): `floor(1e30)` and `round(nan)` give "error at run time: 1e30 doesn't fit in i64"; a written one is an error while compiling. **Why:** the rule every whole number already keeps, a sum's overflow and `300 -> u8` alike; Rust's saturating, `nan` becoming 0, hides the bug behind a believable answer, and `clamp` asks for the edges by name.

## Square roots

- **`sqrt` of a negative decimal is `nan`; a written one warns** (the user's choice, Dec 6 2026), as `1.0 / 0.0` does:

  ```
  sqrt(-4.0)              # nan, with a warning: it's written
  sqrt(d)                 # nan when d < 0, the program carrying on
  sqrt(complex(-4.0))     # 2i, once complex numbers exist (spelling decided in phase 4)
  ```

  **Why:** decimals follow IEEE everywhere in Caracal, `0.0 / z` being `nan`, so no decimal operation stops; whole arrays keep working with one `nan` where one value was bad; `floor(nan)` and printing still show it. Python and Julia stop the program, a check on every call.
- **One `sqrt` for every kind of number: the type going in decides** (the user's choice, Dec 6 2026). A decimal gives a decimal, a complex number a complex one; the imaginary root is asked for by turning the number complex. **Why:** a type is known while compiling, a value's sign isn't, so `sqrt` can't give a decimal sometimes and a complex number other times; always complex would make every length and distance complex, twice the memory and slower. Two names, Python's `math.sqrt` and `cmath.sqrt`, would double every function with complex answers (`log`, `asin`, `^`); one name per maths idea is how maths writes it, and Julia's way.

## Sines and cosines

- **`sin` and `cos` are correctly rounded,** the nearest `f64` or `f32` to the true value, the same bits on every machine (the user's choice, Dec 6 2026), as `^` is ([powers.md](powers.md)): LLVM libc's, as headers under our own name. **Why:** any two correct implementations agree, so a later `sin` of Caracal's own prints the same numbers; measured, 15 ns a call where Windows' takes 9 and misses the nearest in 3% of cases, 6 ns with FMA, faster than Windows'; `f32`'s faster than Windows' either way. Skipping the accurate pass gains only 10% and misses a few. A fast one by name, as `fastPower`, may follow if ever needed.

## Keeping a number inside limits

- **`clamp` takes a number and an interval** (the user's choice, Dec 6 2026): `clamp(x, 0 .. 255)` gives 255 for 300, 0 for -5, 100 for 100; `clamp(p, screen)` with `screen := 0.0 .. 800.0` kept. **Why:** the limits read as Caracal writes "from 0 to 255" everywhere, as maths writes x ∈ [0, 255]; one value, they can be kept and passed, and can't be swapped, where `clamp(0, x, 255)` reads as well as `clamp(x, 0, 255)`. Three numbers (C++, GLSL, Julia, Odin, Rust) is the usual habit: `clamp(x, 0, 255)` gets a sure fix, "write `0 .. 255`". Kotlin's `coerceIn(0..255)` and Swift's `clamped(to:)` take a range alike.
- **`clamp` to an empty interval stops the program** (the user's choice, Dec 6 2026): with `low := 10` and `high := 3`, `clamp(x, low .. high)` gives "error at run time: can't clamp to an empty interval, 10 .. 3"; a written `255 .. 0` is already warned empty. **Why:** limits the wrong way round are a bug, told where it happens, as Rust and Kotlin do; numpy's answer, the high end in silence, is an arbitrary rule; C++ leaves it undefined. A `nan` going in comes out `nan`, as every decimal operation follows IEEE.
- **A left-out end gives the nearest number of the type inside** (the user's choice, Dec 6 2026), whole or decimal alike: `clamp(300, 0 ..< 256)` is 255, `clamp(900.0, 0.0 ..< 800.0)` is 799.9999999999999, the last f64 below 800, and `clamp(-5.0, 0.0 <.. 1.0)` is 5e-324. **Why:** one rule for every number type, agreeing with `in`, so `x in screen` and `clamp(x, screen)` never disagree and `floor(clamp(x, 0.0 ..< 800.0))` is always a pixel of an 800-wide screen; it never stops. Refusing a decimal open end was weighed: it catches a `..<` typed from habit, but makes an interval `in` takes stop `clamp`.
- **The number and the interval's ends have one type, as a sum's two sides do,** following the rules for sums and intervals ([numbers.md](numbers.md), [intervals.md](intervals.md)): with `byte: u8`, `clamp(byte, 0 .. 100)` is a u8 and `0 .. 300` an error, 300 not fitting; a whole number meeting decimal ends becomes an f64; an f32 with an `Interval[f64]` is an error offering `->`. All written, the answer is a written number worked out while compiling, whole numbers clamped as whole numbers: `clamp(300, 0 ..< 256)` is 255 even where it meets an f64; one surely empty is an error there.

## The fast whole power

- **`fastPower(x, 3)`,** multiplying by repeated squaring, may be a few last digits off, more for big powers, where `x^3` is the nearest: its name and why in [powers.md](powers.md) (the user's choice, Dec 6 2026).
- **Rule (the user's, Dec 8 2026): `fastPower` is `^`, except that decimals may be a few last digits off.** It gives the type `^` gives: with `n := 3`, `fastPower(n, 3)` is the whole number 27, the same as `n^3`. **Why:** swapping one for the other changes only speed and last digits, and `quartic(x) := fastPower(x, 4)` takes 2 and 2.0 alike; the price is a name promising speed that `n^3`, squaring already, has too. Weighed: 27.0, as `sqrt(9)` is 3.0, which quietly changes the type and loses big answers' exactness; an error saying to write `n^3`, which makes `quartic(2)` fail. The power is a whole number; a decimal one is an error naming `^`.
- **A negative power is 1 over the positive one** (the user's choice, Dec 8 2026): `fastPower(x, -3)` is `1 / fastPower(x, 3)`, always. The one exception to "a few last digits": where the positive power is past the type's largest number, the answer is 0.0, so `fastPower(10.0, -310)` is 0.0 where `10.0^-310` is 1e-310; that is answers below about 6e-309 (`f64`) or 3e-39 (`f32`). **Why:** one simple rule, nothing extra to run, at the very bottom of what a decimal holds. Starting again from `1/x` when the power overflows was weighed: it saves those answers for a check on every negative power and breaks the rule.

## Built in

- **The everyday maths functions are built in, no import** (the user's choice, Dec 6 2026): `sqrt`, `sin`, `cos`, `floor`, `round`, `trunc`, `clamp`, `fastPower` and their like, as `print` is. **Why:** a formula should just work, as `+` does; `√(x)` is built in already, so `sqrt(x)` must be; Python's `from math import sqrt` is boilerplate atop nearly every scientific script. Rare maths (`erf`, Bessel functions) may live in a module later. A function of one's own by the same name, and whether it warns, is settled with phase 5's modules.
