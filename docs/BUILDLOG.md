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

---

## Phase 4: Ownership and structs

### `error-receipts`, step 1 (Dec 9 2026)

- The user chose Strict: every error value carries a receipt, with no IOU, after three error values came with no message. Rust's `ErrorGuaranteed` was the model ([research](research/ERROR_RECEIPTS.md)).
- A copy's message waits until every copy is checked, so its receipt is a promise to the collector: kept by telling it, or dropped only for another receipt. An assert at the end catches one left owing; a planted forgotten drop fired it at once.
- What used to be "true" for "told already" (`failedWhereWritten`, `brokenDefaults`) now holds the receipt of that message, so a skipped copy message points at the one that covers it.
- A scratch copy's mistake inside a default used to be dropped in silence; it is now covered by the default's receipt, or told if the default's check told nothing. No test's messages changed.
- Planted bugs caught: a public receipt constructor (the build refused it), a promise never cleared, a covered error never dropped.
- Found on the way: the new tests-after-build hook blocked `build && tests | tail && tests`. A pipe after a test no longer counts (MISTAKES.md).

### `error-operands` (Dec 10 to 11 2026)

- Every error operand is made by `Operand::broken`, every broken name by `Binding::broken`, each taking a cause: a receipt, or `Unknown` in a body nothing called or checked where written. The lexer's error tokens and the parser's failed lines hand theirs to the checker. The docs check refuses any other making.
- Re-measured at about 150 places, not 78; the user kept Strict over a one-hour check at the end of the run. The "unknown" mark was taken from the user's "keep going".
- Places told later, a struct's `implements` and a bare struct's condition, give a promise at the use, kept or dropped by that place's check.
- Silent bugs the receipts found, each now told: `fill(3)` leaving out a default needing a `T` nothing gave built and printed nothing (`blank-default-unknown`, the user's choice); a field's default reading a name also the script's (`ambiguous-name`, the user's choice).
- Found reaching the throw for a copy too deep met by an interface's fit: a scratch copy's mistake was taken as covered by its own message, so a helper's `x + true`, called from another function checked where written, went untold and the calling line vanished. Older than this branch; one test program held such a mistake unseen. The fit's case is now a misfit.
- Found trying shapes by hand: the conversion had broken two things no test covered. A guard moved behind a lookup read past the type table (crashed only on debug, whose bounds checks the release suite lacks), and a default calling a function with no `->` stopped the compiler. A default giving nothing to an interface was told twice.
- One throw left, a fit asked of nothing: unreachable until blanks in a function's type are built (ROADMAP.md).
- Tests 786 to 791, on release and debug. Planted bugs caught: a scratch copy's mistake covered again, the fit's throw back, the default's call reading an unchecked copy, `isValue` asked twice; the lost guard crashed the debug tests.

### `unknown-types` (Dec 11 2026)

- A type that couldn't be worked out was `nothing`, or empty, its cause fetched from beside it; the session before, such a `.value()` stopped the compiler. The user chose Rust's way: `Type::error` and `Type::unknown`, made only by `BrokenTypes::make` from a cause, which `causeOf` gives back ([research](research/ERROR_RECEIPTS.md)).
- A receipt is empty, so the error type needs no per-type record: the first receipt kept stands for all. The docs check refuses any spelling of the two but a comparison or a `case`, stricter than for operands, as a type is a whole value.
- Converted: parameters' and fields' types read wrong, a field holding its own struct, written and worked-out return types; `brokenReturn` and `returnUnknown` went. Messages unchanged.
- Left: broken locals keep their map, guarded where made; untyped stand-ins stay `nothing` with `unknown()`, no reader fetching a cause beside them now.
- Found, older than the branch, each a second message from one mistake: a field holding its own struct was asked for at a call ("`link` is missing"), and a base case that was a mistake also told "calls itself before any `return`".
- Tests 791 to 793 and three message-file cases. Planted bugs caught: both cascades back, and a broken field's read keyed on `nothing` again, after adding a read through a parameter, which no test made before.

### `decide-checked-values`, `decide-outside-methods`, `decide-calculated-fields`, `research-own-maths-functions` (Dec 11 2026)

- Decided only, not built: a struct's `check` line, run after every build and once each change ends (its line, or a `mut` method's return); methods only inside their struct; a calculation always with brackets. Each was the recommended option.
- The user asked whether a re-check costs speed: one test per write, only for structs with a `check`, but in a hot loop it may block vectorising, as overflow checks may; the benchmark step measures it.
- "Methods added elsewhere" took three tries to explain: abstract words ("extensions", "retrofit an interface") lost the user; two files, a friend's `Square` and your `game.car` wanting `s.area()`, landed. What a method is needed explaining first.
- The `check` rules made structs.md pass 20 KB, so they moved to their own topic, design/checks.md. The cheat sheet's closing reminder went for room; docs.md holds the same rule.
- Research for teaching `sqrt` and `abs` your own type: Python's and Mojo's hooks, Julia's methods, Rust's and Swift's library traits; Swift dropped free `exp(x)` over type-checking speed.

### `decide-own-maths-functions` (Dec 11 2026)

- Decided, not built: `sqrt(d)` on a struct calls the struct's `sqrt` method, the recommended option. Asked first in abstract terms with no answer; asked again starting from a `Dual` the user would write, it landed at once.
- Researched `x.f()` finding a free `f(x)` (METHOD_CALL_SYNTAX.md): plain UFCS would reopen the Dec 11 rule that imports never change what `s.area()` means; Cargo's semver guide states the silent hijack outright.
- Decided, as recommended: a dot calls only the struct's methods. A pipe `|>` waits for lists, where long chains would show.
- Decided: a struct changed through a plain function's `mut` parameter is checked when it returns. The first wording (a plan plus the question) lost the user; one function moving `low` and `high`, and the moment between its two lines, landed.

### `build-check` (Dec 11 2026)

- A struct's checks are one more copy of the struct, its fields its parameters (`makeCheckCopy`), so a check reads them bare by the defaults' own machinery and a failure gets its frame, `Bounds.check`, from the call stack already built. Called after every build with the built fields; the check itself is `Op::checkHolds`.
- Text isn't lexed yet, so a check's message is refused at the comma; a struct with a blank waits too.
- Found writing the tests: `parameter-cant-change`'s help offered `count: mut f64` on a field, where `mut` is refused; a check gets a message of its own.
- Six bugs planted, six caught. My own test slips: `Range` is built in, `by` is a keyword.

### `check-after-changes` (Dec 11 2026)

- One helper, `checkChanged`, walks the changed part's path and calls each struct's checks, innermost first, reading the fields where they lie: hooked into a field's write and into each `mut` argument after its call. A local passed by address is skipped, which gives the user's "checked when the function returns" for nothing extra.
- `a, b = ...` changes whole variables only, so it needs no check of its own yet.
- A test first missed the order (the inner change broke only the inner check); changed to break both, then planted.

### `check-in-generic-structs` (Dec 11 2026)

- A struct with a blank gets a check copy per kind, made by its first build, and one scratch copy where written, so a mistake in a check is told once about `T` however many kinds are built.
- Found by the test: a written `Pair(3, 1)`, which waits for the kind it meets, was made as a bare tuple and skipped its checks; it now goes through `buildStruct`.
- Seen: a `T` in a check that isn't a bool gets the help "compare it, as in `low != 0`", which a `T` can't do; told to the user, not changed.

### `own-maths-functions` (Dec 11 2026)

- The user chose G: every one-input maths built-in looks for a method, not only `sqrt`.
- One branch in `callMaths` (`ownMaths`): a struct's method found by name and called as `d.sqrt()` would be, so `mut`, missing arguments and copies are the methods' own. A `T` finds the one its interface asks for, as `x.sqrt()` does, through the placeholder's stand-in struct.
- Without one: a struct keeps `mismatched-types` with a help naming the method; a `T` gets `not-asked-for`, as a missing operator does.
- Left for later, on the roadmap: a maths built-in passed as a value, `apply(sqrt, d)`, still takes numbers only.

### `decide-function-type-blanks` (Dec 11 2026)

- Decided, not built, each the recommended option: a `T` in a function's type may stand for nothing (`timeIt(greet)`), and a call's unnamed functions are checked after its other arguments (`apply(x => x * 2, 3)`).
- Research (BLANKS_IN_FUNCTION_TYPES.md): rustc's `check_argument_types` checks closures in a second pass, read in its source; C++'s `void` not being a value is the known pain, the Regular Void proposal.
- The user asked what `timeIt[T](f: () -> T) -> T` means: the first line needed reading piece by piece before the choice could be made. Next time, explain a function type's notation before asking about it.
- Asked why C++ doesn't do either: it never types a lambda from where it's used, so the question doesn't arise; its way is Caracal's untyped `apply(f, x)`.
- Found while planning: `Type::nothing` also means "a `T` not worked out yet", so nothing as a `T` needs a type of its own.

### `function-type-blanks` (Dec 11 2026)

- A `T` in a function's type is read as any written type; at a call, the other arguments settle what they can, then each function without a type is called with its settled inputs and what it gives settles the rest, again while one settles more (the user's P). A blank already settled stays: a function's other answer is a mistake, never a second guess.
- Nothing as a `T` (the user's M) is a type of its own, `BuiltKind::nothing`, an empty LLVM struct: `Type::nothing` already meant "a `T` not worked out yet" in `blankTypes`, so reusing it would have mixed the two.
- `reportUnusedBlanks` looked only at parameter patterns, so `made[T](f: () -> T)` was "no parameter is a `T`" until signatures counted.
- Messages read and reworded: "nothing doesn't implement `Adds`: `+` isn't defined for nothing and nothing" became "`greet` gives nothing, so `T` is nothing, which doesn't implement `Adds`"; `print(x)` names `x`.
- The lesson went to 13, blanks, not 9 as planned: lesson 9 comes before `[T]` is taught.
- The formatter split a long help string into a dozen literals; a raw string keeps it whole.
- Tests 806 to 810 and a message file. Seven bugs planted, seven caught; the "settles nothing" plant hung the compiler only because it still said it settled more.

### `close-structs`, ownership's decisions for lists (Dec 11 2026)

- Structs ticked closed: the one question left, whether a printing hook is lent through `use`, waits for that hook.
- Five ownership decisions, each the recommended option (`decide-cleanup-time`, `decide-element-names`, `decide-two-elements`, `decide-big-swaps`, `decide-path-rule`): memory freed after its last use, visible cleanup at the block's end; a named element a look, `mut` to change it; two looks checked as calls; the swap line on anything; the path rule.
- The user asked for an integration loop under the window and look options before choosing; it showed the window's trap, a struct turning small silently copying, and V's own gap, a small copy changed and lost, closed by a warning.
- Keep-alive windows (numpy, Go) were weighed against the path rule: a counter on every list for a rare case.
- The cheat sheet's two rows on slices and `b := a` became one to fit its 8 KB budget.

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
