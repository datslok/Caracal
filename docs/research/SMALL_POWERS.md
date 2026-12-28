# Small whole powers of our own, `x³`

Research for the roadmap step "Small whole powers of our own", after [POWERS.md](POWERS.md) §9 found that LLVM's correct `pow` slows the planets. Measured on the laptop, Dec 28 2026; the decision is in [powers.md](../design/powers.md).

## The method

The power is carried with more digits than the answer has and rounded once. Where those digits can't tell which side of the middle between two decimals it lies on, the general power is asked.

- **An `f64`** is carried as two decimals, a value and its rest, together about 106 bits, multiplied by Dekker's exact product, as x86-64-v2 has no fused multiply-add (FMA).
- **An `f32`** is carried in one `f64`, which has 29 bits to spare.
- **How sure it is, worked out by hand:** with u = 2^-53, multiplying two decimals by the base is off by at most 3u² of the power and squaring by 6u², so `x⁸` by 18u² and `x⁻⁶` by about 24u², under 2^-101. It asks within 2^-96. An `f32`'s step is off by u, so 128 of them by 2^-46; it asks within 2^-45.
- **It replaces an earlier idea,** the cube worked out exactly as a whole number of 159 bits (POWERS.md §8); `x⁵` would need 265.

## The first trial, in C++

`x^n` for n = 3 to 8, 12, -2, -3 and -6, against MPFR: 0 of 1,750,000 wrong each, with FMA and without; the general power asked 0 times in a million everyday numbers.

| Time a call | v2, as now | with FMA |
|---|---|---|
| `x*x*x`, not the nearest | 1.0 ns | not tried |
| Our own `x³`, `x⁵`, `x⁸`, `x¹²` | 6.5, 12.1, 11.7, 17.1 ns | 2.7, 3.7, 4.8, 6.6 ns |
| Our own `x⁻³` | 13.4 ns | 5.4 ns |
| `pow(x, 3)`: 23.1.3's, newest | 23.5, 25.6 ns | 21.8, 18.6 ns |
| `powf(x, 3)`: 23.1.3's, newest | 20.5, 14.3 ns | 17.0, 11.3 ns |
| Windows' `pow(x, 3)` | 16.9 ns | |

**The planets, a pair of bodies, in C++ with each cube:** `r*r*r` 4.9 ns, Windows' `pow` 19.3, LLVM 23.1.3's 25.2, the newest 31.0, our own cube 12.3 (8.7 with FMA).

## How far up it stays quicker

One loop for any exponent, as the runtime holds it, without FMA, bases from 0.5 to 10, against the newest `pow` and `powf`:

| ns a call | `f64` ours | `pow` | `f32` ours | `powf` |
|---|---|---|---|---|
| `x³` | 7.0 | 16.5 | 4.2 | 9.9 |
| `x⁵` | 12.5 | 17.8 | 4.6 | 14.6 |
| `x⁷` | 14.8 | 17.4 | 4.1 | 9.7 |
| `x⁸` | 10.0 | 21.6 | 2.8 | 13.6 |
| `x¹²` | 14.9 | 17.3 | 2.8 | 9.8 |
| `x¹⁵` | 23.4 | 17.4 | 3.1 | 9.9 |
| `x⁶⁴` | 23.3 | 21.7 | 4.2 | 18.1 |
| `x⁻³` | 11.5 | 17.6 | 2.6 | 9.7 |
| `x⁻⁷` | 20.1 | 17.4 | 3.1 | 9.8 |
| `x⁻⁸` | 16.6 | 21.9 | 3.0 | 13.4 |

- **An `f64` goes from `x³` to `x⁸` and from `x⁻²` to `x⁻⁶`:** `x⁻⁷` is the first that loses. Past `x⁸` some win and some lose, by how many bits the exponent has.
- **An `f32` goes to 128 either way,** where its room for error ends; it never lost.
- **The same bits** as `pow` and `powf` on 800,000 numbers a power, everyday ones and any bits, but for one bug the trial found: a power too small even for an `f64` lost its sign, 0 for -0.
- **The hardest `f32`s:** of every `f32` from 1 to 2 to every power from 3 to 128 and -3 to -128, 14 are wrong if the one `f64` is simply rounded, `1.5550222…^34` the first (0x1.8e15fp+0). They are a test. An `f64`'s would take far too long to find, so its margin rests on the working above.

## In a built program

A loop adding up powers of a changing `x`, the loop itself 1.3 ns of each:

| ns a round | `x*x*x`, `fastPower(x, 3)` | `x^3` | `x^5` | `x^8` | `x^-3` | `x^3.0`, the general power |
|---|---|---|---|---|---|---|
| `f64` | 1.3 | 7.5 | 11.2 | 11.4 | 12.6 | 18.1 |
| `f32` | 1.3 | 4.0 | 4.2 | 4.3 | 4.0 | 10.5 |

`x^3.0` gives the same answer the slower way: only a whole exponent takes ours.
