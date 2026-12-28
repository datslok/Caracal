# The benchmark

Covers: `tools/benchmark.py`, `tools/test_benchmark.py`, `benchmarks/`

`python -I tools/run.py --name Benchmark -- python -I tools/benchmark.py [--build release|debug] [--rounds N]` times examples in Caracal, C++ (Clang and GCC), plain Python and, where it suits them, numpy, and prints a table with a row for each ([what was decided](../design/benchmark.md)). So far the particle box, the thrown ball and the drum. Run it with the machine idle.

- **An example is one row of data** (`EXAMPLES`): what one piece of its work is, how many pieces a size does, and the sizes to check and to time. Its programs in `benchmarks/` share a name: the drum's are `membrane.cpp`, `membrane.py` and `membrane_numpy.py`.
- **A size says how much a program does:** steps for the box, steps a second for the ball, the finest grid for the drum.
- **The same work first:** before any timing, each program runs a small size and must get Caracal's answer, but for rounding (`ANSWER_TOLERANCE`). Answers are printed in full, not in the example's few decimals. The box adds the sum of all places, as pressure and temperature hardly show where a particle lands when mirrored back: a planted bug in that was missed without it.
- **Caracal's program is the example itself** with a few texts changed (`replaced`, `cut_before`), so there is no second copy to keep up to date. A text not found exactly once is told.
- **C++ is built for each size too** (`-DSIZE=…`), as Caracal's is, so both compilers know it as they optimise. Given while running, the ball's `step % 250` became a true division, and C++ took twice as long.
- **C++ is built as Caracal builds:** `-O2`, for `x86-64-v2` processors, Caracal's defaults (`src/codegen/options.h`). A change there is made in `CPP_OPTIONS` too.
- **One piece of work is timed:** the long run less a short one, so starting the program doesn't count, nor filling the box. Python and numpy do smaller sizes where they would take minutes otherwise. The drum's pieces carry a share of its sines, as each size starts from the exact answer and ends compared with it.
- **The quickest of 7 rounds counts,** the programs taking turns, as whatever else the machine does only adds time. The nanoseconds follow the machine's mood, once 1.6 times slower for every program alike; the ratios moved by about 5%.
- **Every program runs at the same priority,** below normal: `tools/run.py` starts the benchmark so, and what it starts inherits it. One runs at a time.
- **numpy is at its best:** of four ways to write the box, changing only the particles past a wall was the quickest, 38 to 40 ns against 42 to 51 for whole new arrays, `clip`, or x and y in arrays of their own (laptop, one run each, twice).
- **The suite checks the answers, never the times,** which vary too much: `test_benchmark.py` builds and runs every program at its small size, about 5 s. Without numpy its column stays empty and that is told.
- **What it doesn't show yet:** none of the three does much whole-number maths or makes many lists as it runs, so overflow checks and the allocator are hardly in it.
- **Cost:** grows with the programs in `benchmarks/`, paid only when it is run, but for the small sizes the suite checks.
