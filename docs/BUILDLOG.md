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

---

## Phase 4: Ownership and structs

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

### `research-struct-blanks` (Dec 9 2026)

- How to build `Pair[T]`: a type is its definition and what fills its blanks, as in Rust. Matching `Pair[T]` with `Pair[f64]` does tuples, `p: (T, T)`, the same way, so that step joined this one.

### `struct-blanks` (Dec 9 2026)

- Each kind, `Pair[f64]`, has a definition of its own, as if written by hand: building, defaults, `==` and printing worked at the first build, with no code of their own.
- A condition on a written type, `Sum[bool]`, is checked last, as whether a type has a `+` can need a body checked first. A line inside a generic function is kept as it is where written, so its mistake is told once, about `T`.
- `grow(p) := grow(Pair(p, p))` stops at the limit of 128, its types written as `Pair[Pair[Pair[…]]]`.
- The every-type test has a `Couple[f64]` among its values.
- Planted bugs caught: fields never given to a kind named early, a condition dropped, a line's first type kept, a struct in a blank not held, `T` meaning nothing in a default, a blank kept in what a call gives, a condition's body not waited for. The last had no test; it has one now.

### `written-pairs` (Dec 9 2026)

- The user chose that a pair written in place takes the kind it meets, `p: Pair[f64] = Pair(1, 2)`; until then it was an error.
- A written tuple already waited for its type, so a written pair became one to the checker, and returns, choices and nesting came with it.
- Building it at once and again when the kind is known was dropped: `huge: Pair[u64] = Pair(1, 18446744073709551615)` would be told its number is too large for an i64.
- Planted bugs caught: typed whole numbers, or typed tuples, keeping a pair from waiting, `==` and an operator going by the written pair's own kind, a `return`'s filler left the first kind's, a pair refused as its own kind, a pair no one takes not built. The typed tuples had no test; they have one now.

### `blanks-inside-types` (Dec 9 2026)

- A parameter keeps its type as written, `Pair[T]` or `(T, T)`, and a call's argument is laid beside it; a plain `T` became the simplest case of that, so structs' fields got `sides: (T, T)` with no code of their own.
- `p: Pair` is `Pair[T]` with a blank the function can't name.
- Found by it, older than it: `applyTwo(equal)`, a generic function given as a value that can't take its inputs, was left out of the program with no message.
- Planted bugs caught: a variable's pair changing its kind, a `mut` argument converted, a clash naming the wrong argument, a `T` given back not made the call's type, `s: Sum` forgetting its struct's condition, a struct in a field's blank not held, the silence above, the types beside a `T` unchecked. The last had no test; it has one now.

### `blank-methods` (Dec 9 2026)

- A method of `Pair[T]` is `swapped[T](self: Pair[T])` to the checker: its own blanks, named as the struct's, with its conditions. Calls, a copy per kind and the check where written came from generics with no code of their own; a method's own `[U]` worked at once.
- Sharing the struct's placeholders was dropped: a `where T: Adds` on one method would have given `+` to every method's `T`, where it is checked.
- Two messages changed while reading them: in a method the help for a `T` asked too little says `where T: Asks`, as `[T: Asks]` there would be "already defined"; and `self: Pair[T]` written out passes, as `self: Circle` does.
- Planted bugs caught: a kind without its struct's methods, `self` not matched as `Pair[T]`, the struct's condition not passed to its methods, the `where` help, `self: Pair[f64]` accepted. The condition had no test; it has one now.

### `blank-operators` (Dec 9 2026)

- An operator with a blank is a generic function with no name, so its copies per kind, its check where written and its pause for a body left untyped came from generics. Its blanks are read by the functions' own parser.
- A version is listed under the struct's own `Pair[T]`, where every kind looks too, so a lookup still grows with one struct's versions. A second list keyed by the definition was weighed; the one list needed no new field.
- A version fits only with its conditions met, or `Pair[bool]` would implement `Adds`; one whose shapes fit but whose conditions don't is still called, so the call says which (`a bool doesn't implement Adds`), not "`+` isn't defined".
- Found by it, older than it: two bare `p: Pair` given to one `T` were told "a T in `a` and a T in `b`"; now "`p` and `q` may hold two different types".
- Also fixed: GCC's missing-initializer warning on an operator's `FunctionInfo` (check.cpp), told the user Dec 9.
- A version with a blank counted as one of the exact types, the rule that picks `2.0`'s f64 version, so between two with a blank the first in the file won in silence; now it never does, and the help says both take these types.
- The every-type test's `Couple[T]` has a generic `+`: sums, `+=`, `wrap` and `adds(x)` over every value.
- Planted bugs caught: blanks not skipped, a blank in an interface's line, a version listed under its kind, a placeholder taken as a struct, two versions never the same, conditions not asked, no near version, no pause, no interface fit, the `<=` line without its blank, the clash wording, a blank counted as exact, the number help for two with a blank. Conditions not asked had no test; it has one now.

### `blank-implements` (Dec 9 2026)

- `implements` in `Pair[T]` is checked with placeholders, as a function where it is written; a `where` on its line gives that line placeholders of its own, holding the struct's conditions and its own. So `fitOf` and the generics' copies needed no new code.
- First try crashed in LLVM: the copy of `+` made for `Pair[placeholder]` reached the program. `checkImplements` now marks a struct with blanks' copies scratch, and checks their own copies before leaving.
- A kind, `Sum[bool]`, has a record of its own without the struct's `implements` lines, so a call read none and told a broken promise twice. It reads the struct's now.
- Found by it, older than it: a method's missed `where`, met at a call taking an interface, said "its `total` can't take what is asked as its blanks"; now it names the blank, the interface and why. `blanksFit` says which blank missed which condition.
- Handing a `Pair[f64]` to an interface parameter already worked; the tests now hold it.
- Planted bugs caught: the missed condition not named, a call trusting the promise whatever its `where`, the `where`'s kind unused, the copies kept (a crash), a `where` naming no blank, a kind's empty lines. The call's case had no test; it has one now.

### `implements-helps` (Dec 9 2026)

- At a broken `implements Adds` in `Pair[T]`, the help tries the kind whose `T` also implements `Adds` and suggests that `where` only if it fits; a struct that would fit no way, `Lone` with no `swapped`, gets none.
- First try showed no help: the tried kind's `+` has no written return type, so its fit first needs the body checked. The need is passed up to `checkImplements`' loop; the kind is kept per struct and interface, or each retry would make a new one and never end.
- At a call, the help names only what the `where` adds to the struct's own conditions: `Ranked[T: Swaps]` says `T: Adds`, not `T: Swaps, T: Adds`.
- Planted bugs caught: a `where` suggested that wouldn't help, the body never checked first, the call's help left out, the struct's own condition shown. All four had tests.

### `struct-lessons` (Dec 9 2026)

- No lesson taught a struct yet, so one on `Pair[T]` would have been the first a reader saw. The user chose four pages over three: structs, operators, interfaces, blanks.
- Every example came from a run of the real compiler first; the lessons test still caught one output written by hand wrongly, a `Pair` printed as if swapped.
- 15 kinds of message now name one of the four lessons. The message files never show `lesson:` lines, so none changed; the lessons' own error blocks check the new lines.
- The exercises were run too, though no test holds them: a bounce that only turned the speed round below 0 left the ball stuck under the floor, so it now says "and still falling".

### `blank-defaults` (Dec 9 2026)

- Research: Swift 5.7 and Julia take `T` from a default when nothing else gives it; C++ refuses. The user chose B: a default works for every `T`, checked where written, as a body is; loosening to Swift's per-call check later breaks no program.
- With the stopgap taken out first, `add(2.5)` with `b: T = 1` printed nothing and exited 0: the filler keyed its copy by the locals' raw types, not through `copyKey`. It does now.
- The filler gives a default its `T` from the given arguments and the defaults taken so far, this one beside them as written, so `add(7 -> u8)` adds two u8s.
- A struct's kind is made before any filler runs, so `Lone()` keeps each default's own type from the definition (`defaultsAlone`), and waits for the kind it meets, as `Pair(1, 2)` does.
- `withDefault(p: Pair = Pair(1, 2))` is now refused at the definition: `p` takes a pair of any kind, and `Pair(1, 2)` isn't one of every kind.
- Planted bugs caught: the default's own type kept, the struct not waiting, a defaults-only blank taken for a clash, the definition's check skipped.

### `research-embedding` (Dec 9 2026)

- Research of twelve languages (EMBEDDING.md): Go lets the outer name win and lent methods fit interfaces, Odin makes every clash an error in the struct; Zig removed `usingnamespace` for hiding where names come from.
- Six decisions, all the user's (embedding.md): the part is a named field, `use motion: Body`; the struct's own name wins; two parts' shared name an error only where used alone; lent methods count for interfaces; the part written where a `Body` is asked; lent fields named when building.
- I first recommended a clash with the struct's own name be an error in the struct; the user asked about complex libraries, and every name a library adds could then break its users, so Go's way won.
- structs.md went over its 20 KB budget; the embedding rules moved to their own topic file.

### `embedding` (Dec 9 2026)

- A part is a field with a mark: the parser skips `use`, the checker lists the field in `lends`, so layout, building, printing and `==` needed nothing new.
- Reading `b.x` goes own field, own method, then the one part reaching it, through `readPart`, so `b.position.x += 1` writes in place and a `mut` method takes the part's address; `grow(c: mut Ball) := c.step(1)` worked first time.
- Interfaces look on the struct holding the name (`holderOf`); the lent method's `self` is compared with the part, not the whole, or nothing lent would ever fit.
- Building by lent fields reuses the call: each part is `Body(position = p)` checked as written, so defaults, deeper parts and a `Pair[T]` part's kind came free. Its first try put "`position` is missing" at line 1, the builder having no place; it now takes the struct's name.
- A misspelt lent field first gave two messages, unknown and missing; names neither own nor lent are now told first, with the lent ones as candidates.
- The warning follows the part's methods called on `self`, so a hidden field reached through `run` → `step` is warned; a plant taking any `x.name` for `self.name` went uncaught until a method reading `other.position` joined the message test.
- `use inner: T` was accepted in silence: a blank's stand-in counts as a struct inside the checker. Refused.
- Planted bugs caught: 21 of 21, two only after a test was added for them. Interface fitting was written before its tests (MISTAKES.md).

### `mistake-proposals-check` (Dec 9 2026)

- Four fixes proposed at 3 sat in the mistakes table's last column; the user had never seen them. A SessionStart hook now shows each line at 3 without "the user approved" or "declined", to Claude and the user.
- The test lives with the docs check (`undecided_mistakes`), which the hook imports, so the table is read in one place; `--report` lists them too.
- Planted bug caught: `<=` for `<` at the mark, 2 failures.

### `tests-first-hook` (Dec 9 2026)

- The user approved a hook for code written before its tests, at count 5. It checks order only: what the branch changed since `main` must hold a test before a commit brings `src/` or a tool's code.
- Tests in the same commit as the code don't count, or the hook would pass exactly the slip it is for.
- `No new tests:` in the message lets a rename or comment pass, so a refactor branch isn't stuck.
- This branch's own tests were committed failing first. Planted bug caught: counting `tests/CMakeLists.txt` as a test, 1 failure.

### `backup-hook-writes` (Dec 9 2026)

- A `printf > ../x.tmp` got past the backup hook, which read copies only; the user approved widening it at count 4.
- One question, "what does this command write?" (`written_paths`), now serves copies, redirects, `tee` and PowerShell's file commands, so a new writer is one line.
- Tests committed failing first, under the tests-first hook. Planted bug caught: the joined form `>../a` forgotten, 1 failure.

### `tests-after-failed-build` (Dec 9 2026)

- The user approved a hook at count 4: a test program after a build must be joined to it by `&&` alone, as half the slips were ordinary failed builds that `tools/plant.py` never sees.
- A pipe after the build breaks the join too: `cmake --build x | tail && tests.exe` hides the build's exit code.
- Tests committed failing first. Planted bug caught: a `;` after the build no longer breaking the join, 1 failure.
