# Build log: phase 4, ownership and structs, part 5

Part of the [build log](../BUILDLOG.md): when each roadmap item was built, why, what was measured, and what was tried and dropped. Phase 4's entries from `research-lists` to `plant-words`, Dec 11 to 12 2026.

### `research-lists`, the list decisions (Dec 11–12 2026)

- LISTS.md written by a helper agent from sources, then checked: 13 questions left to decide; 2 (`[1, 2.5]`, 2-D grids) already followed from earlier rules.
- Eleven decided, each the recommended option (`decide-one-list-type` to `decide-bool-lists`); each building got its own roadmap line the same turn.
- The user asked whether one type is slower and why Python and Mojo split: no; Python's list holds anything, so numpy had to be a library.
- Asked for the speed cost of tiny lists and what C++ does: `std::vector` never keeps elements inline, its projects built separate short-list types; so measure first.
- The packed-bools question lost the user at first ("as Clang does", "8 to a byte"); it worked when started from a concrete list of cells and what one value costs.
- The cheat sheet hit its budget twice more; it is at 8187 of 8192 bytes.
- A merge sent beside the commit it needed ran on the feature branch, merging nothing: MISTAKES.md.

### `research-allocator`, the allocator's decisions (Dec 12 2026)

- ALLOCATOR.md from three helper agents reading Zig's and mimalloc's source, Odin's, and Microsoft's and Linux's docs; seven questions left.
- The first draft claimed list rooms are powers of two; only for elements of power-of-two size. `Vec3` lists (24 bytes) fit quarter steps, which made the case for them.
- Six decided, each the recommended option: quarter steps, size handed in, a free list per chunk, three kinds of block, spare chunks counted, poison in test builds.
- "Keep a few spare" is ours, not from a source: mimalloc's 1 s delay would make memory use vary from run to run, against the determinism rule.
- Threads left open until concurrency is decided; per-chunk lists leave room for mimalloc's way.
- A kernel mailing-list link held a mail address; the personal check refused it, and the kernel's source file replaced it.

### `allocator`, our own allocator (Dec 12 2026)

- Built from the six decisions: quarter-step sizes, a free list per chunk, three kinds, counted spares, a test build's records and poison; 20 tests, 14 planted bugs caught.
- The lines moved to an eighth of each chunk, 8 KB and 512 KB, not about 32 KB and 1 MB: a 32 KB block fits once in a 64 KB chunk beside its header (memory.md, "As built").
- Everything lives in a `Heap` passed to each call, and pages come through a `PageSource`: the tests count every system call with a fake, and a heap per thread stays possible.
- Poisoning a whole chunk when it emptied made the test build's 24 KB make-and-free 120 µs; checking only the blocks a spare handed out made it 7.5 µs, and reading words, not bytes, 0.97 µs.
- Measured (GCC `-O2`, a million pairs): 4–6 ns a make-and-free, against 52–118 ns for Windows' C library `malloc`; table in allocator.md.
- Plants first missed three: a big block's 3 MB was already whole steps, a poison test's chunk emptied and was poisoned whole, and one Windows 4 MB reservation was aligned by luck; each test sharpened.
- Not yet in programs: the heap, its Windows calls (ntdll, beside kernel32's imports) and the out-of-memory message come with lists.

### `decide-checked-runs` and `research-leak-stacks`, the leak report's two questions (Dec 12 2026)

- Decided: `caracal run` and `caracal test` use the checked heap, `caracal build` doesn't (the recommended option); "test build" in memory.md now means it.
- Measured: 7 frames captured on Windows cost about 300 ns, `RtlCaptureStackBackTrace` and our own unwind-table walk alike; a frame-pointer walk crashed with GCC and Clang, so ASan's fast way isn't ours.
- That made the morning's "a stack for every block" 18 times a checked block's cost; brought back to the user, who chose "line first": the line always, the stack with `leakStacks`.
- The first ask lost the user (two options with code, costs and left-outs in one message); it worked again in short steps, starting from what the report is for.
- Zig's master `debug_allocator.zig` on Codeberg gave a scraper notice; 0.14.0's on GitHub was read instead.

### `list-literals`, the first lists and a program's heap (Dec 12 2026)

- One branch for both: nothing but a list asks for memory, so only a list can test the heap, and the leak report, next, gets real leaks to find while nothing is freed yet.
- `[1, 2.5]` takes its elements' type as a struct's blank does (`sharedType`), so a written number takes the others' and `[small, 50]` holds u8s; `xs[i]` checks any whole position with one unsigned comparison, a negative one widened with its sign failing too.
- A list's room is worked out while compiling with the allocator's own `caracalBlockBytes` (the GCC-built runtime the compiler carries): the block the heap gives anyway, all of it room.
- Everything else a list could meet says "isn't built yet", at the place it is met: copied, passed, returned, in a tuple, kept by an unnamed function, changed, compared, chosen, printed, its type written, lists of anything but numbers and bools.
- `caracal build` turns `checkedHeap` off before `--set` (`driver::defaultSettings`); lowering's tests see which allocator call a module makes and that a program without lists imports nothing from ntdll.
- A dozen sources and a message file got CRLF endings from a script's `open(path, "w")` and the Write tool; the plant tool's whole-line match found two plants 0 times (MISTAKES.md).

### `leak-report`, step 1: a line per leaking place (Dec 12 2026)

- Decided first: a leak ends with exit code 102, its own (LeakSanitizer uses 23, Valgrind keeps the program's); the report groups by line, so a loop leaking a million times stays one line.
- The record's "live" word now holds the making place plus one, so the checked heap stores nothing more per block; the places' table costs what the source has, written once at the end of lowering.
- Source order costs nothing: places are numbered on first use but kept in a map ordered by position, and the table is written in that order, each entry carrying its number.
- The stack printer's grouped digits moved to `write_text.h` for the report to share; the article ("a", "an") moved from the checker to `program/types.h`.
- `aProgramCarriesOnlyThePrintingItUses` broke without anything growing much: file sizes round each section to 512 bytes, and "whole" and "fixed" landed on one size. It now sums the sections' own sizes.
- No list test but `list_test.cpp`'s ran a list; one changed to expect 102.
- Planted bugs caught: 10 of 10 that built, two more rewritten after `-Werror` refused them; a freed block counted under place 0 crashed the test.
- clang-format split two long adjacent string literals into one-letter pieces (MISTAKES.md).

### `split-word-hook` (Dec 12 2026)

- The formatter's split literals reached 3 in MISTAKES.md; the user approved a hook. The format check already refused a word split across literals (`split_words`), but only in the suite, after the test had run.
- Both format hooks now call its one-file part, `split_words_in`, on what they just formatted, so the problem shows on the edit that made it. Planted bugs caught: 2 of 2.

### `leak-stacks` (Dec 12 2026)

- Decided first: a place's several stacks in source order, line by line (the user's choice), so the report reads top to bottom like the file and never changes between runs.
- The capture keeps only addresses the program's table names, so the runtime's and Windows' frames cost none of the six, and needs no count of frames to skip; one more kept says whether calls went further out.
- Each stack stored once, its number in the block's record beside the place's: the record stays 24 bytes, and a loop's million blocks hold one stack.
- Stacks that print alike are grouped after sorting, not by address: two calls on one line would otherwise print twice.
- The stack printer's walker, namer and writer moved to `stack_lines.h`, `StackLines` taking any source of addresses; the tests' heap and fake stack moved to `test_heap.h` and `fake_stack.h`.
- Planted bugs caught: 13 of 13 that built; two rewritten after `-Werror` refused them, and one showed no test had the places' table order differ from both their numbers and their stacks', so `eachPlaceHasItsOwnStacks` was made to.
- The commit hook counts uncommitted code too: tests went in with the code set aside by `git stash`.

### `growing-lists` (Dec 12 2026)

- Decided first: a written number appended to an empty list waits for a typed value or a decimal (the user's choice), and a grown list is reported at the line that made the list (the user's choice). memory.md was at its 20 KB budget, so the heap's rules moved whole into `heap.md`.
- `xs[i] = v` and `+=` turn the target's element read into a `setListElement`, sharing `assignedValue` with a variable's `=`, so the misfit messages and `@=` stay one code path.
- Growing is a runtime call (`lists.cpp`), off the append's fast path behind a branch marked unlikely; the checked form asks the allocator for a block made "like" the old one, copying its place and stack, which costs nothing in `caracal build`.
- The checked heap refuses a free whose size differs from the block's making, so every list now asks for exactly its room times its element's size (`listRoomFor`, shared by the compiler and the runtime).
- Planted bugs caught: 14 of 14 (one rewritten after `-Werror` refused an unused variable).
- The `[]` part, a variable waiting for its type, was split off: patching earlier instructions when a use settles the type is its own branch.

### `list-type-written` (Dec 12 2026)

- `List[f64]` read as `Interval[f64]` is, through `Context::boxType`; its elements' limits (`notListedYet`) moved out of the body checker so the type and the literal share them.
- A list of written numbers waits as a `writtenList`, as tuples and intervals do, so `heights: List[f64] = [0, 1, 2]` is a list of decimals; alone it is a `List[i64]` as before. Pulled forward from the `[]` step, which will be a `writtenList` with no elements.
- In a function's first line or a struct's field the type still says it isn't built: passing and keeping lists wait for moves and borrows.
- Planted bugs caught: 5 of 5. A warning from `growing-lists` (an unused variable) was found and dropped: MISTAKES.md.

### `empty-list` (Dec 12 2026)

- `[]` is a `writtenList` with no elements: it fits any list type and has no type alone, so it is a value only where a variable's list type is written (`isEmptyList`); anywhere else it says waiting for its type isn't built yet, until the next step lets `results := []` wait.
- An empty list asks the heap for nothing: null in a plain run, its place's number in a checked one (`Runtime::emptyListPointer`), so the runtime's growing, built earlier, records its first block at the line that made the list. The place numbering moved into `Runtime::leakPlace`, shared with `allocate`.
- Planted bugs caught: 6 of 6. Twice this session a message test reused a name the file already had; the file test caught both at once.

### `waiting-list` (Dec 12 2026)

- Decided first: reading an element settles a waiting list, as `List[i64]` after written numbers (lists.md); the user weighed it against the read waiting too, and chose the rule `apply`'s `T` and `fact`'s `return 1` already follow.
- One pass, as planned: the list is a `List[i64]` meanwhile, and what depends on its type is noted and rewritten in place when settled, so the cost grows with its uses; checking the body twice was left out, as a first pass's copies and messages can't be undone.
- An `=`'s target tells a change from a read by the tree's shape, noted at the range's start as short circuits are; `+=` reads, so it settles.
- checker.md, at its budget, gave its lists section to a new `architecture/lists.md`, as tuples have theirs.
- Planted bugs caught: 5 of 5, after two fixes: a plant's test word, `Waiting`, matched no run test (MISTAKES.md), and a test appending `0` passed with the decimal's conversion removed, so it appends `3`.

### `waiting-written-list` (Dec 12 2026)

- Decided first: `v := [0, 0]` waits as `[]` does (lists.md), so the two spellings of one list agree; weighed against a `List[i64]` at once, as `count := 3` is.
- Built on `waiting-list`'s machinery: the literal's numbers are emitted as i64s and noted as given, as `append(0)`'s are, so settling, its range checks and its messages needed nothing new. `makeList` split off `makeListOf`, which takes the emitted values.
- Planted bugs caught: 3 of 3; a decimal wrongly waiting is caught only by the message file.

### `research-reserve` and `list-room` (Dec 12 2026)

- Researched first ([LIST_ROOM.md](../research/LIST_ROOM.md)): eight languages; the user chose `reserve(n)` as a total (C++, Swift, Mojo, Odin) and the room asked for, not doubled (Mojo, Odin, Zig's `Precise`).
- Each list call passes a constant note, its element's size, list type and place; the runtime sets `Heap::making` while it asks for a block, so the allocator's out-of-memory handler can name the list without the allocator knowing lists. The handler takes the list and its count as two arguments: Windows passes a 16-byte struct by pointer.
- `caracalSizeText` works the size out in decimals, so a count past what 64 bits hold still prints ("36.9 EB"); that made `_fltused` needed by every program with lists, found by a link test.
- An emptied list given back in a test build keeps its place through `caracalBlockPlace`, so its next block is reported where the list was made.
- The tests-first hook counts unstaged changes: the tests' commit needed the code stashed, each git step its own call.
- Planted bugs caught: 14 of 14, after one plant's test word, `reserve`, missed `reservingLess…` (MISTAKES.md).

### `decisions-first` and `plant-words` (Dec 12 2026)

- The user found a mistake at 10 offered under "Left for later"; the rule that a fix at 3 is its own question lived only in MISTAKES.md. It moved to CLAUDE.md, widened to every question for the user, and the merge skill's report opens with "Decision needed:".
- The user chose the plant tool refusing over running the whole suite per plant (52 s each, measured): every one of the ten misses was a test the same branch had just added.
- Checked against `list-room`'s merge: the branch's 10 added tests found, the first words' three `reserving…` misses named. Planted bugs caught: 4 of 4.

### `two-looks` (Dec 14 2026)

- Two names may be one element, field or row; only calls will be checked. The plan was the rule of Dec 11, stopping the program when two looks meet; the user asked why that had to be illegal, and for two names in one body no reason but a likely typo was left. What an error is for is now a rule of theirs (errors.md).
- What does break a program, shown by a function growing `b`'s list while it looks into `a`'s, needs a call in between: inside one body both names lead to the same list, so the path rule already refuses it.
- The code only got shorter: the check that refused two looks went, and nothing replaced it. Reading a large struct through one look while the other changes it was already right, as every look into a list is joined with it (`noteLooks`).
- Measured for the calls to come, in C with Clang at `-O2`: a comparison of two elements' addresses goes away by itself in a pair loop (`j` from `i + 1`) and after `if i == j: continue`.
- Planted bugs caught: 3 of 3. The random programs make two looks at rows and ships, and loops inside loops.

### `calls-changing-two` (Dec 14 2026)

- `collide(ships[i], ships[j])` with both `mut`: refused where the line shows one element, checked while running where it can't, nothing where they differ. A new instruction, `checkApart`, compares the two addresses just before the call, so rows of a grid, looks and what an `if` picked need no cases of their own.
- Places of one type are compared for being equal, not as ranges: that is the form LLVM drops in a loop over pairs and after `if i != j`, checked in the built program by its message being gone.
- A name an `if` picked beside a place it might be was refused since `if-looks`; with the check it is the same question as two positions, so it runs, and stops only when they meet.
- Found on the way: the old comparison took an element's value number for a variable's, so two unrelated arguments could have counted as one.
- `checkFailed` and the new message share `textError`.
- Planted bugs: 7 of 7, after one was missed and got its test: two looks made with the same `i`, changed in between.
