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

---

## Phase 4: Ownership and structs

### `readme-rewrite` (Dec 8 2026)

- The user asked whether the README was up to date and as well written as it could be. Its only program needed arrays and plots, so nothing in it ran; its status was a history by phase; the lessons were one link inside a paragraph.
- Phase 3's review had missed `caracal.exe run fib.car`, which fails from the repo root: it read the README's words but ran none of its commands.
- It opens with a short projectile program, run before committing; the pendulum stays, marked as not running yet. New: the lessons, an error message, what works today, how memory will work, and that there is no licence yet.
- The docs check now fails when the README misses a lesson. Planted bug caught: the last lesson skipped.

### `review-bugs` (Dec 8 2026)

- The user chose A: a written decimal too large for its type is an error, as `300` for a `u8`. `1e400` had been 0.0 because `from_chars` leaves its value unread when out of range; `10^400` meeting an f32 was 0.0 the same way.
- An f64 is settled when the number is read; an f32 only once the number meets one, so an operand remembers the number too large for an f32 (`tooLargeForF32`) through sums, powers, `sqrt` and `clamp`.
- A comparison never refuses (comparisons.md), so `x < 1e39` on an f32 becomes `x < inf`, and `x > 1e39` becomes `x >= inf`. `x < 10^39` had been refused, against that rule.
- `0:0` in a call stack: LLVM joined two calls of the same error function. Ordinary calls, one in each branch of an `if`, lost their line too. Both are `nomerge` now; compile time didn't move (19.7, 20.4 and 137 ms for the three examples).
- The cache's key now lists the settings of all four layers that decide what is built or refused, so a lower `wholeNumberBits` also refuses what a higher one built.
- Planted bugs caught: either `nomerge` dropped; a formula forgetting its large number; `<` and `<=` swapped past every decimal; too small read as too large; `lower/`'s settings out of the key. The branches test needed three tries before LLVM kept both branches for its plant to show.

### `mistakes-split` (Dec 8 2026)

- The user's idea: fixed mistakes in a file of their own, so the one in use stays short; fixed means a hook, check or test stops it, and such a stop is no longer counted (heredocs stood at 70, all but 3 blocked by the hook).
- Lines that were one mistake under several names were merged, which showed three past 3 with nothing proposed: a new type not tried in every operation (3), `tests.exe` not started from a script (6), a find-and-replace matching nothing (5).

### `for-underscore` (Dec 8 2026)

- `for _ in 0 ..< 3:`, decided Dec 2 and never built. The `_` is the node an unpacking's `_` already was; the loop counts in a local never put in scope, so nothing can read it and loops inside each other don't clash.
- Lowering needed no change, so such a loop costs what any other does.
- Planted bug caught: the loop counting in the function's first local. It made the test's program loop forever, and `tests.exe` then hung past Bash's `timeout` (MISTAKES.md).

### `watchdog-exit` (Dec 8 2026)

- The user asked why the tests' timeout hadn't stopped `for-underscore`'s 10-minute hang. The watchdog had fired, but its `_Exit` runs every DLL's tidying, where LLVM's thread pool waits for threads Windows has stopped: phase 2's hang, by another way out.
- Confirmed by the new test on the old code, 3 runs of 3: `TIMED OUT` printed, the program never gone. `TerminateProcess` skips the tidying.
- A test's program gets 4 s, not 10: two looping runs had outlasted the test's own 10 s, so the whole run was stopped instead of one test failing.

### `every-type-test` (Dec 8 2026)

- The user's go for the test proposed at the third crash from a type not tried in an operation. Its rulebook agreed with the compiler on everything but one pair of types: a number `in` a tuple crashed it, the fourth such bug.
- Found by accident: the test's program, thousands of lines in one script, didn't link at all. A function with over 4 KB of variables calls `__chkstk`, decided as ours on Dec 1 and never built; phase 4's structs and lists would have met it.
- The first two tests of `__chkstk` passed with it doing nothing: variables written in order touch every page themselves. Now all but the last are skipped.
- Planted bugs caught: `-> bool` accepted, the old crash; a whole number meeting a written decimal made an f32; f32 `//` giving the remainder; `__chkstk` touching nothing.

### `wrap` (Dec 8 2026)

- Decided Dec 3, built now. New question: a written number too big for its type inside `wrap`. The user first took Claude's recommendation, an error, then doubted it: whoever writes `wrap` asks for this. They were right: mod 256, 300 is 44, so the answer is the true one; Claude had called it "the code says 300 but the program uses 44". Only dividing breaks, so there it stays an error.
- Measured, as the design had claimed without a Caracal program: a loop of 2 billion `i * k + j < limit` took 0.24 s with `wrap`, 0.57 s without.
- Planted bugs caught: `wrap` never ending; a written number going round when dividing; a signed type gone round as unsigned; `// -1` forgetting to negate; `-` adding; `wrap(x) = 5` allowed.

### `design-audit` (Dec 8 2026)

- The user's go, after `__chkstk` turned out decided and never built: every file in `docs/design/` read against the compiler and the roadmap.
- Two programs tried about 100 claims, one right, one wrong on nearly every line. All held but the two help lines already on the roadmap.
- Twelve decided features had no line of their own: `memcpy` and `memmove`, `a if c else b` and functions as values, generics, `caracal check`, `assert`, layers, `fieldsOf`, the formatter, debug files, the rest of the maths functions, sets.
- `memcpy` can't be met yet: tuples of 400 decimals, copied, swapped and returned, built and ran at `-O0` and `-O2`.
- The user's rule from `wrap` went into DESIGN.md: a behaviour asked for by name isn't a mistake there.

### `help-lines` (Dec 8 2026)

- A lone `low` is told it's a part of `r`, with `r.low` as its fix, before any close name: the first tuple in reach with such a part.
- A script's variable used in a function is offered as `const g := 9.81` only when that would work: defined on a plain line, never changed, its formula made of what a const may hold. Otherwise only the parameter is offered, as before.
- Planted bugs caught: a changed variable offered as a const, by `+=` and by a swap; any name counted as fit for a const; the wrong tuple named.

### `learn-command` (Dec 8 2026)

- The user chose `lesson: caracal learn choices` under a message, the website's address to follow as a second line in phase 9. GitHub's address was left out: it holds the user's name and would break when the site comes.
- 24 kinds of message name a lesson. `mismatched-types` and `number-doesnt-fit` name none: no lesson teaches types or overflow yet.
- Found on the way: `caracal` wrote UTF-8 bytes to a console, which reads them by its old code page, so Greek letters in a message could come out as others. It now writes characters there. Programs' own `print` still writes bytes; that comes with text.

### `runtime-build-time` (Dec 8 2026)

- The user chose machine code made once for printing decimals, `sin`, `cos` and decimal powers, after asking whether programs were compiled more than once and what the 5% on powers meant.
- `compile_speed.exe`, best of 10: `fib.car` 21.9 ms, `fib_fast.car` 21.8, `projectile.car` 21.7, which had been 137.
- The first prototype made `cos(angle)` in a loop 16 times slower: LLVM no longer saw that its answer never changes, and is now told. Decimal `%` was 40% slower behind a call, so it stays bitcode.
- `print`'s options went through one function for every kind of value, which carried 17 KB into a program printing whole numbers in columns; now one function a kind, 1.5 KB.
- Planted bugs caught: the maths functions not told pure; no section per function; `decimals` bringing the table of powers of ten; a negative cell without its minus worked out; `inf` and `-inf` swapped.
- checker.md was at its budget: calls, defaults and copies split out into calls.md, and what it had no room for written in.

### `research-structs` (Dec 8 2026)

- Two research passes, side by side: structs as a user sees them (STRUCTS.md) and ownership underneath (OWNERSHIP.md), each also looking for holes in the decided rules. The largest: nothing let a function store a big value, so not even `list.append(text)` had a rule. The rest are in DESIGN.md, "Still open".
- Seven decisions, the user's: `keep`, versions of operators only, an operator defined as it is used, building as a call, `==` and printing automatic, a small value copied when one call reads and changes it, no `mut` at a call.
- `mut` at the call was first recommended. The user asked whether a function's logic doesn't already show it; a call alone on a line does, so the recommendation changed.
- `keep` is reserved now. Its test failed before the word was added to the list.
- `mut` and `keep` moved from functions.md, near its budget, to parameters.md.

### `memory-copies` (Dec 8 2026)

- `memcpy` and `memmove` are one copy, right for any overlap: LLVM may copy a value onto itself, and one comparison costs little. Speed waits for phase 4's benchmark.
- Planted bugs caught: always copying upwards, the last block read late, a lone byte lost, a helper calling another. Without `-ffreestanding` the runtime doesn't build at all, as LLVM libc's headers then want `stdlib.h`.
- No Caracal program calls them yet; the first large struct will.

### `small-structs` (Dec 8 2026)

- A struct is a type with named parts, as a tuple, and a definition called as a function, so fields by name, defaults and their messages came almost free from the user's choice that building follows a call's rules.
- A part of a variable was read by loading the whole tuple, and changed by rebuilding it and storing it whole: the cost grew with the struct, not the field. Both are one step to the part now, for tuples too; `withPart` is gone.
- A loop of structs is broken at the field that closes it. Taking out the first step instead could leave another way round.
- A struct's message says "`y` is missing", as decided; a function's still says "`f` needs an argument for `y`".
- Planted bugs caught: the path read back to front, `:=` printed for `=`, the whole read kept, only the first field compared, two structs made one type, a loop of structs let through.

### `methods-and-mut` (Dec 8 2026)

- The user chose R: a field and a method never share a name, as things that aren't the same shouldn't be named the same.
- A method is an ordinary function whose first argument stands before the dot, so copies, defaults and named arguments worked at once.
- A `mut` parameter is the caller's own variable, by its address. `noalias` waits for its own step.
- `mut` is the first thing that can change a variable in the middle of a line. Variables were read as late as possible, so `x + bump(x)` would have used the new `x`; those still waiting are now read before such a call. One read before an `and` had to come before the `and` itself, as its right side may never run.
- The "can't change a parameter" message now offers `mut` too, beside copying into a variable.
- A function's or method's name alone on a line, its brackets forgotten, did nothing in silence; it is an error now.
- Planted bugs caught: no early read before a changing call, nor before `and`, nor of what a method is called on; a `mut` parameter made a copy; overlapping parts let through; a changed part read first; the call stack without the struct; a field and a method sharing a name.

### `own-operators` (Dec 8 2026)

- The user chose T: `a += b` is always `a = a + b`. It came free, as `+=` already went through the same code as `+`.
- A definition is a function with a symbol instead of a name, so bodies, return types and the call stack were there already. An operator can now pause the body using it, as a call does, when the version's return type is left out.
- Versions are listed under each struct they take, not in one list by symbol: a program with many structs would otherwise search all their `+`s at every `+`.
- One mistaken definition first silenced every "isn't defined" message; now only its own symbol's.
- Planted bugs caught: the exact version not preferred, an operator not waiting for its body, `!=` made `==`, the swapped line offered for `/`, a version defined twice, `==` by hand ignored inside other structs. One got through, a chain going on from its left side: with an ordinary `==` the two can't be told apart, so a "near enough" one tests it.

### `whole-meets-own-operator` (Dec 8 2026)

- The user chose V: `v * n` works with `n` whole and `*` written for an f64, as `n * 0.5` does. It reuses the numbers' own `meets` and `widened`.
- `n * v` with only `v * k` defined now gets the better help too, the swapped line to add.

### `large-structs` (Dec 8 2026)

- A large struct's value is now an address, all of it in `lower/`: the checker and the checked program are as they were.
- Building gained most: 200 functions passing a 1600-byte struct took 72 s, now 0.35. LLVM was handed 200 separate numbers at every call.
- Measured limits, not Odin's 16 bytes: 32 bytes and 8 numbers ([the table](architecture/large-structs.md)).
- Our own `memcpy` had never been called by a program, and crashed on addresses not a multiple of 16 (MISTAKES.md); fixed.
- The whole suite also passed once with every tuple and struct by address, but for the two tests of the limits themselves.
- Planted bugs caught: a read never copied, a call's own change not counted, parts apart copied, a copy half as long. One got through, a part outliving the struct it lies in; it has a test now.

### `decide-interfaces` (Dec 8 2026)

- The user chose fitting by methods with an optional, checked line. `Square: HasArea := struct` was recommended first; the user asked about long lists, and it can't be split over lines, so the line went inside the struct.
- The user chose `implements` over the recommended `fits`. It is a keyword now; in a struct it says "isn't built yet".

### `this-type` (Dec 8 2026)

- The user chose `ThisType` for "the type that fits this interface", after finding that `SameType` reads weirdly: read aloud, `ThisType` is the one that makes a sentence. It is a keyword now, the first with capitals.

### `interfaces` (Dec 8 2026)

- A parameter taking an interface is one with its type left out, its argument checked first. Copies, defaults, `mut` and the call stack worked at once.
- A struct's `area(self) := ...` says no type, so whether it fits can need its body checked first. The pausing made for calls does it.
- A struct's method may itself take an interface, so "does it fit?" can ask itself; the answers taken on trust on the way aren't remembered.
- An older bug turned up: `const b := g(1)`, `g`'s type left out, gave no message, and `print(b)` then printed nothing. Now it's refused as any call in a const is.
- Planted bugs caught: `mut` the wrong way round, `ThisType` kept inside a tuple, `/` on whole numbers, an unsigned `-`, a wrong type given, answers taken on trust remembered, one lack told twice, an inner interface not checked, no pause at a call or for a default. The last had no test; it has one now.

### `implement-wording` (Dec 8 2026)

- The user asked what "doesn't fit" meant, so the message now says "doesn't implement", the word in the code.

### `interface-promise` (Dec 8 2026)

- The user chose N, decided only, not built: a function taking an interface uses only what it asks for. Two parameters of one interface may be two types, so `a + b` then needs `[T: Adds]`; the two are built together.

### `interface-fields` (Dec 8 2026)

- The user chose S: an interface may ask for a field. Asked whether it replaces getters and setters: yes, those that only hand a value over.
- A struct's field line and an interface's share one reader, so the messages are the same.
- Planted bugs caught: a field of another type let through, a tuple's part not counted.

### `research-generics` (Dec 8 2026)

- Rust, Swift and Carbon check a generic body once, where it is written; GCC, tried here, only per call. `ThisType`, a type no value has, is already the kind of thing Swift puts in `T`'s place.
- The decided `double(x: Numeric) := 2 * x` wouldn't pass the decided check: nothing yet lets an interface say that a written `2` may meet its type. Four questions go to the user before building.

### `decide-print-anything` (Dec 8 2026)

- The user chose A, decided only, not built: `print` takes anything inside a function taking an interface. They asked first what it would show: the real value, `Circle(radius = 2.0)`.

### `decide-written-number-interface` (Dec 8 2026)

- The user chose D, decided only, not built: an interface asks once that a written whole number can be its type, not once for each operator.

### `decide-whole-to-decimal` (Dec 8 2026)

- Asked whether `biggest(n, 2.5)` should convert `n`, the user asked why not, "when that's the only solution anyway". The recommendation had rested on "function calls don't convert", which was only built so, never decided; so the question became the bigger one, and the user chose M: it converts everywhere. Decided only, not built.

### `last-for-end` (Dec 8 2026)

- Claude kept tripping over keywords as names, so the user asked whether `last` would be better than `end`. Nothing indexes yet, so only the keyword and the docs changed. Three test programs had a variable called `last`; a count in the user's projects showed `end` is still the commoner name.
- `no-first`: the user then weighed `first` beside it and chose to leave it out.

### `generic-blanks` (Dec 8 2026)

- A parameter that is a `T` is one with its type left out, as one taking an interface is, so copies, defaults, `mut` and the call stack worked at once. The day's rule for whole numbers decides `T`: `sum(n, 2.5)` is a sum.
- Planted bugs caught: a misfit let through, only `mut` arguments converted, `where` defining blanks, a generic method's joined types unused. That last had no test that could see it; now it has. A fifth, written numbers deciding first, changed nothing, so the order went.

### `decide-number-too-big` (Dec 8 2026)

- The user chose P: `300 * x` is fine for any `Numeric`, and an error where a `u8` is passed. Their reason is better than the one offered: too small isn't the same as not numeric.

### `whole-to-decimal` (Dec 8 2026)

- The user asked for it "everywhere sensible". Sums already had the conversion, so each place asks `meets` instead of `fits`; tuples were new, converted part by part.
- Left strict: a `mut` parameter, which changes the variable itself (its message now says so), what a method gives an interface, and two `return`s of different types with no `->` written, the user's own rule of Dec 2.
- Planted bugs caught: a tuple's parts all the first, `mut` taking anything, clashing part names let through, in a kept tuple and a written one.

### `decide-untyped-helper` (Dec 8 2026)

- The user chose H, decided only, not built: a function taking an interface may call a helper with no types written, which is then checked as if given "something with an area".

### `decide-written-whole` (Dec 8 2026)

- The user chose F, decided only, not built: the line is `writtenWhole -> ThisType`, by name, not by the example `2 -> ThisType`.

### `interface-check` (Dec 8 2026)

- The type standing for "anything that fits" is to the checker a struct with just the members asked for, so fields, methods, `mut` and passing it on worked at once; only operators, written numbers and messages needed code.
- Checked after the whole program, on copies thrown away, so nothing it makes reaches the .exe.
- Found while building: `x^-1` is a decimal for a whole `x`, so an interface's `^ -> ThisType` can't be trusted there; and a struct may name a method's parameters otherwise than the interface, so an argument by name is refused.
- `design/structs.md` was full, so the interfaces' rules moved to `design/interfaces.md`, whole.
- Planted bugs caught: two parameters sharing one type, a decimal where only whole numbers are asked for, a mistake told again in the copies, types not put in at a call, copies joining the program, defaults' helpers unchecked, a negative power let through, first-line messages swallowed. `==` taken as given when handing a value on had no test; now it has.

### `ordered-before-private` (Dec 8 2026)

- The user chose A: `<` with `Ordered` comes next, and `private` waits for phase 5's `import`, as in one file it hides nothing.

### `research-ordered` (Dec 8 2026)

- Swift and Julia make `<=` from `<` in two ways, which disagree on `nan` and on two values level in order but not equal; so it is the user's to choose.

### `decide-less-or-equal` (Dec 8 2026)

- The user chose B, decided only, not built: `<=` is "`<` or `==`", a hand-written `<=` used instead, with a warning where `<` compares fewer fields than `==`. Claude first recommended "not `b < a`"; the user's liking for the maths led to a second look, which changed the recommendation.

### `own-order` (Dec 8 2026)

- The user chose D: `Ordered` is built in, no import. Numbers fit it by the rule already decided, decimals with their `nan` too.
- It is put together in the checker, not read from Caracal source, as the checker reads one file's tree until phase 5's modules.
- Found while building: "ask for it in `Ordered`" can't be followed for a built-in interface, so that help says to write one of your own.
- Planted bugs caught: `>` not turned round, `<=` without its `==`, a `<=` by hand ignored, a chain going on from its left side, an `==` by hand ignored in the warning, `<=` not given by `<` when asked for, the offered line the wrong way round, a side used whole taken as no field, a broken `<` not silencing `>=`. The chain and the last two had no test at first; now they have.

### `session-end-64` (Dec 8 2026)

- The checker's table of files now lists the two for operators; Mojo's `Comparable`, known only from a search's summary, is on the list to check.

### `conditional-values` (Dec 8 2026)

- `a if c else b`, researched first. The user chose brackets round a side with an operator, none for several in a row (brackets or several lines as best practice), and a whole number becoming a decimal beside one.
- The condition is written second and runs first, while the checker reads the tree front to back: the walk jumps, so the tree stays as written and nothing recurses.
- The first value's conversion needs the second's type, known only after the second's code: `choiceFirst` goes back to the first branch's end, so every operand still comes from an earlier instruction.
- `else not b` had been refused with the other operators; a test showed it reads only one way, so it is allowed.
- Choosing between two large structs copies nothing: the choice is one of two addresses.
- Planted bugs caught: the two values swapped, the condition turned round, a large struct read too late, only the first value's type tried, a decimal among written numbers missed, the wrong operator named, a power refused, written returns not joined.

### `session-end-65` (Dec 8 2026)

- The line rule ("an unfinished line goes on to the next") is a roadmap step of its own, no longer under the ticked `a if c else b`; the testing doc names the new operation.
- The user asked whether structs were done: `use Body`, `Pair[T]` and moves had no step of their own, and now do.

### `unfinished-lines` (Dec 8 2026)

- The user chose, one at a time: the operator last or first (both), a long `if` line's rest one level deeper than its block, and a piecewise function below its `:=` without `return`. They asked first whether the choice costs speed: none at run time, as the tree is the one-line one.
- Trying today's compiler for the research found a trap: `t := k` with an unindented `- p` below ran, and `t` was silently `k`. A value alone on a line is an error now; two old tests had held a bare `42` as fine.
- Lines are joined in the lexer, not the parser, so every look along a line in the parser works unchanged.
- A body that was one call gave nothing; it now gives what the call gives, as on the `:=` line.
- Planted bugs: 11, ten caught at once. The eleventh, lines joining at the same indent outside a function's first line, got a test of its own.

### `session-end-66` (Dec 8 2026)

- `unfinished-lines`' tests were written before its code but not run until after it: counted in `docs/MISTAKES.md`, now at 3, with a rule proposed.

### `research-function-values` (Dec 8 2026)

- Functions as values researched, then decided one at a time. The user asked of the first, "doesn't that make k a constant rather than a variable?": inside the function it does, so a warning was added for a `k` changed after the function was made.
- A long unnamed function needs no block: `t => damped(t, k, ω)` hands the variables on to a named one.

### `function-values` (Dec 8 2026)

- A function value's type is the function itself, so the copies per type and the methods' `self` did most of the work: lowering needed only a name for the call stack.
- Each unnamed function is a definition per body it is made in. One definition shared by a function's copies was weighed: fewer of them, but a const or a `T` it keeps can differ from copy to copy.
- The warning follows the instructions, not the text: going by lines would warn for a change in the other branch of an `if`, and miss one at a loop's end.
- The warning's help first said "make it again", which a variable holding another function can't do yet; trying it showed that.
- Found by odd programs: an unnamed function inside a default lent its inputs to the function's own first line; one in a const's formula crashed the check of defaults.

### `session-end-67` (Dec 8 2026)

- GCC's "dangling pointer" warning at the end of `BodyChecker::call` was seen in `function-values`' last build and not looked into: on the roadmap.

### `wait-mistake` (Dec 8 2026)

- The user asked why a wait went on after the tests had passed: `tail -f` doesn't stop by itself, counted in `docs/MISTAKES.md`.

### `roadmap-order` (Dec 8 2026)

- The user asked for the roadmap to be reordered rather than worked out of order: phase 4's open steps, scattered among the done ones, are now one list in working order.
- The rest of structs comes before lists, as `List[T]` reuses `Pair[T]`'s filled-in blanks; the benchmark comes right after the particle box it times.

### `two-possible-bugs` (Dec 8 2026)

- A generic function's `x => k * x`, used in another generic function, was refused ("`useIt` returns a T, but this is a T"): `T` was replaced inside tuples, not inside function values. Replacing the kept types alone isn't enough, as the body also rests on each `T` and const it names, so each set of types gets a definition of its own.
- Found while fixing it: a function with no inputs, `() => x`, cut the chain of calls that made a copy, so the 128-deep limit never counted and `grow(x) := (() => grow((x, 1)))()` compiled forever. A mistake inside one lost its notes the same way.
- GCC's dangling-pointer warning pointed at a list of help lines made inside `a ? b : c`; C++ keeps such a list alive to the end of the call, so no bug was found in our code. Filling a named list instead ended the warning.

### `suite-output-hook` (Dec 8 2026)

- Claude cut the suite's output short a third time; the user approved the hook. It blocks every pipe, not only `tail`, `head` and `grep`: any of them hides the exit code.

### `asked-in-unnamed` (Dec 8 2026)

- `adder[T: Times](k: T) := x => k + x` was accepted though `Times` asks for no `+`; so were `<`, `==`, `^` and a helper's `k + 1`. A function given back and never called had only the light check of an uncalled body, where an unknown input silences its operator.
- It is now a scratch copy with unknown inputs. That also ended a repeated message: such a function is a definition of its own for each body that makes it, and each told the same mistake.

### `decide-struct-blank` (Dec 9 2026)

- A struct's blank goes after its name, `Pair[T] := struct`, the user's choice: defined the way it is used.

### `session-end-68` (Dec 9 2026)

- Two questions asked and not answered are in DESIGN.md's "Still open" with their options: `row := grid[1]` and `f(p: Pair)`.

### `plant-tool` (Dec 9 2026)

- `tests.exe` not starting from MSYS2's Python had happened 8 times; the user approved one shared plant tool, ported from ClowderOS's, and the same fix in the message updater. Both now run from either Python.
- Changed from ClowderOS's: each set of test words is tried by itself first, a crash is no catch, and Python tools can be planted in.
- Its first run on itself, 9 plants, missed one: a test that passed for another reason than the one it names; fixed, then all caught.

### `decide-any-pair` (Dec 9 2026)

- A parameter `p: Pair` takes a `Pair` of anything, the user's choice: it reads as it is said, like `x: Numeric`.

### `decide-operator-blank` (Dec 9 2026)

- An operator's blank comes first on its line, the user's choice: a function's first line with the name left out.

### `decide-method-condition` (Dec 9 2026)

- A method may ask more of `T` than its struct, `total(self) where T: Adds`, the user's choice; lists' `sort` needs it.
