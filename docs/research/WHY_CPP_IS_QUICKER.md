# Where C++ is quicker, and why

Four rows of [the benchmark](../architecture/benchmark.md) lost to C++ when this was tested; the drum has been level since Dec 29 2026. Each reason was tested by taking it away, on the laptop, Dec 28 2026, best of 7 rounds. Caracal's checks were left out by a trial compiler, never committed.

## The planets: the correctly rounded cube

With `fastPower` in its place Caracal is level with C++: 4.9 ns a pair, not 14 ([SMALL_POWERS.md](SMALL_POWERS.md)).

## The sine: FMA, then the rest

As it was before Caracal's sine used FMA, built since ([MATHS_FUNCTIONS.md](MATHS_FUNCTIONS.md) §8).

One strip takes Caracal 24.9 ns, the same exact sine built with FMA 13.7, C++ with Windows' `sin` 7.6 ([MATHS_FUNCTIONS.md](MATHS_FUNCTIONS.md) §8). FMA is about two thirds of the gap: with it built, the benchmark has 9.6 ns against 5.2. Whether the last 6 ns are the price of correct rounding or of a less tuned `sin` wasn't tested.

## Fibonacci: overflow checks, and GCC's copies

| ns a call | As it is | With overflow checks |
|---|---|---|
| Caracal | 0.58, checks left out | 1.05 |
| Clang | 0.69 | 1.28 |
| GCC | 0.41 | 0.48 |
| GCC with `-fno-inline` | 0.84 | 1.16 |

- **Against Clang the checks are the whole gap:** without them Caracal is quicker, and with them Clang is slower.
- **GCC copies `fib` into itself,** several calls deep, so it makes fewer real calls. Told not to, it's no quicker than the others.

## The drum: index checks, and rows looked up again at every point

As it was before the promise below was built, the same day, and one test in front of the loop, the day after. With both it takes 0.7 to 0.8 ns a point, as Clang does ([CHECKS_COST.md](CHECKS_COST.md)).

| ns a point | The whole drum | The steps alone, no sines |
|---|---|---|
| Caracal | 2.0 | 1.78 |
| Caracal, no index checks | 1.4 to 1.5 | 1.35 |
| Caracal, no overflow checks | 2.06 | not tried |
| Caracal, neither | 1.55 | 1.33 |
| Clang | 0.76 to 0.80 | 0.71 |
| Clang, not vectorised | 1.13 | 1.08 |
| Clang, `-fno-strict-aliasing` | 1.55 | not tried |
| Clang, its library's index checks | 1.8 to 1.9 | 1.99 |
| Clang, both | 2.05 | not tried |
| GCC | 1.07 to 1.12 | 1.02 |
| GCC, `-fno-strict-aliasing` | 1.55 | not tried |

- **Index checks alone aren't enough to explain it,** as was thought: without them Caracal still takes nearly twice Clang's time.
- **The rest is reading again where each row lies.** The machine code loads every row's address, and its length with the checks on, for each point. The loop writes decimals, and as far as LLVM knows, one could land on a list's own address and change it.
- **C++ promises its compiler that it can't:** writing a `double` never changes a pointer (strict aliasing). LLVM's form of the promise is TBAA metadata ([LangRef](https://llvm.org/docs/LangRef.html#tbaa-metadata)). Caracal made none. Take it from Clang and it falls to 1.55, beside Caracal without index checks; take it and add the checks, and it is at 2.05, beside Caracal as it is.
- **It also keeps LLVM from working on two points at once,** which is most of Clang's lead over GCC here.
- **Caracal could make the same promise:** no line of Caracal can write a decimal over a list's own address. By Clang's times it would gain about a tenth with the index checks in, and half without them, so the two belong together: lengths that LLVM knows don't change are what lets it move a check out of a loop. Built since ([number-promise.md](../architecture/number-promise.md)), with the checks in: 9 to 17%.
- **Overflow checks cost nothing here.** The drum's sines, right to the last digit, are about 0.2 ns of the 2.0.

## The other way round: the bouncing balls

Each ball makes a list of its heights, the drop itself the first. The balls fall from 10 m up to 15 m, and one from about 12.6 m or higher bounces once more. Counted over all five million:

| Heights | Balls | Caracal asks for memory | C++ asks |
|---|---|---|---|
| 16 | 2,621,774 | 2 times: room for 8, 16 | 5 times: 1, 2, 4, 8, 16 |
| 17 | 2,378,226 | 3 times: and 32 | 6 times: and 32 |

| ns a ball | Clang | GCC |
|---|---|---|
| C++ as it is | 185 | 189 |
| C++ given room for 16 at the start | 59 | 60 |
| C++ given room for 17 | 45 | 45 |

Caracal takes 73. **The win is fewer blocks, not a quicker loop:** given room for the whole list, C++ is 1.6 times quicker. What Caracal would take with `reserve` wasn't timed.
