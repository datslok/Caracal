# What the checks cost, and how to pay less

Research for phase 4's step on overflow and index checks (ROADMAP.md), Dec 28 2026, on the laptop. Nothing here is built.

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

## Overflow checks

- **They do stop LLVM working on several numbers at once:** adding up 1000 whole numbers takes 0.22 ns each with the check and 0.06 to 0.12 without.
- **None of our benchmark's loops lose by it,** only Fibonacci's calls. `wrap(...)` leaves the check out where that is meant ([wrapping.md](../design/wrapping.md)).

## How others do it

- **C++ makes the promise by type** (strict aliasing), as LLVM's TBAA metadata. Break it and "the behavior is undefined" ([LangRef](https://llvm.org/docs/LangRef.html#tbaa-metadata)), so it must hold for every line Caracal allows. Marks with different roots "have an unknown aliasing relationship" (same), so the runtime's own code, compiled by Clang, isn't drawn in.
- **Julia** has marks of its own for an array's address and for its size, `jtbaa_arrayptr` and `jtbaa_arraysize` ([codegen.cpp](https://github.com/JuliaLang/julia/blob/master/src/codegen.cpp)).
- **Rust** has no TBAA, by its forum ([internals](https://internals.rust-lang.org/t/tbaa-absence-causes-licm-optimization-failures/21154)); it promises by borrow, `noalias` ([PR 82834](https://github.com/rust-lang/rust/pull/82834)). That is another step of ours on the roadmap.
- **Swift** has a pass of its own: "Remove redundant checks in basic blocks and hoist redundant checks out of loops" ([BoundsCheckOpts.cpp](https://github.com/swiftlang/swift/blob/main/lib/SILOptimizer/LoopTransforms/BoundsCheckOpts.cpp)).
- **LLVM's own passes:** `-O2` in 23.1.3 runs constraint elimination, but not IRCE, the pass that splits a loop so its middle needs no checks (`opt -print-pipeline-passes`). Put in by hand, it saw one of the drum loop's checks and left the rest.

## Not known yet

- Whether Caracal itself gains as the small copy does: only the copy was tried.
- How much compile time the marks and the second copy cost.
