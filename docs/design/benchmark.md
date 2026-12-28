# The benchmark

Caracal timed against other languages, so the speed gap is measured, not guessed. The tool: [how](../architecture/benchmark.md).

- **The README's speed number waits for the particle box** (settled with the user, Dec 23 2026), so it's done properly.
- **Plain Python and numpy both stand beside C++** (the user's choice, Dec 28 2026). numpy, in the benchmark only, is the one installed with the Python that runs it, not fetched; without it, its row is left out and told. **Why:** a physicist asks "why not numpy?", and it's the fastest thing most Python users would write. What it gives up: numpy is outside code, and its box is written differently, whole arrays at once. Weighed: plain Python only, nothing from outside and every program of one shape, but that question left open.
- **mimalloc, in the benchmark only** (the user's choice, Dec 12 2026): fetched, pinned and checked as LLVM libc's headers are, and built into the benchmark program alone, never into Caracal or a program it makes. **Why:** our allocator measured against Windows' C library `malloc` (allocator.md) is the easy comparison, one thread remaking one size against a slow rival; mimalloc is the honest one. Weighed: no outside allocator, Caracal staying LLVM's alone, but never knowing how ours stands against a good one.
