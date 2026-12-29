# What the checks cost, and how to pay less

Research for phase 4's step on overflow and index checks (ROADMAP.md), Dec 28 2026, on the laptop. The promise is built ([number-promise.md](../architecture/number-promise.md)), and so is the test in front of a loop ([checks-ahead.md](../architecture/checks-ahead.md)).

## Every row of the benchmark, checks left out

A trial compiler, never committed, left out index checks, overflow checks or both. Best of 7 rounds, ns a piece of work ([the benchmark](../architecture/benchmark.md)).

| Row | As it is | No index checks | No overflow checks | Neither |
|---|---|---|---|---|
| Particle box | 1.51 | 1.53 | 1.65 | 1.69 |
| A ball thrown | 0.73 | 0.75 | 1.22 | 1.20 |
| A drum | 1.82 | **1.35** | 1.77 | 1.39 |
| Two slits | 52.2 | 51.7 | 52.4 | 51.9 |
| Planets | 12.5 | 12.5 | 12.6 | 12.7 |
| Planets, with `fastPower` | 4.51 | 4.50 | 4.48 | 4.49 |
| A circle's area | 2.06 | 2.05 | 2.03 | 2.07 |
| The area under a sine | 17.8 | 17.3 | 17.9 | 17.4 |
| Bouncing balls | 77.7 | 76.4 | 76.4 | 76.6 |
| Fibonacci | 1.14 | 1.14 | **0.64** | 0.63 |

- **Two rows pay:** the drum for its index checks, a quarter of its time, and Fibonacci for its overflow checks, nearly half. The others are within the noise, which is about a tenth.
- **The thrown ball is slower without overflow checks,** in both of two runs. Why wasn't looked at.

## The drum's loop, in a small copy

The drum's inner step written in C++ as Caracal lowers it: a list is its elements' address, length and room, and every index is checked. Same answers from each, best of 25 rounds.

| | ns a point | Two points at once |
|---|---|---|
| As Caracal does it now | 1.60 | no |
| No checks | 1.06 | no |
| The promise | 1.19 | no |
| The promise, `-O3` | 1.20 | no |
| The promise, LLVM's own splitter (IRCE) | 1.08 | no |
| One test in front, no promise | 1.08 | no |
| **The promise and one test in front** | **0.55** | yes |
| The promise, no checks at all | 0.60 | yes |

- **The promise:** writing a number never changes a list's address or length. LLVM then reads each row's address and length once, before the loop, not at every point.
- **One test in front:** before the loop, ask whether every index in it will fit. If so an unchecked copy runs, else the checked one, so an error stops at the same place with the same message.
- **Each alone gains a quarter to a third; both together, almost three times.** With both, the checks cost nothing that shows.
- **The cost of the test in front** is a second copy of the loop: the machine code of the whole small file went from 390 to 902 bytes. It grows with the innermost loops that index lists, not with the program.

## The promise in Caracal itself

Built the same day (`number-promise`) and timed against the compiler before it, best of 7 rounds, five runs of the drum:

| | ns a point, each run |
|---|---|
| Before | 1.83, 1.82, 1.96, 2.06, 2.04 |
| With the promise | 1.52, 1.65, 1.69, 1.72, 1.73 |

- **9 to 17% quicker, where the copy gained a quarter.** Counted in the machine code of the program timed, a point took 8 reads of rows' addresses and lengths and 5 index checks, and now takes 5 and 3.
- **What is left waits behind the checks.** An index check may stop the program before a later row is read, so LLVM may not read that row's address ahead of the loop unless it knows the memory is there. The test in front of the loop takes those checks away. The copy's rows were C++ references, which may be what told LLVM so there; not looked at.
- **Tested by leaving the checks out,** with the promise in: 0.82 ns a point against 1.73 in the same run, two points at once, and no row looked up inside the loop. Before the promise, leaving them out gave 1.35. So that is about what the test in front of the loop can win here, beside Clang's 0.76 to 0.80 ([WHY_CPP_IS_QUICKER.md](WHY_CPP_IS_QUICKER.md)).
- **Every other row of the benchmark is as it was,** within 2%.
- **Compile time didn't change** by more than the noise: `membrane.car` took LLVM 51.2 and 54.1 ms before, 52.3 and 51.8 after (`compile_speed`, two runs each, best of 10 builds).

## Overflow checks

- **They do stop LLVM working on several numbers at once:** adding up 1000 whole numbers takes 0.22 ns each with the check and 0.06 to 0.12 without.
- **None of our benchmark's loops lose by it,** only Fibonacci's calls. `wrap(...)` leaves the check out where that is meant ([wrapping.md](../design/wrapping.md)).

## How others do it

- **C++ makes the promise by type** (strict aliasing), as LLVM's TBAA metadata. Break it and "the behavior is undefined" ([LangRef](https://llvm.org/docs/LangRef.html#tbaa-metadata)), so it must hold for every line Caracal allows. Marks with different roots "have an unknown aliasing relationship" (same), so the runtime's own code, compiled by Clang, isn't drawn in.
- **Julia** has marks of its own for an array's address and for its size, `jtbaa_arrayptr` and `jtbaa_arraysize` ([codegen.cpp](https://github.com/JuliaLang/julia/blob/master/src/codegen.cpp)).
- **Rust** has no TBAA, by its forum ([internals](https://internals.rust-lang.org/t/tbaa-absence-causes-licm-optimization-failures/21154)); it promises by borrow, `noalias` ([PR 82834](https://github.com/rust-lang/rust/pull/82834)). That is another step of ours on the roadmap.
- **Swift** has a pass of its own: "Remove redundant checks in basic blocks and hoist redundant checks out of loops" ([BoundsCheckOpts.cpp](https://github.com/swiftlang/swift/blob/main/lib/SILOptimizer/LoopTransforms/BoundsCheckOpts.cpp)).
- **LLVM's own passes:** `-O2` in 23.1.3 runs constraint elimination, but not IRCE, the pass that splits a loop so its middle needs no checks (`opt -print-pipeline-passes`). Put in by hand, it saw one of the drum loop's checks and left the rest.

## The test in front of a loop, tried in Caracal itself

A trial compiler, never committed, with a pass of our own run after LLVM has inlined and simplified, before its vectoriser. The same compiler with the pass off beside it, best of 7 rounds.

| | Without | With |
|---|---|---|
| A drum | 1.60 ns a point | **0.77** (Clang: 0.76 to 0.80) |
| `v[j][i]` from four neighbours `u[j - 1][i]` | 290 ms | 88 ms |
| Matrices multiplied, `c[i][j] += a[i][k] * b[k][j]` | 294 ms | 70 ms |
| The benchmark's other nine rows | | the same, within 2% |

- **LLVM alone already manages** the plainest loops, `a[i] = a[i] + b[i]` over a list whose length it knows: nothing gained, nothing lost, lists of 3 included.
- **Errors stayed the same:** a list too short, a start below 0 and one short row in the middle stopped with the same message and the same lines printed before it.
- **Size:** the drum's program grew by 1.5 KB of 59, the two slits' by 1 KB, the other rows' not at all.
- **Compile time:** LLVM's part grew most for the two slits, 109 to 122 ms, and the drum, 61 to 70 ms; most examples stayed within the noise. The trial works out everything about a function again after each loop it copies, so this is an upper end.
- **How a test is made:** the first and last index against the length, as an index moves evenly in between. A row's length may be read ahead only once the checks before it have passed, so the tests are asked one after another.
- **A trap in timing it:** `cache.use=false` still hands back the first program built from a source by the same compiler, so a trial's off and on need a source file each.

**Built and timed again, Dec 29 2026,** the benchmark run twice: the drum took 0.71 and 0.79 ns a point, Clang 0.94 times that in both. No other row changed by more than a tenth from the README's table of the day before.

**How others do it:** Java's HotSpot tests the first and last index before the loop too, but if one fails it goes on in its interpreter; that is what makes it legal there: "range checks deoptimize rather than throw" ([Red Hat](https://developers.redhat.com/articles/2022/03/16/range-check-elimination-loops-openjdks-hotspot-jvm)). Caracal has no interpreter to fall back on, so the checked copy of the loop takes its place. LLVM's IRCE "splits a loop's iteration space into three disjoint ranges" ([source](https://llvm.org/doxygen/InductiveRangeCheckElimination_8cpp_source.html)), up to three copies.
