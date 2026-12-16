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
| [buildlog/phase-4-part-8.md](buildlog/phase-4-part-8.md) | 4, ownership and structs: `plan-plotting` to `random-returned-looks`, Dec 14 |

---

## Phase 4: Ownership and structs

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

### `keep-stored` (Dec 15 2026)

- The user chose that a kept parameter may change inside with no `mut`, as Swift's `consuming` and Mojo's `var` (checked in their docs).
- Most of it was there: building a struct already keeps what it is given, so a kept argument takes the same way (`mayOwn`, then `own`). New: a kept parameter is, inside, a variable of the function's own written from the nameless parameter, so moves, changes and frees follow the rules of any variable.
- Found by the tests: a kept list never stored leaked, as the step placing frees skipped any function making no list of its own. It now also looks at one that keeps a list.
- Found while building: those variables first took the next parameter's place among the locals, which are the parameters first, in order; they are made after all of them.
- `self: keep` was told twice, once on the first line and once where the body kept `self`; now once.
- Moves are only told in a file with no other mistakes, so their message tests went in a file of their own.
- Planted bugs caught: 4 of 4. Three run tests, two message files.

### `keep-given-back` (Dec 15 2026)

- Already worked from `keep-stored`: a kept parameter is a variable of the function's own, so giving it back hands it to the caller as any new list is. Eight small programs showed it, typed and worked out, in a loop, by recursion, a part of a kept struct, and beside an input, where the result is a look at that input.
- One gap: `-> look` with kept inputs alone was accepted. Now "nothing to look at": `holds` keeps `xs`, so it gives back its own.
- Planted bugs caught: 4 of 5. Missed: taking out the kept list's `noteListMade`, which the run test doesn't rest on; replaced by one not moving the argument in at the call, caught.

### `plant-expect` (Dec 15 2026)

- A mistake at 3: a planted bug that changed nothing the tests print, so it looked missed. The user chose a check over a skill line: each plant's own `expect:` says what should change, or `tools/plant.py` refuses it before building.
- Never a default above the first plant: one line for all would say nothing about each.
- Printed under each verdict, so a missed plant shows what was wrongly expected.
- Planted bugs caught: 3 of 3, each as its `expect:` said.

### `keep-function-types`, decisions only (Dec 15 2026)

- The user chose that a function that only looks fits where `keep` is asked, as Swift lets a borrowing function fit a consuming type (SE-0377, read today).
- Found while starting to build: `f: keep List[f64] -> i64` could mean "`f` keeps its input" or "the function keeps `f`", and the parser already read it as the second. The user first took brackets for a kept input, then proposed the word before the name: a colon says what something is, not what is done with it. `mut` and `keep` move before the name everywhere, a step of its own before this one goes on.

### `block-header-words`, a decision only (Dec 15 2026)

- The user found the colon ending `if speed > 10:` at odds with `:` meaning "is". Read today: Python's FAQ (the colon for readability, from ABC's tests), CoffeeScript (indentation alone), F# and Lua (`then`, `do`), Nim, Ruby.
- Chosen: `then` after `if`/`elif`, `do` after `for`/`while`, bare `else` and `try`. `except FileNotFound` and `test "name"` were found to need their own decision. The ~440 header lines move with `mut`/`keep`, so every program changes once.
- The docs check compares the cheat sheet's keywords with the compiler's, so `do` joins that list when the lexer takes it.

### `except-test-line-ends`, a decision only (Dec 15 2026)

- Read today: Ruby's `rescue`, RSpec's `it "…" do`, F#'s `with`, Nim, Zig's `test "…" {`, Julia's `@testset … begin`, busted, CoffeeScript's `catch error`.
- The user chose bare `except FileNotFound` and `test "name"`, bodies below: a name follows, not a condition. Found: `try loadSettings(…)` alone reads as a marked call or a one-line `try` block; on the roadmap.

### `try-block-word`, a decision only (Dec 15 2026)

- Asked by the user: is `try` opening a block and `try` marking a call inside it redundant? Read today: Swift (`do` and `try`, two words), Zig, Rust, Odin, Go (marks, no block), Mojo and Python (a block, no marks).
- Offered Swift's `do`; the user proposed `attempt` or `watch`, and chose `attempt`. `try` now only marks a call, which also settled `try loadSettings(…)` alone on a line.
- Not on the roadmap, offered: handling an error on its own line, as Zig's `catch` and Odin's `or_else`.

### `syntax-move-script` (Dec 15 2026)

- `tools/move_syntax.py` rewrites old block headers and `x: mut T` in Caracal only: `.car` files, Markdown's Caracal blocks, C++ string literals. 33 tests; planted bugs caught: 3 of 3.
- A trial write, undone: 1866 lines in 213 files, every change read as right. My plan's count (~1450 + ~920) was a rough grep; lines with both count once here.
- Found by the trial: `test.car:2:1` in C++ strings and `test: f64` read as headers, now ruled out by what follows each word. One `xs: keep mut List[f64]`, a message test, is left for the parameters step.
- Found: a C++ line pushed past 120 columns by ` then` gets split by the format hook mid-word; the real run makes such lines raw strings by hand (one in the trial).

### `then-do-headers` (Dec 15 2026)

- `then` and `do` end a block's first line, `else` ends bare; the script moved ~1500 header lines in 187 files in the same branch. Python's `:` is `header-colon`, read as the word, its fix sure; `expected-colon` became `expected-then` and `expected-do`, `header-after-colon` became `header-after-header`.
- With the colon gone, `if` lines need a look to tell a choice from a block (`startsChoice`): an `else` after `then` before an `=` or a `return`. Found by a test: `greet(loud) :=` with `if loud then print(1)` and `else print(0)` below read as a value body.
- The user was offered "read by what the sides give" and "always a value, instructions put below"; asked why the second was recommended, the recommendation changed at once, which they rightly refused. Researched then (Rust, F#, Kotlin, Scala, Swift: nothing is a value of its own), the choice became: two calls giving nothing give nothing. It cost three rounds of questions; three yes/no questions on one program each worked.
- The script's fence pattern missed code blocks with words after their language (`car file=fib.car`), so one lesson kept its old form: found by the lessons' test, fixed with a test first.
- Columns in tests moved by 2 (` do`) and 4 (` then`); the first hand count said 3 for ` do`.
- The random-program generator writes Caracal and Python from one line, so its blocks now add each language's ending themselves.
- Planted bugs caught: 8 of 8.

### `words-before-names` (Dec 15 2026)

- `mut x: T`, `keep x: T` and `mut self`; the script moved 370 lines in 89 files in the same branch, the messages quoting the old forms and `tools/random_lists.py` by hand. The old place is told with a sure fix and read as if right.
- Fixes became simpler: `mut ` or `keep ` goes before the name whether a type is written or not, where `: mut` and `mut ` were two cases.
- Asked for while there, as the word now comes first: `mut x := 3` (Rust's habit) is told that a variable can always change, with a sure fix; `keep` on a field, once read in silence or told about small values, that a field always keeps what it is given.
- A fix that promises one message fewer can't move `mut` beside `keep`, where it would be told again: there it is only ever taken out.
- Planted bugs caught: 6 of 6; a seventh read past the tokens and crashed, so it was replaced.

### `old-forms-in-prose` (Dec 15 2026)

- The last piece of the syntax move: 31 old forms in prose rewritten by hand, the docs check running the script's check (0.3 s) on every commit.
- Code spans in prose stay unchecked: the cheat sheets' Python side, weighed options and the rules themselves name the old forms on purpose, and a mark on each would clutter them.
- Found: the syntax sheet said the compiler still wants `:` after `except` and `test`; it reads neither yet.
- Planted bugs caught: 2 of 2.

### `docs-review-dec-15` (Dec 15 2026)

- A docs review in the middle of phase 4, asked for by the user: lessons, README, index, design's open questions, rules, sheets, part of the architecture docs, memory. Nothing of the roadmap was cut, as the phase isn't finished, and compile times weren't measured.
- Stale lesson prose: the colon in lesson 4, an exercise in lesson 13 the compiler refuses. Other exercises that make a claim were run, and hold.
- Six open questions stood on the roadmap but not in DESIGN.md's list: `keep` on small types and `self`, `xs == ys`, joining lists, a struct's field order, a list given to a blank, large fixed arrays.
- Eleven design claims made from memory were filed under the research files', "no decision rests on these"; moved to TO_CHECK.md, and one that was on neither list added.

### `planets-example` (Dec 15 2026)

- `examples/planets.car`, asked for by the user: five planets and the Sun pulling on each other, each year flown beside Kepler's T² = a³. It uses structs with a `check`, operators, `mut self`, two elements changed in one call, `keep`, a generic function giving back a look, an unnamed function and an aligned table.
- Jupiter's year is 11.83, not Kepler's 11.87: its pull moves the Sun, and the formula with both masses and the Sun starting at rest gives 11.83 too, as does a step ten times finer.

### `physics-examples` (Dec 15 2026)

- `examples/membrane.car` and `examples/interference.car`, the user's own, written against an adapted Caracal front end with an experimental back end of its own: both ran on the release compiler unchanged, their output the same as the reference files to the last digit.
- `membrane.car`: a square drum against its exact solution. Doubling the grid cuts the error by 4.06, then 4.016, down to 4.0003, as a second-order method should. 305 million point updates, 1.0 s once built.
- `interference.car`: a wave packet through one slit, the other, then both, 3.2 s once built. Probability stays 1 to 12 decimals, time run backwards gives the start back to 1.4e-13, and the two slits mirror each other exactly. A comment saying what each kind of row holds was added, from their README.
- Their Python checkers stayed out: interference's needs NumPy and SciPy, and so wasn't run; membrane's passed.
- What they work around was on the roadmap already: `abs` (phase 6), complex numbers, a list of n equal values (phase 4).

### `parallel-tests` (Dec 15 2026)

- The user found the suite slow: 147 s of C++ tests, one at a time on 16 threads. Split over 8 copies of `tests.exe` they take 28 s, over 12 23 s ([PARALLEL_TESTS.md](research/PARALLEL_TESTS.md)); the user chose 8 at once, timing tests alone at the end, one step at a time.
- First step: `whatAProgramLeavesRunningEndsWithIt` failed side by side, 59 of 80 runs on a loaded machine. Closing a job only tells Windows to end its programs; the test looked at once. It and `theTimeoutStopsTheProgramAndAllItStarted` now wait up to 5 s, far less than the 30 s `ping` runs by itself: 80 of 80 passed.
- Planted bugs caught: 2 of 2, a job that no longer ends what is left in it, and a timeout ending only the program.

### `test-helpers` (Dec 15 2026)

- `tests.exe` gives its tests to 8 copies of itself: 1181 C++ tests in 24 s, 147 before; debug 26 s. Three whole runs in release and two in debug all passed.
- Copies, not threads: a crash then ends one copy, and the tests share a recorder, an environment variable and a watchdog that ends its whole process. Copies that stay, not one a test: starting a program is slow on Windows, and each copy compiles the runtime libraries once.
- A crash prints `CRASHED`, not `FAILED`, as a crash is no catch for the plant tool (the user's rule, Dec 14 2026); a hang, which once stopped the whole run, now costs its own test.
- Four watchdog tests run alone at the end; the cache tests that sleep can't fail on a slow machine, so they share.
- One helper per second of work expected: 234 list, print and tuple tests take 9 s, one quick test 0.06 s.
- A run killed halfway left none of its 9 processes behind.
- A small `interference.car` for the suite, offered before, wasn't needed: the examples' test takes 5 s and starts first.
- Planted bugs caught: 9 of 9.

### `python-tests-at-once` (Dec 15 2026)

- `tools/run_checks.py` runs the docs and format checks and the Python tests 8 at once, after the C++ tests so no more than 8 run in all: 5 s, where one after another took 27.
- One test took 8.5 of those 27 s: it checks that failures are told and only three shown, and let the tool cut three made programs down, hundreds of runs each. It now gets programs of two lines; cutting down has tests of its own.
- Each script writes to a file, not a pipe: a program it left running would hold a pipe open past the timeout.
- The whole suite takes 35 s with nothing to build, where it took about 3 minutes before `test-helpers`; random programs add their own when needed.
- Planted bugs caught: 6 of 6.

### `abs-min-max-to-phase-4` (Dec 15 2026)

- The user moved `abs`, `min` and `max` from phase 6 to phase 4, before the particle box: their `interference.car` had to work around the missing `abs`. `exp`, `log` and `tan` stay in phase 6.
- Two questions had no roadmap line and got one: `min` and `max` with a `nan`, and of more than two numbers or a list.

### `plan-caracal-fix` (Dec 15 2026)

- The user's idea: a tool that moves old programs to a new Caracal. Split in two on paper: how code is written, where the messages' `sure` fixes are already the edits (`caracal fix`, phase 5), and what code means, which needs each program to say its version (`caracal migrate`).
- The user put the steps with no phase under "Later and optional", beside the licence. No promise of compatibility before the first public release.

### `keep-function-types` (Dec 15 2026)

- `f: keep List[f64] -> Curve`: what `f` is given is handed over. A function that only looks fits too, and the list is freed after the call; one that keeps is refused where the type only lends.
- The user chose that an unnamed function never says `keep` itself: the type taking it does.
- Found first: `tools/move_syntax.py` had turned two decided examples round, `f: keep …` into `keep f: …`, its own test asking for it. A third, `twice(f, xs) := f(f(xs))`, never said that `xs` is kept too.
- The compiler had suggested `keep xs => Curve(xs)`, which it can't read; it now says to write it in the type.
- An argument is handed over through a nameless variable, so both kinds of function work alike, and before the others are read: the other order would have let `f(xs, xs)` read a list already given away.
- An unnamed function kept in one call and lent in another is two definitions and one value.
- Planted bugs caught: 10 of 10.

### `keep-in-interfaces` (Dec 15 2026)

- `add(mut self, keep xs: List[f64])` in an interface: what the method is given is handed over, to a struct that keeps it or only looks. A struct that keeps where the interface only lends no longer fits; until now it did, and the mistake showed inside the function taking it.
- A use after the hand-over was first told only in the copies whose struct keeps, so not with one that only looks, nor uncalled. The check where a function is written now moves what the interface keeps.
- Found by comparing with an ordinary call: `join(row, row)`, one input kept and one looked at, read a list already emptied and printed 0 for its length, since `keep-stored`. Both kinds of call now share one loop (`valuesPassed`), which tells it in either order, also for a part, a look and a method's own value.
- A `Pair[T]` keeping a `ThisType` is told at the call, as a pair of numbers is copied and fits.
- Planted bugs caught: 7 of 7, after one that crashed the compiler was replaced and the test it lacked added.

### `every-use-test` (Dec 15 2026)

- Chosen by the user after `join(row, row)` read an emptied list, the fourth mistake of a rule not tried beside the others. Weighed: random programs with a planted mistake, which find mixes nobody thought of, but by luck, with every rule written into the generator.
- 4790 cases, right or refused. The first run disagreed with its rulebook in three ways, all in `main`: a list handed over while the same call, or an inner one, read an element of it, `take(grid, grid[0])`; and `a, b := grid, grid[0]`, which printed freed memory, as did a struct and its field.
- The cause: what a line still has to read was followed for variables and fields, not elements, and not at all for several names.
- The rulebook was wrong once: a look can't be named again, `x := row`, as a message test already said.
- `once` in `first, second := once, once` is now told as read later on the same line, as in a call.
- Planted bugs caught: 4 of 4, the original one among them.

### `nothing-in-function-types` (Dec 15 2026)

- `f: f64 -> nothing`, a function that gives nothing back; `()` stays for no inputs. The user first read `() -> nothing` as "becomes nothing", and weighed dropping the arrow for a word or the call's shape before keeping it.
- Most was there: a `T` could already be nothing. What differs is a call's result, held for a `T` and no value for a written `nothing`, so `x := f()` is an error as `x := greet()` is.
- A `T` that is nothing and a written `nothing` meet in one copy, `around(f: () -> T, after: () -> nothing)`. First thought of as two types of nothing, then as a mark on the function's type, as `look` is: working out a `T` needed no change.
- `nothing` was a variable's name in six test files, renamed.
- Planted bugs caught: 5 of 5.

### `drop-unasked-answers` (Dec 15 2026)

- `each(xs, launch)`, where `launch` gives an answer and `each` asks for nothing: allowed, the answer dropped, a list freed at once. The user's choice, as `launch(10.0)` on its own line was fine already.
- `x => x * 2` is refused there, as `2 * 3` is on a line. `double := x => x * 2` may be given by its name, as `double(3)` may be a line.
- Found: an interface's line giving nothing still refuses a method that gives an answer; a question of its own on the roadmap.
- Planted bugs caught: 6 of 6, the last only after the test it lacked was added: a function that kept a variable, given on.

### `interface-answers-exact` (Dec 15 2026)

- Decided, nothing built: a method giving an answer doesn't fit an interface's line giving nothing, though a function given for `f64 -> nothing` may. The user's reason: the name only finds the method, what it takes and gives must match too.
- No test held it, so one was added. Planted bugs caught: 1 of 1.

### `nothing-on-first-lines` (Dec 16 2026)

- `greet() -> nothing :=`, or left out: the user's choice, as `-> f64` may be written or left out.
- Found while asking: a function giving nothing couldn't call itself, unless a bare `return` stood above the call; the message said to write a type that couldn't be written. A block with no `return` of a value now gives nothing from its text, looked at only when it calls itself.
- First thought of as writing `-> nothing` for every such block, but a body ending in a forgotten `return`, `x * 2` alone, would then get a second message at each call.
- Left for the user: `start(fuel) -> nothing := launch(fuel)`, refused until decided.
- Planted bugs caught: 6 of 6.

### `drop-answers-on-one-line` (Dec 16 2026)

- `start(fuel) -> nothing := launch(fuel)` drops the answer: the user's choice. C# has this very rule, for calls only.
- Small: such a body goes through the check of a line alone.
- Found: the old message's help, "put it on a line of its own below", was wrong. One indented line below `:=` is the same one-line body, so it met the same error. The question to the user showed that block as the way out too.
- Tried by a script: 29 bodies, each on one line and in a block, both taken or both refused every time.
- Planted bugs caught: 3 of 3, the last only once its test built a struct whose `T` takes a written number.

### `run-option-examples` (Dec 16 2026)

- A line in the `plan-change` skill: each option's example goes through the compiler before the question is sent. The user's choice, at the third claim never run. Not a hook: many examples show what isn't built yet, so a script can't tell a mistake from a plan.

### `random-nothing-types` (Dec 16 2026)

- The random programs give named and unnamed functions to types like `f: List[i64] -> nothing` and `f: (keep Ship, i64) -> nothing`, and drop answers on first lines, each said or left out by a coin. `keep` had never been in them; now lists and ships are handed over, changed, stored and given back.
- Found by the first 150 programs: `ship => pointsOf(ship)` refused where nothing is asked, as its answer "may lie in a list that ends". Such a function now says `-> nothing` in silence.
- Found while narrowing that down, worse and in `main` since Dec 14: `print(longer(made()[0], [1]))`, a row of a list with no name given to a function that may give it back, was freed twice. A part of a struct with no name was right all along. The random programs had no nameless rows either; now they do, and catch it.
- A program accepted before is now refused, rightly: `f(xs) := longer(made()[0], xs)` gave back a row of a list that ends with `f`, and printed freed memory.
- The plant tool called failed random programs "CRASHED", checked by hand until now; it takes them as a catch.
- Planted bugs caught: 6 of 6, four of them by the random programs, both bugs above among them. 6000 programs print what Python prints.

### `every-use-nameless` (Dec 16 2026)

- `made()[0]` and `madeShip().points`, parts of values with no name, join the test of every two uses on one line: the user's choice, after such a row was freed twice. 7326 cases, up from 4790.
- No new bug: the compiler agreed with the rulebook on every case, the first time.
- The two places alone couldn't have caught that bug: it needs a function that may give back what it was given, and the table had none. `either(first, a, b)` is now a line of its own, its answer used at once or named.
- Planted bugs caught: 3 of 3, that bug among them, by the new line only.

### `keep-small-values` (Dec 16 2026)

- `keep p: Particle` is allowed whether `Particle` holds a list or not: the user's choice, as you can't always know in advance. A small one is copied.
- Mostly taking a refusal out: `keep x: T` already copied a number, so the rest of the path was there.
- One rule had to follow: a function keeping a small value fits where a function's type only lends it, as it takes nothing. Interfaces did this already; functions' types refused it, for a `keep x: T` given a number too.
- The help for a function keeping a list and a number, `f: (keep List[f64], i64) -> i64`, names only the list.
- Research: structs in LLVM moved from OWNERSHIP.md, over its budget, to STRUCTS_IN_LLVM.md, unchanged.
- Planted bugs caught: 4 of 4.

### `research-keep-self` (Dec 16 2026)

- How Swift, Rust and Mojo let a method take its own value, for the decision on `keep self` (OWNERSHIP.md, section 1). Asked, not yet answered.
