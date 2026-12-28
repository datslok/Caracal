# The benchmark

Covers: `tools/benchmark.py`, `tools/test_benchmark.py`, `benchmarks/`

`python -I tools/run.py --name Benchmark -- python -I tools/benchmark.py [--build release|debug] [--rounds N]` times the particle box of `examples/ideal_gas.car` in Caracal, C++ (Clang and GCC), plain Python and numpy, and prints the table for `README.md` ([what was decided](../design/benchmark.md)). About half a minute; run it with the machine idle.

- **The same work first:** before any timing, each program does 100 steps and must get Caracal's pressure, temperature and sum of all places, but for rounding (`ANSWER_TOLERANCE`). The places are there because the other two hardly show where a particle lands when mirrored back: a planted bug in that was missed without them.
- **Caracal's program is the example itself** (`caracal_box`), cut before `gases := ` and given one long run, so there is no second copy to keep up to date.
- **C++ is built as Caracal builds:** `-O2`, for `x86-64-v2` processors, Caracal's defaults (`src/codegen/options.h`). A change there is made in `CPP_OPTIONS` too.
- **One particle's one step is timed:** the long run less a run of one step, so starting the program and filling the box don't count. Python and numpy do fewer steps, as each would take minutes otherwise.
- **The quickest of 7 rounds counts,** the programs taking turns, as whatever else the machine does only adds time. The nanoseconds follow the machine's mood, once 1.6 times slower for every program alike; the ratios moved by about 5%.
- **Every program runs at the same priority,** below normal: `tools/run.py` starts the benchmark so, and what it starts inherits it. One runs at a time.
- **numpy is at its best:** of four ways to write the box, changing only the particles past a wall was the quickest, 38 to 40 ns against 42 to 51 for whole new arrays, `clip`, or x and y in arrays of their own (laptop, one run each, twice).
- **The suite checks the answers, never the times,** which vary too much: `test_benchmark.py` builds and runs every program for the 100 steps, about 3 s. Without numpy its row is left out and told.
- **What it doesn't show:** the box does hardly any whole-number maths and makes no lists as it runs, so overflow checks and the allocator aren't in it.
- **Cost:** grows with the programs in `benchmarks/`, paid only when it is run.
