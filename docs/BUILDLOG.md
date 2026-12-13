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
| [buildlog/phase-4-part-5.md](buildlog/phase-4-part-5.md) | 4, ownership and structs: `research-lists` to `plant-words`, Dec 11 to 12 |

---

## Phase 4: Ownership and structs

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

### `lists-of-lists` (Dec 13 2026)

- The user chose A, the rule lists of structs have, over numpy's always a row a line. The maths grid `d[i, j]`, a type of its own, may still print as a table.
- A row read is a look where it lies, never the three numbers copied: a copied label would go stale when the row grows. That one choice made `for row in mut grid`, `grid[0].append(5)` and `r = [1]` work with the code looks had.
- Which list a look or a loop is in is now a variable and a depth, without positions, so two rows of one grid count as the same. The overlap rule's step, which compares positions while running, can loosen it.
- A list put in a list needed no new kind of move: the walk that places frees only had to learn that such a list is the outer one's.
- Found by the related tests, not the new ones: asking where a loop's list lies read a written list's empty number; the library's bounds check caught it.
- Checked with 800 random programs on grids against Python: all alike, nothing leaked.
- Tests 941 to 951, and two message files. Planted bugs caught: 14 of 14, one planted again as it had not compiled.

### `random-programs` (Dec 13 2026)

- The last two branches each had a throwaway script making random programs; this is both as one tool. Python is the other side, as there is only one Caracal compiler to compare with.
- The user chose that the suite decides when it runs, not Claude. Of the last 40 merges 18 would have run it, and one changed the compiler without needing it, so choosing by hand would have saved almost nothing.
- Eight at once make 43 programs a second against 8 one at a time; 1000 take about 24 s, the same with a debug compiler.
- Cutting a failing program down first stopped early: "3 blocks" never freed became "1 block", which counted as another failure. What the heap tells is now compared up to its first number, and a leak in 30 lines came down to 5.
- 2000 programs alike on today's compiler. Three bugs planted in the compiler: a list not freed where an `if` is skipped failed 276 of 1000 programs, one freed too early in a loop 405, a grid's first row left behind 500.
- Ten bugs planted in the tool: 9 caught, the tenth after a test was added (cutting could slide into another failure).

### `aligned-grids` (Dec 13 2026)

- Lined up was recommended as the default; the user chose plain, as a print is mostly a quick look, with lining up asked for.
- Gathering twice with the same functions needed no new code per type: a first pass that writes nothing measures.
- The widths of a very wide row can't come from the program's heap: a block made and freed behind the checked heap's back would lose its poison, and later look written after it was freed. So they take pages straight from the system, and only past 1000 columns.
- The random programs print aligned grids too, against a layout written in Python.
- Found on the way: `[[]]` with its type written out is refused (ROADMAP.md).
- Tests 951 to 958. Planted bugs caught: 10 of 10, one planted again as it had crashed the checker; an eleventh, hidden rows measured too, did not compile and would only have cost memory.

### `grid-corners` (Dec 13 2026)

- The user chose corners: any list inside another is cut past 50, the limit its rows had. The flag saying what a row holds went, as the limit no longer depends on it.
- Found by writing the test's expected text: a cut row's last numbers, counted as columns 4 to 6, pushed whole rows below apart for nothing. They have columns of their own now.
- The random programs got a statement of its own for long rows: added to another, none of 500 programs printed one; now 166 do. A new statement is worth counting in what is printed, not only in what is made.
- Planted bugs caught: 4 of 4; a fifth crashed the test program instead.

### `cache-cleaning-race` (Dec 13 2026)

- Found by the random programs, 3 of 1000 in one run: eight `caracal`s start at once on an empty cache, one cleans it, and a file it has listed is renamed before its time is read, which stopped it with "the cache can't be used". Anyone starting two programs at once could meet it.
- A test with a thread busy in each of the cache's folders failed every time before the fix, 6 of 6. After it the test hung, taken at first for too many rounds; a debugger showed its threads in `std::filesystem::remove_all`, which in libstdc++ 16 never ends when another thread deletes the same folder meanwhile (a 50-line program hung 3 of 3, within 12 rounds).
- The cache used it too, so two `caracal`s cleaning at once could hang for good. Its own `deleteAll` goes through a folder once. Tests 958 to 960. Planted bugs caught: 2 of 2, the hang only after a test of its own, with both cleaners starting at the same instant.

### `waiting-rows` (Dec 13 2026)

- `grid.append([0, 0])` then `[1.5, 2]`, and the same for tuples, rows inside rows and replaced ones; the user's choice the session before.
- A tuple's parts have types of their own, so "waiting or settled" wasn't enough: a list now knows its elements part by part, and `(0, y)` settles only the second. Settling on the first tuple with a typed part was dropped: `path.append((0, y))` is how a path starts, and its next `(0.5, y)` would have been an error.
- `[[]]` was refused before its written type was looked at; it now waits for one as `[]` does.
- Found: `[(0, 1.5), (1.5, 0)]` in one literal is refused, as a literal takes one of its elements' types; on the roadmap.
- The design's `lists.md` was full, so printing moved to `list-printing.md`.
- Planted bugs caught: 9 of 9, after one that changed a type was replaced; 200 random programs, now with waiting grids, print what Python prints.

### `waiting-row-changes` (Dec 13 2026)

- `grid[0][1] = 2.5`, `points[0].x = 1.5` and `rows[last].append(x)` leave the list waiting, at any depth: the user's choice, so a grid of zeros can be filled in.
- What is known of a list now covers the list itself, not only its elements, so a place in it is one path from the variable. The list, its rows and its tuples had three ways of being retyped; they have one.
- Changing a row makes a nameless look at it, whose type is settled with the list's.
- `[(0, 1.5), (1.5, 0)]` in one literal: written tuples and rows share their types part by part when no element's own type fits all.
- Planted bugs caught: 11 of 11, one only after a test was added: every part of the written tuples had ended up a decimal, so parts mixed up looked the same.
- 1000 random programs, now changing numbers inside waiting grids, print what Python prints. The first run had failed 135 on an old release build (MISTAKES.md).

### `random-programs-build` (Dec 13 2026)

- The random programs tool builds `caracal.exe` before it runs, the user's choice at a mistake's third time; a failed build stops it. Programs tried by hand still rest on building first.
- Planted bugs caught: 4 of 4.

### `struct-list-fields` (Dec 13 2026)

- Structs and tuples hold lists, at any depth, and lists hold such structs. The user chose that a list can be taken out of a field not used afterwards, Rust's way, over always asking for `.copy()`.
- A move, a look and a last use now name a place, a variable and the path to one of its parts, instead of a whole variable: `ship.points` moved leaves `ship.name` usable, and a look into one field leaves the others free to change.
- Found: `print(xs, [xs])` printed `[]` on `main` too, as `xs` was read after the list had taken it; now an error.
- Planted bugs caught: 19 of 19, 14 at first. Two plants were badly written; three showed gaps in the tests: a look outliving its struct's last mention, a look into a field's replaced list, and a nameless struct's place in the frame ending before its lists are freed.
- That last one can't be seen by running a small program: LLVM keeps its structs out of the frame, and the program came out the same with the bug and without. The user chose a test that reads the code before LLVM's optimiser over a program too big for it to simplify, which a newer LLVM could quietly make useless.

### `if-looks` (Dec 13 2026)

- `row := grid[0]` in one branch and `row := grid[1]` in the other: `row` lives on after the `if`, as a look at the one picked. The user chose that it only reads where one branch has a list of its own, over an error asking for `.copy()`.
- Each place it may lie in is protected, and after a change only the checks of the struct picked run, so the program keeps which branch ran where a check needs it.
- Found, all in `main` before: a list named in every branch of nested `if`s was freed twice, `[p][0] if c else q` crashed the compiler, and a name wrong in one branch was told again after the `if`.
- Left open: `w := []` in a branch, its type known only from another branch or after the `if`.
- The random programs make such looks. Bugs planted in the last step: 6 of 7 caught by 300 of them, the seventh, about a value read before a change, by two ordinary tests.

### `lists-in-branches` (Dec 13 2026)

- `w := []` in one branch takes its type from another branch or a line after the `if`: the user's choice, so the rule for waiting lists is the same with and without an `if`, over the `if` settling it at its end.
- Found while trying programs for that decision: `[0]` and `[1, 2]` in two branches, then `append(2.5)`, printed `[5e-324, 1e-323, 2.5]`, and with a `u8` corrupted the heap; in `main` since `[]` first waited.
- The branches' lists become one, settled together. Where that would change numbers written in a branch, it waits until the name is used after the `if`, so `[1, 300]` and `[0.5]` only named alike print as before.
- Planted bugs caught: 12 of 12, three only after a test settling on a `u8`, as f64 and i64 are equally wide.
- The random programs make such lists, settled by a decimal, an i64 or a `u8`.

### `question-first` (Dec 13 2026)

- A value chosen on one line is `if c then a else b`, no longer Python's `a if c else b`. Found while explaining `p := mut xs[0] if c else mut xs[1]`: the user couldn't make sense of the order, and nobody had asked them about it on Dec 8, when it was taken from Python along with its brackets.
- The checker no longer jumps around in the tree: the parts are written in the order they run.
- A line starting with `if` is a choice when a `then` comes before any `:`, so a function's one value may start with it.
- `then` is a keyword now; one test had a function named so.
- The rule that a sum in the first value needs brackets stays, though with `then` and `else` round it, it reads only one way; dropped right after (`bare-first-value`).
- Planted bugs: 9 of 12 caught. Two of the others changed nothing a program or a message can show; the third crashed the compiler instead of failing a test.

### `bare-first-value` (Dec 13 2026)

- `if won then 10 + 5 else 0` needs no brackets: between `then` and `else` it can't mean two things, the user's reason, though they find it slightly less readable. The parser lost a check and its message.

### `decide-mut-on-each-side` (Dec 13 2026)

- Where `mut` goes when a look is chosen on one line: on each side, as in the long `if`. Nothing built yet.

### `looks-on-one-line` (Dec 13 2026)

- Lists, rows and `mut` looks chosen on one line. A choice given to a name runs the long `if`'s own code, a definition on each side and the join after it, so only the parser and checker changed: no new instruction, nothing in lowering or freeing.
- With no name the choice is a nameless look at both sides; moving it empties whichever place was picked, so the other list is still freed by its own variable.
- Found by the new tests, there since `if-looks`: in a loop, a side with a value of its own didn't end the last round's look, so a fine second look into the list was refused. A branch's definition now starts its name afresh.
- A struct field's default, `points: List[f64] = if c then [1, 2] else []`, needed the written type passed on in both places defaults are checked.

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
