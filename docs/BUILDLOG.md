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
| [buildlog/phase-4-part-6.md](buildlog/phase-4-part-6.md) | 4, ownership and structs: `print-list` to `list-moves`, Dec 12 |

---

## Phase 4: Ownership and structs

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

### `clean-merge-hook` (Dec 14 2026)

- A hook refuses `git merge` and `git push` while any file is uncommitted, new files too: a mistake at 3, the user's go. A commit joined by `&&` before them passes, as a failed one stops the line; so do `merge --abort` and deleting a branch on GitHub.
- It can't see a commit sent beside an edit another hook refused: the files are then clean, only less changed than meant. That part stays in MISTAKES.md, to be remembered.
- Planted bugs caught: 6 of 6.

### `change-places` (Dec 14 2026)

- Planning the swap of big elements showed that no element or field could stand on the left of such a line at all, numbers included; so small values came first, and the roadmap's later line on tuple parts with them.
- The user chose the old `i` in `i, xs[i] = 1, 99`, as Go, over Python's new one. It cost nothing to build: a position is worked out as the line is read, before any write.
- Planted bugs caught: 8 of 8, after one was missed and got its test: the first value settling the list as decimals, the second then written as a whole number.
- What could break a program is an element whose list the same line frees or moves away; both are refused. Two positions that meet only as it runs keep the last value.
- `assignElement` and `replaceListElement` ended in the same lines twice; both and the new code now share `writeElement` and `checkElement`.
- Known, older than this branch: a line that can't be read makes its names count as broken in the whole script, so other mistakes with them are told only once it is fixed.
- The user asked why "Ownership's open questions" was still open with every line ticked: what was left stood only in DESIGN.md. Listed there first, then, as the user pointed out, moved each to the step that needs it: a step's place says when it is due.

### `place-open-questions` (Dec 14 2026)

- Every question in DESIGN.md's "Still open" now has a "Decide" line at the roadmap step needing it, and the list there is grouped by those steps. Until now they were found only by whoever read DESIGN.md, and five of ownership's had been missed so.
- Reading them against the roadmap found decided things with no step at all: slices, and comparing, searching and sorting lists. Both got one.
- Open questions kept only in other files joined the list: hashing a struct, a list of mixed types, a field's type from its default, building a struct with a private field, the maths grid's name, warnings of a cached program.
- Questions no step needs (five) share one step before `caracal check`; those about how code is written wait for the formatter, which has to write them one way.
- Two remarks called open what was decided on Dec 11 and 12: a calculated field (embedding.md), changing a loop's variable (checker.md). Both corrected.

### `swap-big-elements` (Dec 14 2026)

- One new instruction, `swapPlaces`, takes two addresses. Reading both before writing either makes `i == j` harmless without a test for it, and nothing is ever freed or left empty.
- The hard part was seeing that both sides name the same places: `rows[j], rows[j + 1] = rows[j + 1], rows[j]` is what every sort writes, so sums of the same names now count as one position. Calls changing two elements gained from it: `collide(ships[j + 1], ships[j + 1])` is told while compiling.
- Pairs are found anywhere on the line, not only on a line of two, as solving equations trades two rows of a matrix and two answers at once.
- Found while planning: `rows[i], rows[0][0] = [3], 4` on a list still waiting for its type compiled, and wrote the 4 in the row it had just freed where `i` was 0. Now an error, as for other lists.
- To refuse what only looks like a swap, a list given to an element beside other changes had to be checked, and then it could as well be built: `grid[0], n = row, 5`.
- The random programs write the trade with fixed positions for Python where the line also changes the position, as Python uses the new one.
- 5000 random programs alike. Planted bugs caught: 15 of 15, two after a test was added (two sums sharing one side; a large struct read from inside what is traded).

### `list-parameters` (Dec 14 2026)

- A list is three numbers, so a function that only looks gets them as any small value. Freeing needed no change: only what a variable is given makes it an owner, and a parameter is given nothing inside its function.
- One leak was found while reading the code, before it could happen: the hidden function that fills in left-out defaults was taken to keep every list it is given, true for a struct's, not for `scaled(xs.copy())`.
- Two of the overlap rules meant for `mut` lists were already needed: an element is small enough to change today, so `refuel(ships[0], ships)` and `show(ships, bump(ships[0]))` came within reach the moment lists could be passed.
- `print(ships, bump(ships[0]))` compiled before and printed the changed list. It is an error now, as `print` is a call that looks.
- Two rows picked by position, `fleets[i][0]` beside `fleets[0]`, need a check while running; left to the step where a list may be changed, which needs the same one.

### `taken-names` (Dec 14 2026)

- The syntax sheet had the keywords Python lacks and said "Python's spellings" for the rest; the built-in names were nowhere. Both stand there in full now.
- Compared by reading the compiler's source, not by a test calling the compiler: the docs check runs at every commit and needs no build. Its weakness, a list one day written another way, is why a source giving no names fails.

### `mut-lists` (Dec 14 2026)

- Passing the list needed almost no code: a `mut` parameter is already an address, and `append` writes through it. The work was in what else the line or the function still holds of the old list.
- Until now nothing inside a line could resize a list, so a position was looked up once and used after the rest of the line had run. `xs[0] = grow(xs)` would have written to a freed block. Looking it up again was weighed: Python does, but which `xs[last]` is meant then depends on an order nobody sees, so it is an error, as `show(xs, grow(xs))` is.
- A large struct read before such a call was copied already: a change through a list's address counts as one anywhere in the list.
- The caller trusts only the function's first line, as for `keep`. A loop calling a function that never grows the list is refused too; its message says "may change".
- A list and a part of it are told by their types, which always differ; two of one type are compared as any two places.

### `changed-before-kept` (Dec 14 2026)

- `pair := (xs, grow(xs))` gave the changed list in silence, while `show(xs, grow(xs))` was an error. One check in `mayOwn`, which every way of putting a list in something goes through, made them one rule.

### `mut-new-list` (Dec 14 2026)

- A variable's old list goes after its last use, often before the `=`. A `mut` parameter's can't: the caller owns it, so it lives until the `=`, and is freed there, as a row replaced through a look already was. One question, `holdsAnothers`, now covers both.
- `a, b = b, a` would have needed moving a list out of the caller's variable, the next step. The exchange made for two rows does it without, so it came along.

### `mut-move-out` (Dec 14 2026)

- Nothing new for the program that runs: a move already leaves an empty list behind, here in the caller's variable, and the `=` frees that for nothing. The work was one question to the walk that finds uses after a move: can the function end while the list is still gone?
- Asked where a `return` stands, not noted at each: a function that moves nothing out pays nothing.
- Told at the move, not at the `return`: the copy that would fix it goes there, and one move may miss several ways out.
- Errors that travel up to the caller aren't built; that step must count each as a way out.
- 2000 random programs alike. Planted bugs caught: 8 of 8, two of them after a test was added; a ninth, which changed nothing, showed a check that was never needed, taken out.
- Tests 1 more, and a message file.

### `rows-apart-while-running` (Dec 14 2026)

- Comparing the part's address with the list's block was weighed: it works one list deep only, and deeper it would have to walk every row. Going out from the part to the list as deep as the whole takes one comparison at any depth, and needed no new instruction.
- Where the lists lie is compared, not where their elements do: two empty lists have no elements, and a test build keeps another number in that place.
- The same walk serves the compiler, so `take(grid[0], cell)` with `cell := mut grid[0][0]` is told before the program runs.
- Found by the first run: a look's list was recorded without its type, which nothing had read until now.
- LLVM drops the check in a loop over rows that skips `i == j`, as it did for two elements; a test looks for its message in the built program.
- 1000 random programs alike, with two new calls among them. Planted bugs caught: 9 of 9; a tenth, giving the check a list's numbers for its address, crashed the test program instead.
- Tests 8 more, and two message files.

### `structs-with-lists-passed` (Dec 14 2026)

- Most of it was already there: lowering, freeing and the checks ask "does it hold a list?", not "is it a list?", so taking the refusal out made the first program run.
- What was missing is one distinction: a struct's own fields stay where they are when its lists grow, the lists' elements don't. Without it `ship.id = ship.grow()` was refused, and a name for `ship.at` cut off by any call.
- Two ships compared while running needed the walk outwards to stop at a field, `fleet[j].points`, not only at a list as deep. Where an `if` picked the part, every place it may be must lie so, or each branch is followed by itself: a field in one branch and an element in the other.
- Found by reading the messages: a whole struct moved out was told to take `ship = []`.
- The random programs found one line unlike Python, `s.points.append(s.load(5))` where `load` replaces the ship: Python adds to the list that is gone. The twin was rewritten, the rule kept.
- 1000 random programs alike, with whole ships and tuples given to functions and methods. Planted bugs caught: 11 of 11.
- Tests 11 more, and two message files.

### `blank-lists` (Dec 14 2026)

- Split in two on reading the code: a function's parameter needs only `T` worked out, while a struct's field also brings `Stack()`, whose `T` nothing says, and trees through a blank, `Stack[Node]` inside `Node`.
- A list still waiting for its type is asked about as if it were written in the call, so one set of rules serves both.
- An empty list is the first argument that says nothing of its `T`; until now every given one did. Trying `fill([])` showed it refused what the rule on defaults allows, a left-out default saying what `T` is; fixed, with a test.
- Found on the way, in `main` before this: `print([(n, 0.5), (0.5, 1)])` with `n` whole crashed the compiler. A written list was asked whether each element fits the list's own type, `(n, 0.5)` doesn't fit `(f64, f64)` as it is, and the whole list was then converted like a number. A list now always fits its own type.
- 300 random programs alike, their `addAll` now one for any `T`. Planted bugs caught: 11 of 12; the twelfth, an empty list's `T` left unknown, crashed the test program instead.
- Tests 10 more, and a message file.

### `list-in-blank-struct` (Dec 14 2026)

- Split on the user's choice that `Stack()` waits: first the field where the type is said, then the waiting.
- `Stack()` needed a type before anything said its `T`. Reusing the struct's own placeholder would have mixed it up with the `T` inside its defaults, so nothing said yet is a placeholder of its own.
- Once that existed, an empty struct could be treated as an empty list is, at the same places, and the rest (moves, frees, copies, printing) worked unchanged.
- `Node` holding a `Stack[Node]` was told as "without end", as until now a blank was always held beside the other fields.
- The message tests found the first version asking whether a list can hold its elements 2^128 times, for a `Pair` of a `Pair` 128 deep; the answer is now kept per type.
- Trying odd programs found two crashes, `Pair(Stack([1]), Stack())` and a default giving `Stack()` to a function of any `T`: an empty struct was let in where any type goes.
- Planted bugs caught: 11 of 12; the twelfth, `[Stack()]` taken for a waiting list, crashed the test program instead.
- Tests 5 more, and three message files; the random programs have a `Stack[T]` of their own.
