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

---

## Phase 4: Ownership and structs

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
