# Memory

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## Ownership

Every value has exactly one owner, and it's freed when its owner goes away. You never write `free`, and nothing runs in the background to clean up.

- **Values by default.** `b := a` on a `Vec3` copies 12 bytes. A list of particles sits packed in memory like a C++ `std::vector`.
- **The compiler moves instead of copying** when a value is used for the last time, so passing a big list around costs nothing. A move hands over the list's small label ("my numbers are over there, this many"); the numbers stay put, and the old name is gone.
- **Rule (the user's, Dec 1 2026): a big value is copied only with `.copy()`.** "Big" means it holds a list, dictionary, set or text, or is a struct with one inside (even empty); everything else (numbers, `Vec3`, a `Mat4`, structs made only of those) is small and `b := a` copies it silently. On a big value, `b := a` is a move if `a` is never used again, and an error otherwise:

  ```
  a := List of a million particles
  b := a
  print(a)     # error: write b := a.copy() if you want a copy
  ```

  **Why:** a small value is its numbers in one place, one quick copy; a big one has its contents elsewhere, possibly millions, so a silent copy is a hidden cost, and in a 120 Hz loop a hard one to find. The fix is one word, and the error names it. Mojo made the same change ([Mojo](../research/COMPARE_MOJO_CODON.md)).
- **Rule (the user's, Dec 11 2026): memory is freed right after its last use; cleanup you can see runs at the end of the block.** A list's memory goes as soon as nothing reads it again; a type with its own cleanup (a timer that prints, a file that closes, a lock) is cleaned up where its indented block ends:

  ```
  simulate() :=
      t := Timer("simulate")           # prints its time when cleaned up
      samples := randomList(10_000_000)
      average := mean(samples)         # samples' 80 MB freed here
      for step in 1 .. 1_000_000:
          ...                          # the loop runs without them
                                       # t prints here, at the block's end
  ```

  **Why:** freeing plain memory early can only be noticed as less memory used, which long simulation loops need; freeing at the block's end holds big temporaries through them (Rust, Nim). A visible cleanup at the last use happens too early in silence: a timer printing 0 ms, a lock let go, which Mojo's docs warn of ([research](../research/OWNERSHIP.md), section 2). Swift splits it much the same way.
- **Rule (the user's, Dec 11 2026): naming an element or field gives a look; `mut` lets it change.** `row := grid[1]` reads the row without copying it, and `row[0] = 99` is an error suggesting `row := mut grid[1]`. Small elements also take the `mut` form: `p := mut ps[3]` and then `p.x += 1` changes the particle in the list. Plain `p := ps[3]` on a small element stays a copy. A copy that is changed and never read again warns, because its changes are lost ("did you mean `p := mut ps[i]`?"). Fields work the same way, `mesh := world.meshes[3]`. While a look is used, its list can't change size, as with a window:

  ```
  for i in 0 ..< len(ps):
      p := mut ps[i]                 # works whether a Particle is big or small
      p.velocity += g * dt
      p.position += p.velocity * dt
  ```

  **Why:** reading is the common case and costs nothing; changing takes `mut`, the word parameters and `for p in mut ps:` already use. A window (as a slice) would make one line change the list when an element is big and only a copy when it is small, so dropping a list field would silently stop the particles. An error offering `.copy()` would make every read of a row slow or long. Hylo's `let` and `inout` are much the same *(from memory)*.
- **Rule (the user's, Dec 11 2026): two looks into one list follow the overlap rule of calls.** `a := mut ps[i]` beside `b := ps[j]` is allowed; if `i == j` the program stops with a message ("`ps[3]` is changed through `a` and read through `b`"), as `collide(mut ps[i], mut ps[j])` does ([parameters](parameters.md)). The check is left out where the compiler sees they differ, as with `j` in `i + 1 ..< n`. A small `b` is a copy and overlaps nothing.

  **Why:** names and calls keep one rule, and pair loops over big particles read naturally. Refusing every other use of `ps` while `a` lives (as Rust does) needs no check but makes those loops clumsier.
- **Rule (the user's, Dec 11 2026): while a window or look is used, nothing on its path is replaced or changes size.** With `part := lists[0][1 .. 3]`, neither `lists` nor `lists[0]` may be replaced or grow or shrink until `part`'s last use; the numbers inside may still change. Checked while compiling: "`part` still looks into `lists[0]`; it's used on line 9". `row := grid[0]` likewise stops `grid.append(…)` until `row`'s last use:

  ```
  lists := [[1, 2, 3, 4], [5, 6]]
  part := lists[0][1 .. 3]
  lists[0] = [7, 8]              # error: it would free what part sees
  print(part)
  ```

  **Why:** it finishes the window rule ("`u` can't change size") at no cost while running; the fix is to finish with `part` first or to `.copy()` it. Keeping the numbers alive behind a window (numpy, Go) would put a counter on every list, paid by every program, and a window would quietly stop being part of its list.
- **Rule (the user's, Dec 11 2026): `ps[i], ps[j] = ps[j], ps[i]` swaps anything.** On big elements it is one exchange of their contents: nothing copied, no hole left, `i == j` does nothing. A line that only looks like a swap, `ps[i], ps[j] = ps[j], other`, moves out of the list and stays an error.

  **Why:** it is Python's line, and `a, b = b, a` already swaps variables, so it means the same for big and small elements. A `swap(mut ps[i], mut ps[j])` function (Swift's `swapAt`) would make the line fail only when elements happen to be big, and would need an exception to the overlap rule for `i == j`.
- **A borrow never outlives the function it's made in.** A function can borrow a value while it runs but can't keep it, store it in a struct or return it. To keep a value, a parameter says [`keep`](parameters.md). That one rule removes most of Rust's difficulty: there are no lifetime annotations.
- **Rule (the user's, Dec 1 2026): a slice is a window, not a copy.** `part := u[1 .. 3]` copies no numbers; it remembers where in `u` it starts and how long it is, so reading or changing `part` reads or changes `u`. A window lasts until its last use, and until then `u` can't change size:

  ```
  u := [10, 20, 30, 40, 50]
  part := u[1 .. 3]      # looks at 20, 30, 40
  part[0] = 99           # u is now [10, 99, 30, 40, 50]
  u.append(60)           # fine: part isn't used any more
  ```

  A window has `u`'s permissions: read-only if `u` is a `const` or a parameter without `mut`. A separate piece is asked for on purpose: `u[1 .. 3].copy()`.

  **Why:** a window into a million numbers costs the same as one into three, as in numpy. Swift and Mojo both began with borrows only for a call and had to add views that last longer, for slices, string views and loops over their own containers; Hylo's views last until their last use, as here, with no annotations ([Swift and Rust](../research/COMPARE_SWIFT_RUST.md), [Mojo](../research/COMPARE_MOJO_CODON.md)). The compiler checks the one new rule and explains a break.
- **Rule (the user's, Dec 11 2026): Caracal's own allocator, on every system.** It asks the system only for big chunks of pages (`NtAllocateVirtualMemory` on Windows, `mmap` on Linux, ClowderOS's own call) and divides them itself; Windows' `HeapAlloc` is not used. Built with lists.

  **Why:** Linux without a C library has no heap call, so Linux and ClowderOS need it anyway; using it on Windows too gives one behaviour tested once, with the leak report, alignment and arenas in one place (Zig's way). Weighed: Windows' heap there (Rust, Odin), less code and Microsoft's thread safety, but two allocators whose speed and bugs differ by system ([research](../research/LISTS.md), section 3).
- **Rule (the user's, Dec 12 2026): the allocator's block sizes go in quarter steps,** four for every doubling (mimalloc's): 64, 80, 96, 112, 128, 160, 192 … bytes, each request rounded up to the next. A list of 1000 `Vec3`s (24 bytes each) has room for 1024, 24,576 bytes, and gets exactly that. **Why:** list rooms are the element's size times a power of two, so every element of 4, 5, 6 or 7 times a power of two bytes fits exactly, `Vec3` among them; any other size wastes at most an eighth. The cost is a few instructions a request and about 36 classes below 32 KB instead of 10. Weighed: doublings (Zig, Odin's draft), simplest, but a quarter of every `Vec3` list wasted for good ([research](../research/ALLOCATOR.md)).
- **Rule (the user's, Dec 12 2026): a block's size is handed in when it's freed** (Zig's way): the compiler writes `free(block, 24576)`, knowing every size, a list's room from its handle and a struct's from its type. Nothing is stored beside a block. A test build checks the size handed in against its record of the block. **Why:** the compiler already knows the size, so storing it again is paying twice; the one risk, a wrong size from a compiler bug, is what the test build's records catch. Weighed: the size found from the address (mimalloc), safe from that bug but a table read on every free. A header before each block (C's `malloc`) is left out: 16 bytes a block, and it would break big lists' 64-byte starts ([research](../research/ALLOCATOR.md)).
- **Rule (the user's, Dec 12 2026): each 64 KB chunk keeps its own free list** (mimalloc's), with a count of its blocks in use; new blocks come from one chunk until it's full. Chunks start on 64 KB (Windows' reservations do already; Linux maps extra and trims), so a free finds its chunk by rounding the address down. **Why:** blocks made together stay together in memory, which mimalloc measured over 25% faster on some programs than one list per size; and only a count per chunk tells when a chunk is empty, which giving memory back and threads later need. Weighed: one list per size (Zig), simpler and its head always in the cache, but it zigzags across chunks and never knows one is empty ([research](../research/ALLOCATOR.md)).
- **Rule (the user's, Dec 12 2026): blocks come in three kinds** (mimalloc's): small ones from 64 KB chunks; middle ones (about 32 KB to 1 MB) from bigger chunks (about 4 MB), with the same per-chunk free lists; big ones each a system call of their own, given back when freed, growing by `mremap` on Linux. Both lines and the big chunk's size are named tuning values, set by measuring. **Why:** `forces := computeForces(ps)` making a 120 KB list each step reuses the same memory, where a fresh one costs a system call and 30 page faults, roughly 20–40 µs a step *(from memory)*; Python users write fresh lists each step. Weighed: two kinds (Zig), everything above 32 KB from the system, simpler ([research](../research/ALLOCATOR.md)).
- **Rule (the user's, Dec 12 2026): the allocator's threads are decided with Caracal's concurrency, and until then it gets nothing beyond what lists need.** Today one heap serves one thread; each call is handed its `Heap`, so a heap per thread stays possible. **Why:** how the heap shares memory between threads (a block freed by another thread) follows from how Caracal does threads, still open; the next steps, the leak report and growing lists, keep their records in each `Heap` and so add little that would change. Weighed: deciding it now, before lists go on, so nothing is built on one thread, but before Caracal's threads are known, and with lists waiting. Raised by an outside review of the allocator.
- **Rule (the user's, Dec 12 2026): an empty chunk goes back to the system once a few of its kind are already spare,** counted, never timed: the spares (say 4 small, 2 middle, about 8 MB) are named tuning values. A program that frees 2 GB of small lists and runs on in 50 MB drops to about 58 MB at once. **Why:** memory comes back as soon as it's free, and runs stay repeatable (the determinism rule); a loop remaking a few chunks' worth each step reuses the spares. Weighed: never (Zig), simplest but holding a peak for good; after a delay (mimalloc, 1 s), no cost for big swings but memory varying with the machine's speed and a clock in the allocator ([research](../research/ALLOCATOR.md)).
- **Rule (the user's, Dec 12 2026): a test build poisons freed blocks.** Beside each block's record (leak report, size check, which also catches a double free), a freed block is filled with a fixed pattern, checked when the block is handed out again. A changed pattern stops the run naming the block, where it was made and where freed, as "a bug in Caracal, not in your program": ownership means your code can't free twice or use after a free, so these checks test the compiler and runtime. **Why:** a write after free otherwise changes whichever list got the memory next, far from its cause; the cost, about a block's size written and read again, is paid in test builds only and grows with what a test uses. Weighed: records only, nearly free, writes after free unseen. Never reusing memory (Zig's `SafeAllocator`) is left out: a test making 120 KB a step for 10,000 steps would grow to 1.2 GB ([research](../research/ALLOCATOR.md)).
- **Rule (the user's, Dec 12 2026): running out of memory stops the program with a message and the call stack,** as an index out of range does: "out of memory: a list of `f64` needed 1.6 GB". `append` stays a plain call. Later, `xs.tryReserve(n)` gives an error instead, for a program that wants to save its work first (Rust's `try_reserve`). **Why:** a simulation can almost never recover, and it's what Python users meet in practice (a `MemoryError` seldom caught). Weighed: an error from every `append` (Zig, Odin), which under [errors](errors.md) puts a `try` on every one ([research](../research/LISTS.md), section 3).
- **Rule (the user's, Dec 12 2026): the leak report says where each leftover block was made.** A test build ends by naming every block never freed, its size, its type, and the line that made it, which the compiler hands the allocator as one number: "never freed: 800 bytes, a `List[f64]` made at `sim.car:14:5`". **By line (the user's choice, Dec 12 2026):** one report line per place that leaked, in source order, with its count and total, "never freed: 1000 blocks, 32000 bytes in all, each a `List[f64]` made at `sim.car:3:11`"; with `leakStacks`, one per place and stack. **Why:** a line is what gets fixed, and a loop leaking a million times stays one line; source order repeats every run at no cost. Weighed: a line per block, each block's own size, but a million lines, and an order-of-making number stored per block to keep the order fixed. **Line first (the user's choice, Dec 12 2026):** the report then says how to see the calls that led there: run again with `--set leakStacks=true`, which captures a short call stack for every block, in the form of Caracal's other stacks ("called from `sim.car:40:1`"); its depth is one named tuning value (Zig keeps 6). **Stacks in source order (the user's choice, Dec 12 2026):** a place leaking through several call paths lists them sorted by their "called from" lines, top of the file first, as the places are: the order never changes between runs, where the order of first making would change with the input. Normal builds store nothing extra. **Why:** a report only helps if it points somewhere, but capturing a stack costs about 300 ns a block on Windows (measured), making a checked 64-byte block 18 times as slow for a report that is nearly always empty, ownership leaving only the compiler's bugs to find. Weighed: a stack for every block (Zig's way, chosen first that morning), the whole path at once, but a program making a million lists a second about 30% slower under `caracal run`; a count and size, free but no place to look ([research](../research/LEAK_STACKS.md); [LISTS.md](../research/LISTS.md), section 8).
- **Rule (the user's, Dec 12 2026): a program that leaked ends with exit code 102,** its own, after the report on standard error; one named constant beside 101. **Why:** "the output is complete, but memory leaked" is other news than a crash halfway, and the code alone tells scripts, agents and `caracal test` which, as 124 does for a timeout. A leak is a bug: Caracal's today, the program's too once `shared` loops exist. Weighed: 101, one code for every bug, but a finished run and a crash alike; the program's own code kept (Valgrind's default), but a leak unseen by anything reading only the code. LeakSanitizer exits with its own code too, 23 ([wiki](https://github.com/google/sanitizers/wiki/AddressSanitizerLeakSanitizer)).
- **Rule (the user's, Dec 12 2026): `caracal run` and `caracal test` use the checked heap, `caracal build` doesn't.** The checked heap is the "test build" above: records, poison and the leak report, printed when the program ends if anything leaked. A setting, `--set checkedHeap=…`, flips either default. **Why:** the report shows where people work today, with no mode to remember, and the `.exe` that is shipped or timed pays nothing. The cost falls only on making and freeing (64 bytes 18 ns against 4; a 24 KB list 0.97 µs against 6 ns), so timings come from `build`. Weighed: only `caracal test`, `run` and `build` alike, but no report until phase 5 without the setting; every program, built ones too, catching compiler bugs anywhere, but a shipped program paying up to 160× to check Caracal's code, not its own (overflow checks stay on because they guard the program's own code).
- **Two escape hatches:** a `shared` type with reference counting, for graphs and caches; and arenas, for "everything made this frame is freed at frame end".
- **Rule (the user's, Dec 1 2026): a link back in a `shared` loop is marked `weak`.** A weak link doesn't count, so a parent and child holding each other are still freed:

  ```
  Node := struct
      children: List[shared Node]
      parent: weak Node            # the way back doesn't keep the parent alive
  ```

  The compiler warns when a `shared` type could form a loop with no weak link (dismissable for a plain tree, which it can't prove never loops), and test builds name anything never freed. Big lists of entities are better as indices ("entity 7"), as in Mewton's ECS.

  **Why:** without it, two objects holding each other are never freed, a slow leak. A cycle collector (Python, Nim's ORC) would bring back pauses at moments you don't choose ([Julia and Nim](../research/COMPARE_JULIA_NIM.md)); forbidding loops outright would forbid every tree of `shared` nodes, since the compiler sees types, not what the program does. Swift uses `weak` the same way *(from memory)*.

**Why:** a garbage collector pauses at moments you don't choose, and in a 120 Hz tick that's a stutter. Manual freeing is fast but brings use-after-free bugs. Ownership is as fast as manual freeing, and the compiler catches the bugs.

## As built

- **The allocator's lines (Dec 12 2026, told to the user, not reviewed):** small blocks up to 8 KB and middle ones up to 512 KB, an eighth of their chunk (mimalloc's line), not about 32 KB and 1 MB. A chunk's 64-byte header leaves room for one 32 KB block in 64 KB, wasting half of it; at an eighth, at most an eighth is lost. Both stay named tuning values ([how](../architecture/allocator.md)).
- **The leak report's wording (Dec 12 2026, told to the user, not reviewed):** "caracal: never freed: 1 block, 64 bytes, a List[f64] made at sim.car:6:7"; for more, "1,000 blocks, 64,000 bytes in all, each a List[i64] made at …", counts grouped by three as the stack's are. Bytes are those the list asked for, its whole room. A run stopped by an error prints no report.
- **With `leakStacks` (Dec 12 2026, told to the user, not reviewed):** the place's line ends with the function it is in, "… made at sim.car:2:11 in make", then "called from sim.car:4:24 in step" lines as an error's stack; a stack cut at six calls ends "… calls further out not kept …". Without the setting, the report's last line is "caracal: run again with --set leakStacks=true to see the calls that made them"; how it works: [allocator.md](../architecture/allocator.md).
