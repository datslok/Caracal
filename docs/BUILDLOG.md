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
| [buildlog/phase-4-part-9.md](buildlog/phase-4-part-9.md) | 4, ownership and structs: `written-looks` to `interface-answers-exact`, Dec 15 |
| [buildlog/phase-4-part-10.md](buildlog/phase-4-part-10.md) | 4, ownership and structs: `nothing-on-first-lines` to `mistake-fix-names`, Dec 16 to 17 |
| [buildlog/phase-4-part-11.md](buildlog/phase-4-part-11.md) | 4, ownership and structs: `windows-to-functions` to `function-value-overlap`, Dec 17 to 18 |
| [buildlog/phase-4-part-12.md](buildlog/phase-4-part-12.md) | 4, ownership and structs: `build-speed` to `readme-lld`, Dec 19 to 20 |
| [buildlog/phase-4-part-13.md](buildlog/phase-4-part-13.md) | 4, ownership and structs: `numbers-given-back` to `names-keep-their-value`, Dec 21 |
| [buildlog/phase-4-part-14.md](buildlog/phase-4-part-14.md) | 4, ownership and structs: `measure-same-element` to `typed-looks`, Dec 22 |

---

## Phase 4: Ownership and structs

### `typed-slice-names` (Dec 23 2026)

- `part: slice List[i64] = mut u[1 .. 3]`, following from the user's earlier choices for inputs and `-> mut`; the user gave the go for the plan, with `=` allowed on a name an `if` picked once `slice` is written.
- A whole list named so is made a slice over all of it, as an input saying `slice` is, by the same function. So no rule of slices needed a change, and lowering none at all.
- A list given back whole is a slice over all of it already; clearing one mark, that it counts as whole, was enough.
- The random programs name whole rows and slices given back so, written or not.
- The first message for a misplaced `slice` was too long for a line, and clang-format split it into pieces; a shorter one took its place.
- Planted bugs caught: 6 of 6.

### `typed-mut-names` (Dec 23 2026)

- `row: List[i64] = mut grid[0]`, the user's choice of three places for the `mut`. The name is the same look as with no type written, so only the parser and a check of the type are new, and nothing while running.
- The type is held to exactly: a tuple with other part names is refused too, as the name would show parts its type doesn't have.
- `row: mut List[i64] = grid[0]` was told that `mut` is only for a function's parameters, no longer true; the message now shows where it goes.
- A plant went uncaught: the test's list had its type before the typed line. An empty struct, `s := Stack()`, really waits for it, and is the test now.
- Planted bugs caught: 5 of 5.

### `written-mut-structs` (Dec 23 2026)

- `-> mut Ship` and `-> mut (i64, List[i64])`, structs and tuples holding lists, on functions and methods. They were given back by where they lie already, so only the first line and the messages were new; numbers need the second copy and got a step of their own.
- **The bug round's `down(fleet, n - 1).fuel = 1`** works where the type is written; its line now says "no type written".
- Found by trying a struct with a blank: `Box[T]`, a `T` beside a `List[T]`, counted as holding no list until `T` was known, so `-> mut Box[T]` was refused. One part surely a list now decides (`foundHoldsList`).
- Found and left for the bug round: `ps[0] = (10, [])` is told the empty list's type is unknown.
- Planted bugs caught: 3 of 3.

### `ship-of-theseus` (Dec 23 2026)

- An idea of the user's for the lesson on `.copy()` and `mut`, with a draft page ([idea](research/SHIP_OF_THESEUS.md)), not decided. Its three programs were run again on `982b1be`, with the same output and message.

### `merge-waits-for-suite` (Dec 23 2026)

- A hook blocks `git merge` and `git push` while the suite, a build or another heavy run goes ([hooks.md](architecture/hooks.md), "One at a time"), after `written-mut-structs` was merged with the random programs still running. It asks what the hook on two heavy runs asks, now in one function (`heavy_run_going`).
- Planted bugs caught: 3 of 3.

### `written-mut-numbers` (Dec 23 2026)

- `-> mut i64`, `-> mut P` for a struct or tuple without lists, and `-> mut T`: the plain copy still gives a value, the second copy the place.
- Left out: checking the promise in the second copy alone, as a function nobody changes through has none, and its mistake would stay silent.
- Found by the first run: where a function with a `[T]` is written, `item(xs, i)` of a `T` counted as a new one, since a `T` was taken for what may hold lists. It now goes as a number does there, so changing what another `[T]` function gives works too, `item(xs, 0) = new`.
- Planted bugs caught: 4 of 4.

### `written-mut-interfaces` (Dec 23 2026)

- `-> mut List[i64]`, `-> mut slice List[i64]`, `-> mut i64`, `-> mut Ship` and `-> mut ThisType` in an interface's line. Nothing new while running: each struct's own copy was compiled so already.
- `t.middle() = [7, 8]` through an interface asking for a slice is refused by the user's rule for an `if` that picks a slice or a whole list, as a method giving a whole list fits too. The plan hadn't seen it.
- Found by running it beside other rules: `gs[i].row(0).append(1)`, with `gs` a `List[T]`, crashed the compiler, as the element wasn't first made a place (`lookedAt`), which a function's own call does.
- A plant that went uncaught showed a check for converted numbers did nothing, `fits` never converting; it was taken out.
- Found, older, in the bug round: a function taking an interface isn't told where it is written of `print(t.xs, t.grow())`, and one line is told twice.
- Planted bugs caught: 6 of 6.

### `written-mut-function-types` (Dec 23 2026)

- `f: mut List[i64] -> mut List[i64]`, `-> mut slice List[i64]`, `-> mut i64`, `-> mut Ship` and `-> mut T`. Nothing new while running: a call through `f` is a direct call of the function given.
- What fits is asked in one place for interfaces and function types (`givenMisfit`), so the messages are the same; `givesLook` became `givenBack`, one of four.
- Found by running it beside other rules, both older, in the bug round: with `mut g`'s type left out, `f(g)` isn't held to `f`'s type; `f: mut (i64, List[i64]) -> nothing` is refused.
- Planted bugs caught: 6 of 6.

### `random-written-mut` (Dec 23 2026)

- The random programs write `-> mut List[i64]`, `-> mut slice List[i64]`, `-> mut i64`, `-> mut T` and `-> mut Ship`: ten functions and methods by a coin each, beside the same first line worked out; one changing what a call of itself gives, always written; an interface; and three function types, given named and unnamed functions.
- Python copies a slice and can't change a number where it lies, so the prologue has a `Part`, which writes into its list, and a changed number is written as `a[1] = 9` there.
- No bug found in the compiler.
- Planted bugs caught: 3 of 3, after four were replaced. Two only loosened what is refused, which correct programs can't show; two crashed the compiler, which is no catch.

### `written-mut-docs` (Dec 23 2026)

- Docs and cheat sheets for `-> mut`: the functions sheet was 76 bytes under its budget, so changing through what a function gives back has a row of its own in the collections sheet. Each form in it was run first.
- The lessons on lists and on names moved up from the phase's end to right after this step (the user's question: why was the ship of Theseus so far down?).
- Seen: a mistake about a list still points to `caracal learn structs`, as no lesson on lists exists; the lists lesson's step says to change that.

### `lists-lesson` (Dec 23 2026)

- Lesson 9, `caracal learn lists`: the page was shown to the user first and is built as shown. Functions as values to blanks are now 10 to 14; `caracal learn structs` and the messages go by name, so nothing else changed.
- `list-type-unknown` and `resized-in-loop` name it. The entry above has this wrong: the kinds naming `structs` are mostly about `mut`, and list mistakes named no lesson.

### `check-claims-rule` (Dec 23 2026)

- A rule in the docs rules, the user's yes at a mistake's fourth time: a claim about what Caracal does is checked before it is written down. Weighed: no new rule, one line less to read, but a wrong claim then stays until someone trips over it. No hook, as no script can tell whether a sentence is true.

### `names-lesson` (Dec 23 2026)

- Lesson 10, `caracal learn copies`, "The same ship": the user's idea, the ship of Theseus, shown to them first and built as shown. Functions as values to blanks are now 11 to 15.
- New since the first draft: `museum := ship` handing a whole list over, as Python lets both names share it. A small struct, simply copied, became a sentence about numbers, as structs come later.
- `looked-into` and `used-after-move` name it.

### `slice-inputs` (Dec 23 2026)

- `mut xs: slice List[i64]` on functions and methods. The order of its four steps, the refusal last, shown to the user first.
- Written by hand first, `xs := mut p[0 ..]` in today's Caracal: eleven such functions ran right, so inside a function `xs` is just that, a named slice over what was given, and no rule had to be written again. Weighed: a flag asked about at each change of size, write, trade and `return`, a special case in each.
- The plan said nothing new while running. Measured: about 1 ns a call, 200 million calls of a function doing nearly nothing taking 0.2 s longer (laptop, each run twice, building included), as each call makes its own slice.
- Not in the tables of every use: inside, `xs` is the named `mut` slice they already have. The random programs get it in their own step, "The random programs write slices".
- Planted bugs caught: 3 of 3.

### `slice-function-types` (Dec 23 2026)

- `f: mut slice List[i64] -> nothing`. Named functions are held to their first line, those with no type written to their body, where they are given.
- Weighed for the second: telling it at the call inside, `f(u[0 .. 1])`, which needed no code, but blames the function that asked rightly, and says nothing where `f` is never called with a slice.
- Seen while building: the parser would have let `(f64, mut mut List[f64])` through once `slice` could follow `mut`; a test has it now.
- An older gap, found by a harder program: where a function is checked as it is written, a slice given to `f` counted as resized, so `f(u[n ..])` was refused if `u` was a `mut u: slice` used again. A direct call never did that; `callAsked` now asks the same.
- Not in the random programs: they write no slices yet, a step of its own.
- Planted bugs caught: 6 of 6, after one was replaced that undid only half of a fix.

### `slice-interfaces` (Dec 23 2026)

- `mut xs: slice List[i64]` in an interface's line, the third of the four steps. A method is held to its first line, one with no type written to its body.
- The second is told at the struct's `implements` line, or where the struct is given if it has none, never at the call inside the function taking the interface, which asked rightly. So what calls gave such a method is left out once it is told: a direct `ship.paint(u[0 .. 1])` elsewhere shows only after that mistake is fixed.
- Found while planning: of two interfaces asking one type for the same method, the first one's line stood for both, so a `slice` only the second says would have been lost.
- A harder program (methods calling themselves and each other through interfaces, a blank's type, a struct with a check) found no older bug this time.
- Planted bugs caught: 6 of 6.

### `slice-refusal` (Dec 23 2026)

- A written `mut xs: List[i64]` refuses slices, the last of the four steps.
- A function that also grows its list keeps the older message, naming the line that grows it: offering `slice` there would only lead to the next error. So the refusal waits until every body is checked, though the first line alone decides.
- Handing a list on with no type written counts too, `bare(mut xs) := double(xs)`: else `bare(u[0 .. 1])` would give `double` the slice its first line refuses.
- Found by the first small program: a mistake in a function taking `f` was told where the function is written and again for its call; now once.
- 72 older tests gave slices to a written `mut xs: List[i64]`, all refused as meant; they say `slice` now. The table of changes got a function for each kind, `fill` and `fillPart`, so whole lists stay tested.
- Left as it is: where the list's type isn't written, `loose(p: Plain, mut u) := p.paint(u[0 .. 1])`, the method given decides, not the interface's line, as the function is only checked at its calls.
- Planted bugs caught: 3 of 3.

### `readme-tidy` (Dec 23 2026)

- The README's long paragraphs made lists, its young state said at the top (the user's ask). Its claims checked: `print(42)` is 10.5 KB, not 8.
- The speed number waits for the particle box (the user's choice).

### `slices-lesson` (Dec 23 2026)

- Lesson 11, `caracal learn slices`, a train too long for its platform: the page was shown to the user first and is built as shown. Functions as values to blanks are now 12 to 16.
- `slice-cant-resize` and `slice-length-mismatch` name it. Forgetting the word `slice` on a function still names the lesson on functions, as its kind is shared with other wrong inputs.
- Left out to keep it short: `..<` in a slice, and two slices of one list in a call.
- Naming a lesson changes `kinds.def`, read by 203 of the 292 C++ files, so two words cost a build of 8 min 22 s on the laptop. By Ninja's log four ran at once and 204 files took 1939 s of work, 9.4 s each, the laptop's usual pace: 27 builds logged since Dec 22, 19:33, took 1.9 to 3.4 s a step, this one 2.3. A table of their own for the lessons is on the roadmap (the user's yes).
- It looked at least 2.6 times slower than Dec 22's "full build" of 3 min 4 s, and that was the mistake: its own output says 76 compilers, 9.7 s a file. Found with the user and two other AIs asking on, after the old code (`f3046cc`, two files, as slow as today's), Defender (a tenth of a thread), the clock (about 4.2 GHz with four compilers) and the file system were each ruled out.
- Where a compile's time goes, `check.cpp` alone: 18.7 s, of it 17.2 s the compiler's own work and 1.0 s Windows'. Reading its headers takes 0.4 s; the text they make, 3.7 MB, compiles in 16.5 s without them.
- The page's one line not run before it was shown, `lesson:`, was wrong by a bare `|` above it; the lessons test caught it.

### `eight-compilers` (Dec 23 2026)

- The laptop's limit goes from four compilers to eight (the user's choice), after a full build with eight: 316 object files in 5 min 36 s, never out of memory (`docs/architecture/build.md`). Four beside a big game was chosen first, then dropped the same day: the user pauses development while playing.
- The gain is not known exactly: the same files' last times in Ninja's log, from builds with four, add up to 2976 s, so about 12 min 24 s with four. But they were 9.4 s a file against 8.1 s with eight, when more at once should make each slower, so something else slowed the older builds.
- Task Manager showed 3.20 GHz, the base speed, while Windows' counter "% Processor Performance" gave about 4.05 GHz: the counter is the one to read here.

### `typed-looks`, the word built (Dec 23 2026)

- `row: look List[i64] = grid[0]`, decided on Dec 22; the user gave the go for the plan, with where the word is an error.
- Only a check before the name is defined, so no rule of looks and nothing in lowering changed.
- Missed in the plan, found while writing the tests: older messages offer `mut` or `.copy()` as a fix, which on a line saying `look` gave a second error; the fix takes the word out now.
- The random programs write it before rows, slices given back and structs.
- The message file crashed the compiler at first: the search for a `T` in the type read the function around it, and a script's own line has none.
- A whole variable stays refused inside an `if` too, `if c then mine else theirs`, as with no type written; its message still says "can't be moved".
- Planted bugs caught: 6 of 6.

### `random-slices`, the random programs write slices (from Dec 24 2026)

- **Rows and ships:** until then no program wrote `x[1 .. 3]` itself, only slices of numbers that four functions gave back. Now slices of `g`, `h`, `fleet` and a ship's `rows` are written into, traded, looped over with `mut`, and copied and grown. No compiler bug found in 1000 programs.
- Two slips of the tool's own: slice lines behind an `if` almost never ran for the fleet, and one line drew its random number once per language, so 53 programs "failed".
- The tool's tests make each program once and share it, 19 s to 13 s; a pattern of one ran on across lines and is held to one.
- Planted bugs caught: 3 of 3.
- **Numbers:** slices of lists, of a grid's rows and of a ship's points, read, looped over, filled, overwritten, shifted onto themselves, traded and copied to grow. Their ends are left out or not, `..` or with `<`, counted from the back, or from `n`; the slices of rows got the same ends, but for those from the back. No compiler bug found in 1200 programs.
- Each statement uses three slices in a row: with one, some uses came 0 times in 500 programs.
- A trade that did nothing looked like a compiler bug: `caracal.exe` still held a planted one, as `plant.py` rebuilt nothing after plants tried only on the random programs. It now rebuilds what may hold one.
- Planted bugs caught: 3 of 3, after one that changed only an error message's text was moved to the code it was meant for.
- **Named and given to functions:** slices of numbers, rows and ships, with a type or without, to change or only to look, picked by an `if` in one line or in its branches, and given to five functions, two slices of one list in a call too. No compiler bug found in 700 programs.
- One slip of the tool's own: a name an `if` picked was given beside a list it might be part of, which Caracal rightly stops.
- New kinds of statement made the older ones rarer, and a test saw two gone: each program got one or two statements more.
- Not written yet: a slice given through a function's type or an interface that says `mut slice`.
- Planted bugs caught: 3 of 3.

### `comparing-lists-research` (Dec 24 2026)

- How other languages compare whole lists and each element, saved before the decision, which the user put off to a new session ([research](research/COMPARING_LISTS.md)).

### `comparing-lists-decided` (Dec 24 2026)

- `xs == ys` is one answer for the whole list, the user's choice: `==` is a test, not an operation. Nothing built yet; how each element is tested is the next decision ([comparisons](design/comparisons.md)).

### `each-element` (Dec 24 2026)

- `each xs > 0` tests each element, the user's choice over the dot, `.>`; it covers one test, and more needs brackets, by the rules already there ([comparisons](design/comparisons.md)). Nothing built yet.
- `each` was called free to use before a search found it as a function's name in lesson 12 and in tests; it becomes a keyword and they are renamed, a step of its own.

### `each-keyword` (Dec 24 2026)

- `each` is a keyword before its tests are built, as every decided word is ([names](design/names.md)): used as a name it is told so, and `each xs > 0` says it isn't built yet.
- Lesson 12's function `each` is `callOnAll`, the user's yes: `forEach` would stand beside `for` and `each` as a third thing.
- In the tests it is `call` or `item`, four letters too, so no column in an expected message moved.
- Planted bugs caught: 2 of 2.

### `phase-6-name` (Dec 24 2026)

- Phase 6, "Arrays", is "Maths on whole lists, and grids", the user's choice: the list is the maths array, so the old name read as a second type.
- Building `each xs > 0` moved there from phase 4: phase 4 holds lists, phase 6 calculates with them. `xs == ys` stays in phase 4.

### `session-end-each` (Dec 24 2026)

- Session's end: calling `each` free to use before searching for it as a name joins MISTAKES.md; Rust's `==` on its vectors is listed to be checked.

### `phase-6-moves` (Dec 24 2026)

- Two more go from phase 4 to phase 6, the user's choice: building decimal ranges, `0.0 .. 1.0 by 0.1`, beside the range by its number of points, and `min` and `max` of a list, beside `sum`. `min(a, b)` and its `nan` stay in phase 4.
- Comparing, searching, sorting and joining lists stay in phase 4: everyday use of a list, no maths on one.

### `every-part-smaller` (Dec 24 2026)

- `<` on tuples and lists asks every part, the user's choice against dictionary order, which was recommended: `==` already asks every part, dictionary order hides a ranking of the parts, and sorting needn't shape what `<` means.
- "Every part smaller" had been called maths' product order in tuples.md; that one lets parts tie if one is smaller. Both were weighed apart.
- The message "their order waits for sorting" stays until `<` is built.

### `lengths-that-differ` (Dec 24 2026)

- `<` between lists of different lengths stops the program, the user's choice: `==` has an answer there, `<` has none.

### `names-off` (Dec 24 2026)

- A function takes the names off a tuple, instead of one comparing two whatever their names: with `<` decided the same day, a comparing function would have covered one sign of six.
- It is a method, `b.values()`: as a built-in function `values` would be taken from every program, `examples/interference.car` among them.
- It takes off every name, however deep in tuples, the user's choice: the outer ones alone would leave a clash inside with nothing but rebuilding by hand.

### `list-equality-plan` (Dec 24 2026)

- The plan for building `==` on lists, saved for the next session ([research](research/COMPARING_LISTS.md)); making it turned up `(x, 1) == (0.1, 1)`, false with `x: f32 = 0.1`.

### `check-left-out-reasons` (Dec 24 2026)

- A line in the `plan-change` skill, the user's yes at a mistake's sixth time: the reason an option is left out is checked like an example, and so is what a term means. Worse than a wrong example, as the user never sees the option. Not a hook: a script sees that a program ran, not whether it was the one the claim was about.
- The user asked whether it changes any choice: no. Last session's messages show both claims were put right before they chose `b.values()` and "every part".

### `written-tuples-meet` (Dec 24 2026)

- `(x, 1) == (0.1, 1)` with `x: f32 = 0.1` was false without a word: a written tuple was made whole, its 0.1 an `f64`, before it met the other side. Each written part is now compared as it would be alone.
- Not as planned: giving the whole written tuple the other side's type would have made `(u, 1) == (300, 1)` an error, where `u == 300` is a warning. Part by part, both warn.
- The same cause, found by trying the forms beside it, and mended with it: a chain, `(x, 1) == (0.1, 1) == (x, 1)`; a u64's largest in a written tuple, refused; `(pair, 1) == (Pair(1, 2), 1)` with a `Pair[f64]`, refused; and without any tuple, `x == (if c then 0.1 else 0.2)`, false for an `f32`.
- Caught by its own test: a struct holding a list, moved into a written tuple that is now never made whole, was never freed. It goes to a nameless variable, as a part taken out of a nameless value does.

### `list-equality` (Dec 24 2026)

- `xs == ys` and `!=` on lists and slices of numbers and bools, as planned: a hidden function per pair of list types, made by the checker, so the elements go through the same `comparison` as two numbers alone.
- The lists pass what an argument only looked at does, so a list changed earlier on the line, one still waiting for its type and one with no name to free needed no rules of their own.
- Not in the plan: a chain, `xs == ys == grow(ys)`. A number's value is kept for the next comparison, but a list's is where its elements lie, which `grow` may move; the chain now goes on from `ys` itself, and the line is refused as `xs == grow(xs)` is.
- Found beside it and left (bug round): numbers an `if` picks inside a list, `xs == (if c then [0.1] else [0.2])`, are `f64`s beside a `List[f32]`, so never equal.
- Caught by the whole suite, not by the tests picked by name: refusing every tuple with a list anywhere in it also refused `(ship, 1) == (ship, 1)`, whose struct has its own `==`.

### `list-equality-inside` (Dec 24 2026)

- `==` and `!=` on lists of anything `==` compares, and lists inside structs and tuples. The hidden function already compared its elements as any two values are, so what was new is written lists and what is told.
- A written list's numbers take their type place by place. Taking or leaving the other side's type whole would have made `[(0.1, 1), (0.2, 300)]` beside a `List[(f32, u8)]` all `f64` and `i64`: one 300, and every 0.1 silently unequal.
- An older bug found while planning, fixed here as the step builds on it: with an `==` or `<` by hand on a struct holding a list, `p == grow(p)` compared the list's old memory, and printed `true` for lists of 52 and 1. It is refused now, as it was for lists alone.
- An `==` by hand comparing lists of ever bigger pairs would have kept the compiler making copies without end, as the hidden function between two copies hid who asked. It carries that on, and stops at 128.
- Planted bugs: 6 of 6.
- The user's choice at the mistake's 13th time: operators by hand join the every-use tables, which had calls, methods and function values but no operator. Weighed: only this bug's own tests, so the next gap waits to be stumbled on.

### `every-use-operators` (Dec 24 2026)

- Operators by hand in the every-use tables, 8 tests: the compiler was right in every case. The six comparisons in one test took 9.3 s alone and passed 10 s beside others, so they are three tests, by operator. Planted bugs: 3 of 3, the bug of Dec 24 itself caught by all three.
- Trying what the tables leave out, `+=` and chains, once by hand found an older bug: `s += eat(s)` adds to an emptied `s`, as a `+=` never notes that it reads its left side. On the roadmap, not fixed here.

### `plus-equal-kept` (Dec 24 2026)

- A `+=` on a value holding a list never counted as reading it: `assign` dropped that use for every assignment, right for `=` alone. So `s += eat(s)`, and wider than first seen, `r := s` then `s += t`, added to an emptied `s`. Both are told now.
- The tables were slower than expected (the user's question). Measured: no fault of the checker's, 97% is LLVM at `-O2`, about 10 ms a case of any kind. The comparison test had about 470 programs in one test; the guess that `<=` runs two operators was wrong.
- Planted bugs: 2 of 2.

### `list-equality-blocks` (Dec 24 2026)

- `==` on lists timed beside C++: level for decimals, up to 2.3 times slower for `i64`, 7 for `u8`. Lists of one number type now go a block at a time ([numbers](research/COMPARING_LISTS.md)): 1000 elements 1.25 to 3.5 times faster than C++.
- The plan was bytes, as Rust does. A trial showed blocks nearly as good or better, and right for decimals too, so the user was asked again.
- The first version made short lists up to twice as slow, and lists differing at once 5 ns slower, where the user had been told about 1. Found by timing just those; now the first pair is compared alone, and fewer than 16 elements go one by one.
- A guess that didn't hold: index checks stopping LLVM's vector code. The C++ trial with them added was as fast.

### `random-list-equality` (Dec 24 2026)

- The random programs compare lists, slices, and ships, tuples and stacks holding lists: 1000 programs, no compiler bug found. Planted bugs: 3 of 3, one of them a comparison that frees what it only looks at (40 of 150 programs).
- A fourth plant, the parameters' role changed, was missed: the role decides messages only, and `Function::keeps` who frees.
- Two gaps found, refused rather than wrong, both in the bug round: `alike(xs, [])` and `k == Stack()` say the empty one's type is unknown.
- A plant that didn't compile was reported as caught, as the random programs' own failed build is an exit code of 1; in the bug round.

### `lesson-comparing-lists` (Dec 24 2026)

- The Lists page has a section on `==` and `!=`, a quiz beside its answer key, its text approved by the user. The README and the cheat sheet already said that lists compare whole.

### `values-into-lists` (Dec 24 2026)

- Decided, not built: `b.values()` drops the names of tuples in a list inside the tuple too, for the reason it goes into tuples inside tuples.

### `tuple-values` (Dec 24 2026)

- `b.values()` built as a look a call gave back, with no new instruction. A written `-> look` goes by types, so names had to stop counting there, or a caller could free what it still looked at.
- Planted bugs: 6 of 6, one missed first: no test had a call of itself before the `return` that gives back its tuple.
