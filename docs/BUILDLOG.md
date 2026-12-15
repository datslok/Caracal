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
| [buildlog/phase-4-part-7.md](buildlog/phase-4-part-7.md) | 4, ownership and structs: `list-replace` to `looks-on-one-line`, Dec 13 |

---

## Phase 4: Ownership and structs

### `plan-plotting` (Dec 14 2026)

- The user asked whether plots open their window by our own code or a library. The decisions already said our own; looking them up showed phase 8 had no line for the window, the drawing or the text, and that calling Windows' functions from Caracal was planned two phases after it was needed. Both are on the roadmap now, with three questions to decide there.

### `try-rules-together` (Dec 14 2026)

- A new rule never tried beside the ones it meets reached its third time, so the `add-test` skill lists what each is tried with (the user's choice). Weighed: leaving it to the random programs, which make only correct programs and so never miss an error.

### `returned-holder-looks` (Dec 14 2026)

- A list is given back as three numbers; a struct can't be, as `a.fuel = 5` must show through the look. So its address is given back, and a new one goes in a place the caller gives. Weighed: giving back which input it was, by number, which keeps small structs in registers but can't name an element, `fleet[i]`, that the next step needs.
- Found by the tests written first: a list from a call made before any `return` gave an input back was freed before it was given back, so `early([1], 3)` printed garbage. In `main` since `returned-looks`.
- Found by trying odd programs: a list taken out of a struct some look still showed, `kept := [fleet.lead.points]` under `lead := fleet.lead`, printed as empty without a word. In `main` since structs could hold lists; now an error, unless the part has a new list first.
- Planted bugs: 12 of 12.

### `returned-holders` (Dec 14 2026)

- Taking the refusal away was nearly all it took for a struct or tuple holding lists, as moving one was built already. The work was again in types not known yet: a tuple's written lists, and `return Stack()`.
- Found by trying two functions that call each other: the `T` one body was still waiting for reached the other, which then told a mistake nobody had made. Now it asks for a written return type, as `return []` did.

### `returned-lists` (Dec 14 2026)

- Decided first, in one evening's questions: an input may be given back as a look, and a written return type says so, `-> look List[f64]`. Six languages compared ([research](research/RETURNED_LISTS.md)). Built so far: a new list given back.
- Little was needed for the handing over itself: a struct's filler, which builds one from given lists, had already taught freeing and lowering that a call may make a list.
- Most of the work was `return []`. Its type waits for another `return`, so it became a nameless variable waiting as `xs := []` does, and all that settles a waiting list settles it too.
- Found by trying odd shapes, not by the random programs: `return s.items` of a `Stack()` settled two lines later kept the type it had at the `return`.
- The random programs' own function now gives back one of its lists, at its end and wherever it leaves early: 600 of 600 print what Python prints.
- Planted bugs: 10 of 10, each by a failing test, under the new rule that a crash is no catch.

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

### `waiting-structs` (Dec 14 2026)

- Planning found a case the decision left open, `while s.size() < 3:` on an empty `s`, which works on a list; asked first as two abstract rules, it lost the user, then as one short program, it was answered at once.
- A waiting list's way, a note of what is known of each element, wouldn't do: a struct's methods, checks and defaults all need a type. A stand-in type made for that one variable let every check work unchanged, only the instructions made with it changed once the type is known.
- Weighed: checking the whole body again once the type is known, simpler, but its cost grows with the body times the waiting structs.
- `s.size()` with no `->` gives what its body gives, but no copy can be made without a type. The copy checked where the method is written is right for any `T`, so it is checked early. It must never be handed to the program, which has no code for it.
- Odd programs found messages blaming a `T` nobody wrote, where the waiting struct was the reason; now told at it.
- Planted bugs caught: 6 of 8. One missed plant changed nothing, so the code it was in went; the other showed no test gave a method two numbers of different kinds, `both(1, 2.5)`, added and then caught.
- Tests 7 more, and a message file; the random programs make and settle waiting stacks, 120 alike.

### `returned-looks` (Dec 14 2026)

- One result may be an input or a new list, and the caller must free only the new one. A list without room already frees nothing, so an input goes back as its three numbers with no room: no flag, and no second way of freeing.
- Weighed: giving back the input's address, as a look at `grid[0]` is kept. Lists are given to a function as three numbers, not by address, so every function taking a list would have changed; and a new list has no place of the caller's to point at. Structs, next, may need it, as a change of a field must show through the look.
- A picked look's places, made for `if`, already said "one of these", so most of the protection came free. The one difference: this look goes straight to the elements, so its list's own change cuts it too.
- The function's own list, picked by another function it called, looked like an error ("it ends here") until handing over at run time turned out to be one comparison.
- A function calling itself says what it gives back only bit by bit. Refusing every call made too early would have refused `return swapped(b, a, n - 1)`, so calls given straight back are gone over again at the body's end.
- The checked heap found the one real bug: the walk for last uses took an argument's list for the call's own new one.
- Planted bugs caught: 15 of 15, after two that were missed got a test each, a call of itself adding an input and a copied early call, and one that crashed the compiler was replaced.
- Tests 8 more, and two message files.

### `cache-use` (Dec 14 2026)

- `--set cache.use=false` builds again whatever the cache holds, after a run it answered misled timing or debugging a third time. It only skips the looking: what is built is stored as any, so the next run finds it.

### `returned-parts` (Dec 14 2026)

- Most of it was there: which input a call may give back was noted as a place from the start, parameter and steps, and `longest(grid[0], grid[1])` was already held right. Missing were the `return` itself, the messages, and a part of the function's own.
- `if n > 2 then mine.points else ship.points` needs `mine.points` handed over and the rest of `mine` freed, so handing over takes a path too.
- A call of itself before any `return` gives a part says nothing of which part, so each part of the right type in its arguments is compared as the program runs.
- Planning missed one case: `first(rowsOf(world))` was refused, as any call was taken to give a new list too, whose row would end with the function. Noting whether a function may give a new one at all lets such short functions build on each other.
- `points := ship.points`, `ship.points = []`, `return points` was expected to be an error. It isn't: the name looks at the field, and gives what it holds now.
- Planted bugs caught: 15 of 15, after three missed got tests, one that crashed the compiler was replaced, and two that changed nothing showed code to take out: a name in a `return` was already noted as used.
- Tests 5 more, and two message files.

### `random-returned-looks` (Dec 14 2026)

- The random programs give back what they were given, whole or a part: lists, rows, grids, ships, tuples and stacks; picked, found by a loop, changed first, or by a function calling itself. What comes back is printed, looped over, copied, picked by an `if`, or held while what it may be changes.
- No bug found: 6000 programs print what Python prints, and 12,000 of an earlier version.
- Planted bugs caught: 10 of 10, by 300 programs each. One got through at first: handing over a struct went wrong in 3 of 4000 programs, as most statements about ships waited for a fleet that was empty. Half now do without it, and 5 of 300 catch it.
- A plant in what the checker notes about a call's arguments changed no correct program, only which errors are told, so it was replaced by two in the freeing itself.

### `written-looks` (Dec 15 2026)

- Planning found a question the rule left open: with `look` written, is what the body gives held, or all the first line allows? The user chose the first line, so a change inside a function never breaks its callers.
- Little was new: each call already took a list of places it may give back, so a written look only fills that list before the body is read instead of after. That also took away the error for a function calling itself before its `return`s said enough.
- Found while planning, not fixed here: an interface asking for `-> List[i64]` takes a method that gives a look. It has its line on the roadmap.
- Our tests had used `look` as a name in six files, now `seen` or `peek`.
- Planted bugs: 7 of 7, two of them by tests added after trying odd programs: parts' names that differ, and a row given on through two functions.

### `interface-looks` (Dec 15 2026)

- What fits was the small part: a look given where `-> List[i64]` is asked for is one more thing a type lacks, told where the others are.
- A function taking the interface knows nothing of where in `t` the look lies, so it lies "somewhere inside", beside the fields asked for. The step that already meant "some element of a list" says just that, with nothing new in the rules using it.
- "`p` still looks into `t`" was never checked where a generic function is written, only in the copies its calls make. So such a mistake waited for a call, and hung on what that type's method happened to do. Now told once where it is written, for every generic function; no older message changed.
- Found on the way: a field an interface asks for was taken by its number in the interface, so a generic function handing a known struct on could hold the wrong field. Now found by its name.
- `twin(self) := self` fits or not by what a `Pair` holds, which its `implements` line can't know; the call tells it.
- Seen once in a full debug run, then not in 65 runs alone: `aListIsMovedIntoAStruct`, one of whose programs ended with code 1 after its first line, as one stopped for its time limit does. Nothing about running programs changed here. The helper now says when it was the time limit.
- Planted bugs caught: 9 of 9. Tests 2 more, and two message files.

### `function-type-looks` (Dec 15 2026)

- Found while planning: a function's type already let a function giving a look through, `apply(same, a)` under `f: List[i64] -> List[i64]`; the mistake, if any, showed inside `apply` in the copy made for that call. The user chose the type as the promise, as in an interface, so that program is now refused at the call.
- Little was new: the stand-in that checks `apply` where it is written now says it gives a look, and the code built for a function saying `look` holds what it should. The look is part of the type, so two types differing only by it are two types.
- Found by trying odd programs: with a blank, `genOwn[T](f: T -> T, …)`, the help first said `f: List[i64] -> look List[i64]`, which would undo the blank; it now keeps `T`.
- `keep` is a keyword (for its later step), so the tests first written with `keep(f, a)` were renamed `owns`.
- Planted bugs caught: 7 of 7. One run test, two message files.

### `random-written-looks` (Dec 15 2026)

- The random programs write `-> look`: each program tosses a coin per function that may say it (13, and the ship's `track`), so the written and the worked-out first line both meet every statement. Ships implement an interface asking for `track(self) -> look List[i64]`; three functions take function types, given named functions and unnamed ones, `(xs, m) => xs`.
- Left worked out: functions taking any type, and `early` and `earlyShip`, which give back what they give for a list of their own: said `look`, that may be the list, which ends there.
- No bug found: 13,300 programs print what Python prints.
- Planted bugs: the 2 in what a caller of a written look holds or frees were caught by 300 programs each (16 and 20 failed: correct programs refused, blocks freed twice). The 4 in interfaces' and function types' asked looks change only which errors are told; the message tests caught them, as the random programs make only correct programs.
- The plant tool calls a failed random-programs run "CRASHED", as it looks for `FAILED` words the tool doesn't print; both were checked by hand.

### `plant-background-hooks` (Dec 15 2026)

- A mistake at 3: the plant tool run in the background. The user chose both fixes: the `commands` hook refuses `plant.py` and `random_programs.py` with `run_in_background` set, and the session start names a plant left in.
- Why both: the same day a run in the foreground was killed by the session restarting and left a plant in `src/check/context.cpp`; refusing the background can't stop that, the session start's warning does.
- The warning reads the plant tool's own backup folder (`plant.BACKUP`), there only while a plant is in, so it costs one folder check a session.
