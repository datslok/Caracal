# Build log

When each roadmap item was built, why, what was measured, and what was tried and dropped, grouped by phase. At most 10 bullets a branch; when this file passes 30 KB, a finished phase, or a phase's oldest entries, move to a part of their own, listed here.

| Part | Phase |
|---|---|
| [buildlog/phase-1.md](buildlog/phase-1.md) | 1, tooling |
| [buildlog/phase-2.md](buildlog/phase-2.md) | 2, the first program |
| [buildlog/phase-3-part-1.md](buildlog/phase-3-part-1.md) | 3, numbers and functions: its Dec 3 entries |
| [buildlog/phase-3-part-2.md](buildlog/phase-3-part-2.md) | 3, numbers and functions: its Dec 4 entries |
| [buildlog/phase-3-part-3.md](buildlog/phase-3-part-3.md) | 3, numbers and functions: its Dec 5 entries |
| [buildlog/phase-3-part-4.md](buildlog/phase-3-part-4.md) | 3, numbers and functions: its Dec 6 to 8 entries |
| [buildlog/phase-4-part-1.md](buildlog/phase-4-part-1.md) | 4, ownership and structs: `readme-rewrite` to `large-structs`, Dec 8 |
| [buildlog/phase-4-part-2.md](buildlog/phase-4-part-2.md) | 4, ownership and structs: `decide-interfaces` to `asked-in-unnamed`, Dec 8 |
| [buildlog/phase-4-part-3.md](buildlog/phase-4-part-3.md) | 4, ownership and structs: `decide-struct-blank` to `tests-after-failed-build`, Dec 9 |
| [buildlog/phase-4-part-4.md](buildlog/phase-4-part-4.md) | 4, ownership and structs: `error-receipts` to `close-structs`, Dec 9 to 11 |

---

## Phase 4: Ownership and structs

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

- Researched first ([LIST_ROOM.md](research/LIST_ROOM.md)): eight languages; the user chose `reserve(n)` as a total (C++, Swift, Mojo, Odin) and the room asked for, not doubled (Mojo, Odin, Zig's `Precise`).
- Each list call passes a constant note, its element's size, list type and place; the runtime sets `Heap::making` while it asks for a block, so the allocator's out-of-memory handler can name the list without the allocator knowing lists. The handler takes the list and its count as two arguments: Windows passes a 16-byte struct by pointer.
- `caracalSizeText` works the size out in decimals, so a count past what 64 bits hold still prints ("36.9 EB"); that made `_fltused` needed by every program with lists, found by a link test.
- An emptied list given back in a test build keeps its place through `caracalBlockPlace`, so its next block is reported where the list was made.
- The tests-first hook counts unstaged changes: the tests' commit needed the code stashed, each git step its own call.
- Planted bugs caught: 14 of 14, after one plant's test word, `reserve`, missed `reservingLess…` (MISTAKES.md).

### `decisions-first` and `plant-words` (Dec 12 2026)

- The user found a mistake at 10 offered under "Left for later"; the rule that a fix at 3 is its own question lived only in MISTAKES.md. It moved to CLAUDE.md, widened to every question for the user, and the merge skill's report opens with "Decision needed:".
- The user chose the plant tool refusing over running the whole suite per plant (52 s each, measured): every one of the ten misses was a test the same branch had just added.
- Checked against `list-room`'s merge: the branch's 10 added tests found, the first words' three `reserving…` misses named. Planted bugs caught: 4 of 4.

### `print-list` (Dec 12 2026)

- The user chose the summary's length in groups of three, `(1,000,000 elements)`, as the leak report and the call stack write counts.
- Every print so far is one Windows write a piece, so a 1000-element list would take about 2000; the runtime lays the list out in a 4 KB buffer and writes it a chunk at a time, so a list costs a few writes.
- One runtime printer per kind of element (signed, unsigned, bool, f64, f32, fixed decimals) over one template, so a program carries only the formatting its lists use; the runtime's object count test rose to 14.
- Planted bugs caught: 14 of 14, among them a full buffer dropped unwritten, the last three one short, and an i8 read unsigned.

### `for-in-list` (Dec 12 2026)

- The user chose a list that can't change size inside a loop over it, refused while compiling (Rust's way), over looping over it as it was (Go, Swift: a hidden copy here) and visiting new elements (Python, Julia: the length read every round) ([research](research/LIST_LOOPS.md)).
- The loop reads where the elements are and how many once, and each round loads the element at a hidden counter with no index check: nothing inside can change the length. Whether LLVM vectorises it waits for the benchmark, as nothing prints LLVM's code yet.
- `append`, `reserve`, `clear` and `shrinkToFit` are refused, `reserve` and `shrinkToFit` too because they can move the elements; replacing a list variable was already `not-built-yet`. Changing an element stays allowed, read when the loop gets to it.
- Planted bugs caught: 5 of 5, among them the counter never stepping (caught by the test's 10 s limit), one element too many, and a waiting list left unsettled.

### `split-cheat-sheet` (Dec 12 2026)

- The cheat sheet reached 8,187 of its 8,192 bytes, with the list loop's row still to add. The user chose splitting it over a bigger budget: `.claude/rules/caracal.md` is now an index, loaded whenever Caracal is written, of five topic sheets in `.claude/cheatsheets/`, each read when its topic comes up.
- The sheets live outside `.claude/rules/`, because a rule file there loads on its own. So the docs check names any sheet the index doesn't link, which would otherwise never be read.
- Each sheet is budgeted at 4 KB and read as a rule (long prose lines, paths checked). The 8 KB special case is gone. Every row and paragraph moved whole by a script, checked by comparing the old rows with the new.
- The repeat check caught the same preamble in all five sheets; the index says it once now.

### `list-example` (Dec 12 2026)

- `examples/bounce.car`: a ball's bounce heights appended until below 1 cm, printed, then looped over to add up its path, 45.512 m against the endless series' 45.556 m.
- Its list leaked, as freeing after last use is the next step, and the examples test failed on the leak report. The user chose freeing it by hand (`clear`, `shrinkToFit`) for now; taking that out is under the freeing step.
- A constant named `keep` was refused with "expected the const's name": `keep` is a keyword, and the message doesn't say so.

### `plan-review-gaps` (Dec 12 2026)

- An outside review of the roadmap found five gaps, all real when checked against the docs; the user chose a line for each, every one researched before it is decided.
- Threads come before `shared`, not before phase 6 as the review said: whether a `shared` count must be safe between threads changes how it is built. Reading files waits for text and `try`, so it opens phase 8.
- The review held that a fast, reordered `sum` can't repeat exactly; lanes in a fixed order can, so that is a third choice to research.
- A type's own cleanup left the freeing step for phase 5: how it is written isn't decided, and no type needs it yet.

### `free-after-last-use` (Dec 12 2026)

- A list's last use is found on the checked program, in `src/program/`, not in lowering: moves will ask the same question of the checker.
- One walk back is enough, loops included: a list made before a loop and used in it is needed by every round, and the walk forward has already noted which those are. Once a list variable can be given a new list inside a loop, that note needs another look.
- Freed on every path: the branch that never uses a list frees it at its start, and an `if` without `else` or a skipped right side gets a block of its own to do it in.
- No program leaks any more, so the leak report's tests build with the new setting `freeLists` off. The list tests run with it on, so a checked heap now tries the freeing in each of them.
- Measured: one function with 2,000 lists, each in its own loop and `if`, lowers in 25.0 ms against 20.9 with `freeLists` off, and LLVM at `-O0` takes 305 ms against 255, for the code the frees add; 200 lists in loops 40 deep lower in 36 ms against 33.
- Planted bugs caught: 14 of 14, after one was missed (a loop body that always returns, now tested) and one that crashed the compiler was planted again more gently.

### `plan-change-skill` (Dec 12 2026)

- The user asked for their Witcher4Lore skill `plan-change` here, used every time the plan changes or a new feature is planned: the ask restated, decisions looked up, contradictions and everything touched listed, then presented, nothing built until they agree.
- Changed for Caracal: it looks through `docs/design/` and the roadmap, and adds the research (rule 2), what the cost grows with (rule 8), one decision at a time (rule 1), and going back to the plan when building shows it wrong.

### `keyword-as-name` (Dec 12 2026)

- The first plan through the `plan-change` skill. Trying 16 lines first showed the gap was wider than `const keep`: none of them said the word is a keyword, and `last := 3` talked of list positions.
- The help depends on the token after the word. Without that, a feature not built yet, `import math` or `mut xs[1]`, would be told its keyword can't be a name.
- A try of odd lines found what the tests hadn't: `const := 4` blamed `const`, though the name was missing, and an interface's field got no help. Both fixed and tested.
- Planted bugs caught: 9 of 9, one only after its test line was made stricter.

### `plan-looks` (Dec 12 2026)

- Planned with the `plan-change` skill before any code. The roadmap had the order wrong in two places: lists hold only numbers and bools, so there was nothing to look into, and the path rule came a step after looks, so `ps.append(...)` could have moved the list under one.
- The user decided that a loop's variable can't change without `mut`; asked what the other choice did, the example that settled it was a `print` inside the loop showing the changed copy while the list stayed the same.
- Bools in memory moved up: structs holding one are about to be copied in and out of lists.
- Passing a list to a function had no line of its own, though the particle box will want it.

### `bool-byte` (Dec 12 2026)

- One place turns a bool into its byte and back (`store`, `load`), with intervals' and ranges' flags, which lie in memory as bools do.
- The test walks the LLVM code of one program using bools everywhere and counts what is stored as a bare bit: 48 before, 0 after. A second test runs it, as the values must stay the same.
- Planted bugs caught: 5 of 5, one (a range's direction) by a loop that never ended.

### `struct-lists` (Dec 12 2026)

- Changing `ps[i].x` makes the element a hidden local whose slot is its place in the list, so writing a part, `mut` methods and a struct's checks needed no second version. `p := mut ps[i]` is to be the same local with a name.
- A large struct read from a list is an address into its block, which brought two dangers numbers never had: the list freed before its element is used, and `ps.append(ps[0])` reading the block that growing has just freed. Both are tested on the checked heap with every struct by address.
- Found by a test of where the free goes, not by running programs: `bs[0].grow()` as the list's last use freed it just before the call.
- The list of every instruction's operands was kept twice, for frees and for large values; now once, in `operands.h`.
- Planted bugs: 6 of 8 caught at first. The two missed were gaps in the tests (elements written while the list moved were never read; every nested part changed was the first), now closed.

### `docs-only-suite` (Dec 12 2026)

- The user asked whether a docs change needs the whole suite. It doesn't: `docs/learn/` is the only docs folder a C++ test opens or the build embeds, found by grepping the tests and CMake files.
- The script decides, not Claude, and from the whole branch: the last commit alone would miss code committed before it.
- On `main` everything runs: a doc being edited there would otherwise hide code nobody tested.
- The user's rule with it: a mistake a compiler refuses counts as fixed, so two lines at 3 moved to the fixed file, taken names and error values without a message.
- Planted bugs caught: 8 of 8.

### `decide-struct-list-print` (Dec 12 2026)

- Planned with the `plan-change` skill. The roadmap line held two questions nobody had asked: the layout, and that the cut past 1000 elements, decided for numbers, would let a list of structs flood the terminal.
- Trying the printed form as code showed that Caracal refuses a comma after the last element, `[1, 2,]`, so the printed form ends without one. No decision says why it is refused.

### `print-struct-lists` (Dec 12 2026)

- The runtime lays the list out and the compiler's function per type only gathers text, so the 80, the 50 and the writing are in one place for every type.
- One line is tried in the buffer itself and kept if it fits, so a short list is gathered once; a long one gives up after a line's worth, whatever its length.
- Which runtime function prints a value (signed, unsigned, bool, f32, f64, fixed digits) was decided in two places and would have been in three; now `printedKind` alone. The minus sign's code, in two files, is `writeSigned`.
- Measured (release, built and run by `caracal run`): a million structs of two decimals with `all = true`, 47 MB, in 0.24 s.
- Planted bugs caught: 12 of 12, one only after a test was added: a try that overflowed the buffer, forgotten, shows only if the text ends just after the buffer was emptied.

### `looks-that-change` (Dec 12 2026)

- One question was open, when a struct's `check` runs for a change through a look. The first explanation was too long; a shorter one, then an example of a wrong value spreading before the last use, settled it.
- A field's look is no address but the place itself, as if `ball.velocity` were written out. So the checks of every struct holding the part, the overlap rule and the kept-variable warning worked through it with no code of their own.
- The path rule and the lost-change warning are one question, "is it used after this?", so one walk answers both. Its branches and loops came out of `changed_since.cpp` into `follow.h`, shared; a list's frees keep their own walk, which goes backwards and needs a place on every path.
- The rule "nothing on its path is replaced" refuses `ball = Ball(...)` while a field of it has a look, even where the struct is small and it would do no harm: one rule for big and small.
- `fail_keyword_as_name.car` lost a message: its `z := mut xs[1]` is Caracal now.
- Tests 914 to 925 and four message files. Planted bugs caught: 13 of 14; the one missed, looks out of reach kept open, costs only time.

### `suite-before-merge` (Dec 12 2026)

- The user asked whether every change needs every test. The whole suite took about 70 s (925 C++ tests, some 55 s), mostly repeating tests a commit could not affect; `main` is as safe with one full run before merging.
- The price: a surprise break shows only at the branch's end, and its commit must then be found.
- Left out: a script picking the tests from the changed files. Nearly every test goes through the whole compiler, so it would pick almost all of them or miss the surprising breaks.

### `list-moves` (Dec 12 2026)

- Planned as lists of lists; the plan found that `grid.append(row)` is a move, so a grid can't be filled in a loop without them. The user chose moves first.
- Rust keeps a hidden flag where only some paths move a value. Here the move leaves an empty list behind, and a free already skips a list without room, so the room is the flag, and the walk that places the frees needed no new rule.
- Use after a move is the looks' question, "is it used after this?", so it became one more kind of event in their walk.
- Found by trying odd programs, not by the tests: `a, b := xs, xs` left `b` empty without a word, as both names are read before the first move. The move now counts as a use itself.
- `noteTarget` took an instruction's number for a local's when an element was the target; harmless until lists' names were noted, fixed on the way.
- Tests 925 to 934 and two message files. Planted bugs caught: 13 of 13, one planted again as it had not compiled.

### `list-replace` (Dec 13 2026)

- The last session's idea was to free the old list at the `=`. Planning dropped it: a big list would then be held past its last use, against the user's rule. With the last-use walk knowing that `=` starts a new list, the old one is always gone by then, and lowering needed nothing.
- The walk kept a list used in a loop for the whole loop. It now asks what a round needs from before it, by a second walk back, so `row = ...` at a round's start no longer holds the last round's list.
- Found by the tests before any code: several variables on one line skipped the "isn't built yet" check, so `a, b = b, a` on lists compiled and freed a block twice. And `moved, first := zs, zs[0]` with a large struct could read freed memory: a move now counts as a change of its list, so the struct is copied first.
- A use is noted as moved where it is taken, not where it is stored, or `a, b = xs, xs` would leave `b` empty in silence, as `:=` once did.
- Checked with 2000 random programs of moves, swaps, loops and early exits on the checked heap, their output compared with Python's: all alike.
- Tests 934 to 941, and two message files. Planted bugs caught: 11 of 11; a twelfth, freeing what only exists inside a loop, crashed the test program instead.
