# Lists

Part of [Caracal's design](../DESIGN.md). A list, `[1.0, 2.0, 3.0]` of type `List[f64]`, is also the maths array ([arrays](arrays.md)); who owns it, windows and looks are in [memory](memory.md). Research: [LISTS.md](../research/LISTS.md).

- **Rule (the user's, Dec 11 2026): an empty `[]` takes its type from later use.** `results := []` waits; the first use that says what it holds settles it, here `List[f64]`:

  ```
  results := []
  for t in times:
      results.append(height(t))    # settles results as List[f64]
  ```

  **A written number waits (the user's choice, Dec 12 2026),** as inside `[0, 0.5]`: `heights.append(0)` leaves it open, and the first typed value or decimal settles it, `heights.append(h)` with `h` an `f64` making it a `List[f64]`; if nothing does, it is a `List[i64]`. A typed `n`, an `i64`, settles it at once, as a variable does. **Why:** the list literal's rule, "a written number takes the type it meets", spread over lines, so the common start at 0 keeps working. Weighed: settling at once, as `x := 0` does (Rust's way *(from memory)*), one rule with variables but that line an error.

  A later use that disagrees is an error naming both lines. A `[]` nothing ever settles is an error: "`results` is never given anything, so its type is unknown". Where the type is known already, `results: List[f64] = []`, `f([])` or `return []`, it is taken from there.

  **Why:** starting empty and appending in a loop is how many simulation scripts begin, and Python's line works unchanged. Caracal already settles things from where they're used: `const g := 9.81` takes the type it meets, a function's `T` its later arguments. Weighed: Swift's rule, the type known on `[]`'s own line, which keeps each type readable there but makes this common line write a type ([research](../research/LISTS.md), section 5).
- **Rule (the user's, Dec 11 2026): a list variable holds three numbers, where its elements are, how many, and room for how many** (24 bytes, as Rust, Zig, Mojo and C++). The elements live in one block elsewhere. A window `xs[1 .. 3]` is the first two.

  **Why:** `xs[i]` and `len(xs)` read the variable itself, kept in a register in a loop, never memory first; a window and a list look alike to code reading them. Weighed: Swift's one pointer to a block starting with the counts, 8 bytes, keeping a struct of several lists small, but every length and index check reading memory first, an empty list needing a shared block, and a window its own form ([research](../research/LISTS.md), section 1).
- **Rule (the user's, Dec 11 2026): a full list doubles its room** (×2, as Rust, Swift, Mojo, GCC's and Clang's C++, Odin). `reserve` gives a list its room in advance when the final size is known. **Its first room is one cache line's worth** (the user's choice, Dec 11 2026; Zig's), 64 bytes, at least one element: 8 `f64`s, 64 `u8`s, one 2 KB struct; the 64 is one named tuning value. **Why:** small elements skip early regrowths almost for free and big ones never get room for 8; memory is fetched 64 bytes at a time. Weighed: a fixed count (Odin 8, Nim 4), simpler to state.

  **Why:** the fewest copies, about 17 regrowths over a million appends against ×1.5's 29, and the simplest code. Its waste, up to half the room, is for big lists mostly pages never written, which Windows and Linux don't back with memory until touched *(from memory)*. Weighed: ×1.5 (Microsoft's C++, Zig, folly, Nim for big lists), about 25% unused against 36–48%, and freed blocks reusable after a few growths ([research](../research/LISTS.md), section 2).
- **Rule (the user's, Dec 12 2026): every non-empty list gets a block;** none keeps its elements inside the variable. A separate `SmallList[T, 8]`, its first 8 inside, comes only if the benchmark shows tiny lists costing time. **Why:** `List` keeps one quick step per index, with no "here or elsewhere?" check that could stop a loop vectorising; Rust, Swift and C++'s `std::vector` refuse it too, and Mojo's attempt was closed. A block costs about 10–50 ns made and freed *(from memory)*, which only adds up for lists made afresh by the million, and reused lists (`clear()` keeps the room) avoid it. C++ projects built their own short-list types (LLVM, Boost, Abseil, folly) and `std::string` keeps short text inside *(from memory)*: a thought for text ([research](../research/LISTS.md), section 1).
- **Rule (the user's, Dec 12 2026): `List[bool]` keeps one byte a value,** so `c := mut alive[5]` works as on any list. A packed `Bits` type, 8 to a byte, comes only if a program needs it. **Why:** packing saves 8× memory and lets whole-list work (counting, `a and b`) take 64 at once, paying only for huge lists worked on whole; a single element then is part of a byte, slower to reach and impossible to name with `mut`. Packing `List[bool]` itself is left out: C++'s `vector<bool>`, whose elements aren't real bools, is widely regretted (Julia keeps `BitVector` apart; [research](../research/LISTS.md), section 10).
- **Rule (the user's, Dec 12 2026): a list never gives back room on its own;** `xs.shrinkToFit()` does when asked. `hits.clear()` keeps the room, so a list emptied and refilled every frame never asks for memory again. **Why:** no hidden copies in loops that empty and refill, the commonest pattern in simulations and games; a big list no longer used is freed after its last use anyway. Weighed: halving when under a quarter full, memory back unasked but a list near the threshold copying back and forth (Rust and C++ never shrink; [research](../research/LISTS.md), section 2).
- **Rule (the user's, Dec 11 2026): a big list's elements start on a 64-byte boundary;** smaller ones on 16. The threshold, about 2 KB as Julia's, is one named tuning value. **Why:** a cache line and an AVX-512 load are 64 bytes, so no vector load in a loop straddles two lines, and timings stay steady from run to run; at most 63 bytes are lost a big list. Weighed: 16 everywhere (numpy), one rule, but about half the vector loads crossing a line, which modern CPUs mostly absorb *(from memory)* ([research](../research/LISTS.md), section 3).
- **Rule (the user's, Dec 12 2026): a list past 1000 elements prints as a summary,** its first and last 3 and its length; `print(xs, all = true)` prints all of it; the 1000 is one named tuning value:

  ```
  print(linspace(0, 1, 1_000_000))
  # [0.0, 1.0e-6, 2.0e-6, ..., 0.999998, 0.999999, 1.0] (1000000 elements)
  ```

  **Why:** a forgotten `print` in a loop would otherwise flood the terminal for seconds, and a quick look at big data stays readable, as numpy users know. Weighed: everything, as Python's lists, which can always be pasted back as code, rarely wanted at that size ([research](../research/LISTS.md), section 9).
- **Following from earlier rules,** not decided apart: `[1, 2.5]` is a `List[f64]`, as a whole number goes wherever a decimal is expected ([numbers](numbers.md)); a 2-D grid is one block with a shape, `d[i, j]`, as [arrays](arrays.md)' broadcasting and `reshape` need, its type's name decided when grids are built; a list of lists, `List[List[f64]]`, stays for ragged rows.
