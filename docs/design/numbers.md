# Numbers and units

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## Numbers

**A written number takes the type of whatever it meets.** While checking types, `17.5` is just an exact number. It gets a type from the first thing that decides one:

```
dt: f32 = 1 / 120               # the destination is f32
player.y -= 17.5 * dt           # dt is f32, so 17.5 is f32: no 17.5f suffix
g := 9.81                       # nothing decides: f64
count := 3                      # nothing decides: i64
```

- **Pick a type yourself with `->`:** `number := 1.5 -> f32`. The arrow applies to everything on its left; inside a bigger formula use brackets: `(mass -> f64) * speed^2`. Where it binds: [syntax.md](syntax.md).
- **A conversion to the type a value already has is quiet** (the user's choice, Dec 4 2026): with `mass: f64`, `mass -> f64` is `mass`, no warning. **Why:** it never changes an answer, and warnings are kept for what may be wrong; in a function made once per type, `(x -> f64) / 2` works for an `i64` and does nothing for an `f64`, and a line keeps working when a variable changes type. Rust's Clippy warns instead (`unnecessary_cast`) *(from memory)*.
- **Per value only.** There's no file-wide default: a line means the same in every file, so copied code never silently changes precision.
- **Rule (the user's, Dec 3 2026): decimals of written numbers are worked out in the type they meet, step by step, as the program would at run time,** never exactly: `x: f32 = 0.1 * 0.1` is one f32 multiplication, `0.010000001`, as `a: f32 = 0.1` then `a * 0.1` is; `print(0.1 + 0.2)` shows `0.30000000000000004`, as Python does. Only the written numbers themselves are read exactly, each rounded once to its type. **Why:** working a formula out early never changes its answer, so moving a number into a variable or a setting keeps a simulation's results bit for bit, as regression tests, replays and lockstep games need; the precision exact fractions would add (Go, Mojo) is a last digit on a few constants, far below a simulation's time-step and rounding errors ([research](../research/NUMBER_TYPES.md)). Written whole numbers stay exact (below), as that only lets a middle step pass a type's range, never changing an answer that fits.
- **Rule (the user's, Dec 2 2026): a decimal has digits on both sides of its dot; an exponent makes a decimal.** `0.5`, `5.0`, `3e8`, `1.5e-9`; `.5` and `5.` are errors ("write 0.5"). **Why:** a lone dot is easy to miss, and `5.` would clash with method calls (`5.abs()`); `3e8` stays because physics writes constants that way, and like `9.81` it becomes `f64` unless something decides otherwise. Carbon refuses `3e8` too ([lexer research](../research/LEXER.md)); nobody misreads it as whole.
- **Rule (the user's, Dec 2 2026): the rest of number writing follows Python, a little stricter.** Underscores between digits, also after the dot (`1_000_000`, `1.000_001`), never two in a row or at an end; `0x`, `0b`, `0o` in lowercase only, hex digits in either case (`0xFF_FF`); leading zeros (`0123`) an error, since C reads that as octal. No hex decimals (`0x1p-3`) for now; they can come later without breaking anything.
- **A number that doesn't fit is an error:** `b: u8 = 300`.
- **Rule (the user's, Dec 3 2026): written whole numbers are worked out exactly, at any size, while compiling; only the final value must fit its type.** `x: u64 = 18446744073709551615` is fine; `y: i64 = 2^100 // 2^90` is `1024`; `z: i64 = 2^100` is an error. **Why:** a formula whose answer fits never fails on a step along the way, the same rule as for one written number; ready for `const` and a later `u128`; no cost at run time. Go, Swift and Zig do this; Rust stops at 128 bits ([research](../research/NUMBER_TYPES.md)).

  **Rule (the user's, Dec 3 2026): "any size" stops at the setting `wholeNumberBits`, 4096 bits (about 1,200 digits) by default,** a written number or a step past it an error with the help to raise it: `--set wholeNumberBits=8192`. **Why:** `2^1000000000` would otherwise hang the compiler or run it out of memory; no type holds more than 64 bits, so only absurd sizes meet it. Go's compiler has a limit too, 512 bits *(from memory)*.
- **Rule (the user's, Dec 1 2026): a whole-number result that doesn't fit stops the program,** like an index out of range: `x: u8 = 255` then `x += 1` gives "error at run time: 255 + 1 doesn't fit in u8". Code that wants wrapping (hashes, random numbers) says so with `wrap(...)`. Decimals don't overflow; they become `inf`.

  **Why:** wrapping silently, as C, Mojo and Go do, turns a counter or an index into a wrong number with no error, the worst bug in a simulation; checking only in test builds, as Rust does, lets an untested case wrap in release. The check is one rarely taken jump, the compiler drops the ones it can prove unneeded, and physics on decimals pays nothing: measured at 0–9% for most code, up to 40% in a whole-number loop the checks stop vectorizing, which a wrapping form lets back ([research](../research/NUMBER_RULES.md)).
- **Rule (the user's, Dec 3 2026): `wrap(...)` around a formula makes its whole-number sums wrap around** instead of stopping, as an odometer goes from 999999 to 0, maths' "mod 2⁶⁴":

  ```
  state = wrap(state * 6364136223846793005 + 1442695040888963407)   # a random number generator
  ```

  It reaches the text inside its brackets, not the functions called from there, as C#'s `unchecked(...)` does; `wrap` is a built-in name, like `print`. **Why:** one plain word reads like Python and like maths, so a line shows on its face that it wraps, and people and agents can search for it; it costs nothing, since inside it the checks are simply left out, which also lets a tight loop vectorize again. Zig's `*%` and Swift's `&*` are cryptic to Python readers and easy to misread as `%`, one per operator; a wrapping type, as Rust's `Wrapping<u64>`, hides it from the line ([research](../research/NUMBER_RULES.md)).
- **Rule (the user's, Dec 3 2026): `->` to a whole type that can't hold the value stops the program,** as an overflowing sum does: with `big := 300`, `big -> u8` gives "error at run time: 300 doesn't fit in u8". `wrap(big -> u8)` keeps the low bits, 44, as a hash wants; `clamp(big, 0, 255) -> u8` gives 255, as colours and audio want. A written `300 -> u8` is an error while compiling. **Why:** one rule, "a whole number that doesn't fit stops the program", covers sums and conversions alike, at the same cost, one rarely taken jump. Clamping by default hides a score of 300 becoming 255; Rust's and Go's silent low bits are `wrap` without the safety. Swift, Zig and Julia stop ([research](../research/NUMBER_RULES.md)).
- **Rule (the user's, Dec 3 2026): `->` from a whole number to a decimal gives the nearest decimal,** without a word, as every language studied does: `16_777_217 -> f32` is `16_777_216.0` (an f32 keeps about 7 digits), while `-> f64` is exact up to 2⁵³, about 9·10¹⁵. **Why:** only the last digits go, never the size (even the largest i64 is far inside f32's range), and decimals round on every sum anyway, `1 / 3` too; so whole numbers stop when they don't fit and decimals round, one clean line. Stopping would treat a normal rounding as a bug and cost a check on every conversion; allowing only always-exact conversions, as Rust and Zig do, would put an extra word on `i64 -> f64`, a simulation's commonest conversion ([research](../research/NUMBER_RULES.md)).
- **Typed values never change type on their own:** an `f32` times an `f64` is an error until one is converted. This is how a stray `double` sneaks into C++ `float` code. Comparisons are the exception ([comparisons.md](comparisons.md)): their answer is only true or false.
- **Rule (the user's, Dec 3 2026): `-x` on an unsigned whole number (`u8` to `u64`) is an error while compiling,** as in Rust and Swift: with `lives: u8 = 3`, `-lives` says "a u8 can't be negative; convert first: `-(lives -> i64)`". `0 - lives` is still allowed, and stops the program like any sum that doesn't fit. **Why:** the answer fits only when `x` is 0, so `-x` there is a mistake in the code, not in the data, and the compiler can see it before the program runs ([research](../research/NUMBER_TYPES.md)).
- **Comparisons between numbers of different types,** and against written numbers: [comparisons.md](comparisons.md).
- **`/` is always real division,** `//` rounds down. So `1 / 120` stays exactly a hundred-and-twentieth (in Go it's 0). Kept after the research (the user's choice, Dec 1 2026): Mojo made `1 / 2` between integers `0` for speed and generic code, and its Python users complained ([Mojo](../research/COMPARE_MOJO_CODON.md)).
- **Rule (the user's, Dec 2 2026): `%` is the remainder, as in Python,** with `%=`: `angle % 360`, `frame % 60`. It goes with `//`, so `-7 % 3` is `2` and `(a // b) * b + a % b == a` always holds. **Why:** wrapping around is everyday in games and simulations, and most Python code uses it. The bit operators (`& | ~ << >>`) wait for their own decision: `^` is already a power.
- **Rule (the user's, Dec 3 2026): a whole number to a whole power stays whole, so a negative power of a whole number is an error;** a decimal takes any power:

  | Base | Power | Result |
  |---|---|---|
  | decimal | any whole number | a decimal: `2.0^-1` is `0.5`, `x⁻¹` for a decimal `x` |
  | decimal | a decimal | a decimal: `x^0.5` is `√x` |
  | whole | 0 or more | whole: `2^10` is `1024`, stopping if it overflows |
  | whole | negative | an error: `y := 10^-3` while compiling, "write 1e-3 or 10.0^-3"; `n^k` with `k` negative at run time |

  A written number still takes the type it meets: with `x: f64 = 2`, `x^-1` is `0.5`; `t * 10^-3` with a decimal `t` is `0.001 * t`. **Why:** a value's type is fixed while compiling, so Python's way, a float only when the power turns out negative, can't be had; this gives one meaning however it is written (Julia's `2^-1` is `0.5` but `2^k` with `k = -1` an error, the "same sum, different answer" refused for dividing by zero), whole powers such as `n^2` stay exact for counting, and a decimal is one `.0` away, as the message says. Always giving a decimal, as `/` does, would make `n^2` inexact above 2⁵³; Fortran's `2^-1` of `0` is silently wrong. Nim and Zig refuse too ([research](../research/NUMBER_RULES.md)).
- **Rule (the user's, Dec 4 2026): a decimal power is correctly rounded,** the one nearest `f64` or `f32` to the true value, the same bits on every machine: `1.1^2.5` is the nearest `f64` to 1.26906…. LLVM libc's `pow` and `powf` compute it for now, as headers under our own name (`caracalPower`), so LLVM neither rewrites it nor folds it with the compiling machine's C library; our own replaces it later, swapped in once it matches LLVM's bit for bit and is as fast (ROADMAP.md, "Later"). **Why:** only one right answer exists, so rule 9 holds by nature and the exact shortcuts stay equal (`x^2` is `x*x`, `x^0.5` is `sqrt`); measured, it costs about 1.4× the Windows `pow` per true decimal power (14 ns against 9–10), and `powf` is faster on CPUs with FMA, while Windows' gave a different last digit in 0.5% of cases ([research](../research/POWERS.md)). Correct rounding is also what lets ours replace LLVM's without changing any program's output. Our own routine within half an ULP, Julia's way, and writing our own correctly rounded one first were weighed.
- **Rule (the user's, Dec 4 2026): a decimal to a written whole power is correctly rounded too, never quietly multiplied;** speed is asked for by name, with a function for whole powers by repeated squaring (`fastPower(x, 3)`, its name decided with the maths functions):

  ```
  a := x^3                 # the nearest f64 to x³; the same as x^3.0 and x³
  b := fastPower(x, 3)     # x*x*x, about 14 times faster, may be one last digit off
  ```

  Only exact shortcuts are taken quietly: `x^2` is `x*x`, `x^-1` is `1/x`, `x^0.5` is `sqrt`, each one rounding, so equal to the correctly rounded power. **Why:** one rule however the power is written; Julia's `x^3` as `x*x*x` missed the nearest cube in 26% of cases measured, so `x^3` and `x^3.0` would differ. The fast function squares (`x⁸` is `((x²)²)²`, 3 roundings, not 7), faster and closer than multiplying one by one; its order is fixed, so its answer is the same on every machine. No fast decimal power: LLVM's quicker settings measured no faster ([research](../research/POWERS.md)).
- **Rule (the user's, Dec 4 2026): the exponent may be any whole type, and the answer has the base's type;** a decimal exponent has a decimal base's type, as `f32 * f64` is an error: with `n: u8 = 3` and `k: i64 = 4`, `n^k` is the `u8` 81; with `x: f32`, `x^k` and `x^2.5` are `f32`; `x^y` with `y: f64` is an error, "write `(x -> f64)^y`". **Why:** the exponent says how many times, so its type shouldn't matter and widens to 64 bits for free; a decimal exponent changes the answer's digits, the hidden choice `*` refuses. Rust's one exponent type (`u32`) would ask for `n^(k -> u32)` for nothing (Julia and Mojo take any whole type, [research](../research/POWERS.md)).
- **Rule (the user's, Dec 2 2026): dividing by a whole zero stops the program; dividing by a decimal zero follows IEEE.** `n := 0` then `5 / n`, `0 / n`, `5 // n` or `5 % n` gives "division by zero"; `z := 0.0` then `5.0 / z` is `inf`, `-5.0 / z` is `-inf`, `0.0 / z` is `nan`. It follows that `5.0 // z` is `floor(5.0 / z)`, so `inf`, and `5.0 % z` is `nan`, as in numpy *(from memory)*.

  **Why:** a whole `0` is exactly zero, so there's no limit to take and the answer is undefined; an exact zero divisor is almost surely a mistake, caught on its own line, as `//` and `%` must be anyway. A decimal `0.0` may be a number too small to store (`1e-200 * 1e-200`), so `inf`, "too big to store", is the honest answer, and decimal maths pays no check. `nan` for whole numbers was weighed: it would spread silently, far from the mistake.
- **A decimal divided by a written `0.0` gives `inf` or `nan` with a warning** (the user's choice, Dec 2 2026): `1.0 / 0.0` warns "dividing by a written 0.0 gives inf; write `inf` if you mean it", `0.0 / 0.0` points to `nan`. Only a zero typed in place warns, never a variable or a `const`. **Why:** the rule keeps no exception, the same sum giving the same answer however it is written, while the likely slip is still seen. An error, as Go gives, would make `1.0 / 0.0` and `1.0 / z` differ.
- **The smallest i64 `% -1` is 0** (the user's choice, Dec 2 2026), as in Python and Julia, while `// -1` on it overflows: the true quotient doesn't fit, the remainder does. **Why:** an error means the answer doesn't fit. Rust panics on both, as the processor's division faults on the pair either way; Caracal checks first and gives 0 ([research](../research/LOWERING.md)).
- **Rule (the user's): `->` never turns a decimal into a whole number; you say how,** with `floor`, `round` or `trunc`, which return whole numbers directly, as in Python 3:

  ```
  2.7 -> i64            # error: say floor, round or trunc
  floor(-0.5)           # -1
  round(2.7)            # 3
  trunc(2.7)            # 2
  ```

  **Why:** cutting the decimals, as C, C++ and Rust do, silently puts a point at `x = -0.5` in grid cell 0 instead of -1, a classic bug with negative coordinates; one word says exactly what's meant.

### Printing a decimal

- **`print` shows the shortest digits that read back to the same number,** as every language studied does: `0.1`, and `0.1 + 0.2` as `0.30000000000000004` ([research](../research/PRINT_DECIMALS.md)).
- **Rule (the user's, Dec 3 2026): an `f32` prints like any decimal,** its own shortest digits and no type mark: `x: f32 = 0.1` then `print(x)` shows `0.1`, as in Rust, Swift and Java, not Julia's `0.1f0` or C's `0.100000001`. **Why:** tables, files and other programs want plain numbers; whole types print without a mark too (an `i8` 5 shows `5`); and it reads back, as a written number takes the type it meets. Seeing types belongs in a debugging view, if one comes.
- **Rule (the user's, Dec 3 2026): an `f32` switches to an exponent from 10⁸ up,** 8 digits before the point, where the `f64`'s limit is 16; below 0.0001 for both: `16777216.0` in full, `123456789.0` prints `1.2345679e8`. **Why:** the `f64` rule's own reason at an `f32`'s size: every whole number it stores exactly (to 2²⁴ = 16777216) prints in full, and no zeros pose as digits it doesn't hold. The cost: `1e9` prints `1000000000.0` as an `f64`, `1e9` as an `f32`.
- **Rule (the user's, Dec 2 2026): a whole decimal keeps its `.0`,** as in Python, Julia and Swift: `print(6 / 2)` shows `3.0`, `print(6 // 2)` shows `3`. **Why:** the output shows the type, so a sum that went decimal is easy to spot, and what is printed reads back as the same value (`3` typed in would be whole). Tables that want no decimals will get a format option.
- **Rule (the user's, Dec 2 2026): exponent form starts below 0.0001 and from 10¹⁶ up,** Python's limits: `1234567.0` and `1e15` print in full, `1e16` and `0.00001` with an exponent, and an easy way to choose otherwise (its spelling waits for formatting). **Why:** every whole decimal stored exactly (up to about 9·10¹⁵) prints in full, so counts and scores never flip form; only real extremes switch. Go's and Julia's switch at a million was weighed: everyday game numbers would mix forms in one column.
- **Rule (the user's, Dec 2 2026): the exponent is written short,** `1e16`, `1e-5`, `6.674e-11`, as Caracal's own numbers are written, not C's `1e+16` and `1e-05`. No `.0` before the `e`: an exponent already makes a decimal.
- **Rule (the user's, Dec 2 2026): infinity and not-a-number print as `inf`, `-inf` and `nan`,** as in Python and Swift; negative zero as `-0.0`. **Why:** `inf` is already Caracal's name for `∞`, so what is printed reads back, with `nan` a name the same way; Python, spreadsheets and CSV readers understand it. Printing `∞` was weighed: other programs and some terminals can't read it.

**Why `->`:** it's the same arrow as a function's return type and maths' f: A → B. **Rule (the user's): `->` always means "becomes this type".**

## Units of measure

**Units are built into the language, and optional** (the user's choice). The compiler checks them; the program never pays for them, since they vanish once checked.

```
length := 2.0 m
time := 0.5 s
speed := length / time      # the compiler knows: m/s
oops := length + time       # error: can't add metres and seconds
count := 3                  # a plain number, no unit needed
```

- **Optional:** a number without a unit is a plain number, as always. Quick scripts never have to mention units; a simulation can use them wherever a mix-up would hurt.
- **Built in, not a library:** short to write (`2.0 m`, not `Meters(2.0)`) and with clear error messages, as F# does.
- **Built later:** decided now, implemented in a later phase (`ROADMAP.md`).
- **Rule (the user's): a unit is written after a number, with a space,** as a physics book does: `2.0 m`, `9.81 m/s^2`. A unit counts as one only straight after a written number, so a variable called `m` (mass) or `s` still works. Not `2.0[m]` (`[ ]` looks things up), not F#'s `2.0<m>` (`< >` compare), not `2.0 * m` (it would take the names `m` and `s` from every program).
- **Rule (the user's): a written number takes the unit it meets; a plain variable doesn't,** the same idea as a written number taking the type it meets ([Numbers](#numbers)). With `length := 2.0 m` and `count := 3`: `length + 1` is `length + 1 m`, `length > 0` works, `length + count` is an error. Multiplying by a plain number is always fine (`2 * length` is metres). **Why:** units stay optional in practice, and the dangerous case, a whole plain value from code without units, is still caught.
- **Rule (the user's): `->` gives a plain value a unit and converts between units,** keeping "`->` always means becomes this type": `height := raw -> m`, `(90 km/h) -> m/s` is `25 m/s`, and `time -> m` is an error, since seconds can't become metres.

**Why:** a units mix-up is a classic, costly simulation bug (the Mars Climate Orbiter was lost in 1999 when one team's pound-force seconds were read as newton-seconds), and units make code read like a physics book.

**Still open, for when units are built:** declaring new units, writing a unit in a parameter's type, and angles (radians).
