# The checker

Covers: `src/check/`, `tests/check_test.cpp`, `tests/types_test.cpp`, `tests/interval_test.cpp`, `tests/range_test.cpp`, `tests/suggest_test.cpp`, `tests/whole_to_decimal_test.cpp`, `tests/program_text.h`, `tests/program_text.cpp`, `tests/messages/check/`

The syntax tree into the checked program (`program.md`), after the parser (`compiling.md`): what every name means and what type every value has. Its rules are in `docs/design/syntax.md`, `functions.md` and `numbers.md`; its research in `docs/research/PARSER_AND_ERRORS.md` and `docs/research/CHECKER.md`.

## Files

| File | Holds |
|---|---|
| `check.cpp` | The passes over the file, in order |
| `checker.h` | The parts the files share: the context, the operands, the body checker |
| `body.cpp` | A body's nodes walked: blocks, definitions, changes |
| `returns.cpp` | Returns, and a return type worked out from them |
| `returned_lists.cpp`, `returned_looks.cpp`, `written_returns.cpp`, `numbers_given_back.cpp` | Lists and numbers given back ([returned-lists.md](returned-lists.md)) |
| `expressions.cpp` | Operands, written numbers, operators, comparisons, calls |
| `arguments.cpp` | A call's arguments matched to its parameters |
| `defaults.cpp` | Defaults checked at the definition, and the fillers of left-out ones |
| `structs.cpp` | Structs built and compared, and their checks run ([structs.md](structs.md)) |
| `powers.cpp` | `^` and `fastPower` |
| `empty_intervals.cpp` | Warnings for written intervals and ranges holding nothing |
| `maths.cpp` | The built-in maths functions: their one list of names, each call checked, written arguments worked out; a struct or a `T` given to one goes to its method of that name (`ownMaths`) |
| `print.cpp` | `print`'s values and its options |
| `choices.cpp` | `if c then a else b`: what is emitted between its parts, the type its two values share; two calls giving nothing become an `if` and `else` (`ChoiceForm::nothing`), known once the first is checked |
| `choice_branches.cpp` | One of lists, or of places with `mut`, as an `if` ([looks.md](looks.md)) |
| `clamp.cpp` | `clamp(x, interval)`: one type for the number and the ends, an all-written one worked out |
| `generics.cpp` | What each `T` is at a call ([generics.md](generics.md)) |
| `interfaces.cpp` | Whether a type fits an interface ([interfaces.md](interfaces.md)) |
| `placeholders.cpp` | What a function taking an interface may do ([interface-check.md](interface-check.md)) |
| `struct_blanks.cpp` | Structs with blanks, `Pair[T]` ([struct-blanks.md](struct-blanks.md)) |
| `own_operators.cpp`, `own_order.cpp` | Operators on your own types, and `<` with the three it gives ([own-operators.md](own-operators.md)) |
| `recursion.cpp` | A call of itself before any `return`: its message and its fixes |
| `tuples.cpp`, `tuple_values.cpp` | Tuples made, a part read or changed, and `t.values()` ([tuples.md](tuples.md)) |
| `methods.cpp`, `embedding.cpp` | Methods called ([methods.md](methods.md)), and a part's lent by `use` ([embedding.md](embedding.md)) |
| `lists.cpp` | Lists made from their elements, read by position, `last` and `len`; what waits says so |
| `list_equality.cpp`, `list_lengths.cpp`, `list_order.cpp` | Whole lists by `==` and `<` ([list-equality.md](list-equality.md)) |
| `remove_where.cpp` | `xs.removeWhere(f)` ([taking-out.md](taking-out.md)) |
| `windows.cpp`, `window_apart.cpp`, `window_calls.cpp`, `windows_given_back.cpp`, `checks_given_back.cpp` | Slices ([windows.md](windows.md)) |
| `desktop_window.cpp` | `Window(480, 480)` ([desktop-window.md](desktop-window.md)) |
| `broken_types.cpp`, `options.cpp` | A mistake's type; the settings |
| `waiting_lists.cpp` | `results := []` and `v := [0, 0]`, its type settled by its first typed use, what was emitted meanwhile retyped |
| `given_broken.cpp` | One of either given a mistake, `xs.append(typo)`: the mistake is told alone ([lists.md](lists.md)) |
| `missing_colon.cpp` | `a = 5` with no `a`: told once, `a` then a broken name |
| `unread_lines.cpp` | What a line that couldn't be read may have done ([parser.md](parser.md)) |
| `waiting_structs.cpp` | `s := Stack()`, its `T` said by a later line ([struct-blanks.md](struct-blanks.md)) |
| `list_arguments.cpp` | Lists given to a call: what may be given, and nothing in one changed meanwhile |
| `moves.cpp` | `b := a` handing a list over, and what uses `a` after it ([lists.md](lists.md)) |
| `unpacking.cpp` | `a, (b, _) := t`: each name a variable holding its part |
| `several_changed.cpp` | `a, xs[i] = xs[i], a`: every position and value worked out, then every place written |
| `window_changes.cpp` | A window among them, `u[1 ..], n = [7, 8], 5` ([windows.md](windows.md)) |
| `swaps.cpp` | Places holding lists, two or more, trading what they hold ([tuples.md](tuples.md)) |
| `constants.cpp` | `const`: a formula's number, taken back out of the program |
| `looks.cpp`, `branch_looks.cpp`, `typed_looks.cpp`, `plain_names.cpp`, `follow.h` | Looks that change, plain names, changed copies never read, and the walk over a finished body's branches and loops ([looks.md](looks.md)) |
| `function_values.cpp`, `changed_since.cpp` | Functions as values, and the warning for a variable changed since ([function-values.md](function-values.md)) |
| `scopes.cpp` | Which name means what |
| `suggest.cpp` | "Did you mean": the distance between names |
| `tree_shape.cpp` | Where each node's subtree begins |
| `unseen_names.cpp` | Help for a name that exists, but not here: `r.low` for a lone `low`, `const g := 9.81` for a script's variable in a function, only where that const would work |
| `context.cpp` | Positions, messages, the built-in names |

## The passes

- **Functions and consts first:** the file's top-level statements come from `parse::topLevelStatements`; every function's and the script's consts' names are bound before any body is read, so both may be used above where they are defined. Then every first line is read: parameters, each with its type or with it left out, and a return type if one is written.
- **Then the script's consts,** each after the consts its formula names, and before any body, so a function sees them all. A loop is `const-loop`, its consts silent where used.
- **Then the bodies,** each when a call needs it, once per set of parameter types; a call's arguments, defaults and copies: [calls.md](calls.md).
- **One pass over each body,** reading the nodes children first with a stack of operands, as Carbon's checker does. Start nodes (`ifStart`, `blockStart`) come before their contents, so instructions are emitted in the order they run.
- **The right side of `and`:** its nodes come before the `and` node, but `andStart` must be emitted before them. `TreeShape` finds where each `and`'s right side begins before the walk, and the walk starts the short circuit there.
- **`if c then a else b`:** its parts are written in the order they run. `TreeShape` finds where each begins before the walk, and the walk emits what goes between them as it gets there (`followChoices`). The first value waits off the operand stack meanwhile, so nothing in the second reads it there. Two written numbers make a `writtenChoice`, emitted as zeros and made for real by `materialize` with the type it meets, so `x: u8 = if c then 1 else 0` works.

## Names

- **One binding per name** (`scopes.h`): a name can't be defined again while it lives, so a table indexed by the name's number gives its one meaning, and a list of what each open block defined undoes it at the block's end. A lookup costs one index, however large the program.
- **Bindings:** a local, a function, `print`, a maths function, a box (`Interval`, `Range`), `inf`, `nan` and `pi` (operands like a written decimal), a const, a type (`i64`, `f64`, `f32`, `u8` and the rest), a name left over from some branches of an `if` (`defined-in-some-branches` when used), or a broken definition, which every use accepts in silence.
- **Functions don't see the script's variables:** the script's names are found before any body, so a function using one hears why (`script-variable-in-function`).
- **"Did you mean"** (`suggest.cpp`): Rust's way. A name differing only in ASCII capitals comes first. Otherwise, the closest within a third of the typed name's characters (at least one, but none for one letter), counted by restricted Damerau-Levenshtein, where swapping neighbours is one edit. Ties go to the earliest candidate: the built-in names first, then the names in reach, in the order they were defined (rule 9). It runs only for an unknown name, over the names in reach. The suggestion is a help line with a `maybe` fix; so is "to change it, write `x = v`" for a variable defined again, and a decimal divided by a written zero gets a `sure` one, the same value spelled `inf`, `-inf` or `nan`.

## Types

- **Types** (`types.h`): the number types, `bool` (`Type::boolean` in the code), and nothing, for a call that gives no value. A type built from others, an interval of `u8`, is a row of the program's `TypeTable`, made the first time it is asked for and the same number ever after; its number is past `Type::firstBuilt`.
- **A written number stays a number until something uses it:** `2 * g` makes the `2` an f64 when `g` is one. With nothing to decide, a whole number is an i64 and a decimal an f64. Two written whole numbers are worked out exactly while compiling, so only the final value must fit the type it meets (`constant`, `reportIfOutside`); a step past `wholeNumberBits` and a whole zero divisor are caught (`number-doesnt-fit`, `division-by-zero`), and a whole number past a decimal type's largest too; a decimal divided by a zero typed in place gives inf or nan with Caracal's first warning, `decimal-division-by-zero`, naming the answer when both sides were written and pointing to `inf` or `nan` (`warnWrittenZero`). Decimals are worked out in each type they may meet, step by step, as the program would: an operand carries its f64 (`Operand::decimal`) and its f32 (`Operand::decimalF32`), each step done in both (`foldDecimal`), `//` and `%` by the runtime's own C++ so the result is the program's to the bit (`runtime.md`); the type met picks one (`constant`). A written number is rounded once to each from its exact value (`nearestF32`): a whole number from its digits, a decimal from its text. One too large for an f32 is remembered through every step (`Operand::tooLargeForF32`), an error only once it meets one. Inside `wrap(...)` one goes round into the type it meets (`goneRound`, `compiling.md`).
- **Typed values never mix,** but for a whole number meeting a decimal: an i32 and an i64, or an f32 and an f64, are an error until one is converted. In a sum, a whole side meeting a decimal is converted to it (`arithmeticType` picks the decimal's type, a written decimal an f64; `widened` emits the `convert` that `->` would); a compound assignment then finds an f64 for an i64 variable and refuses it, so `n += 0.5` stays an error. Comparisons are the exception: numbers of any two types (whole numbers, a whole number and a decimal, an f32 and an f64) each keep their own type and compare by their true values in lowering. A written number against a typed side is remade, while compiling, as `typed op bound` with the bound in the typed side's own type (`againstWritten`; a written number on the left mirrors the operator): against a whole number a decimal rounds to the right neighbour (`n < 999.5` is `n < 1000`); against a decimal a whole number it can't hold exactly becomes `x <= below` or `x >= above`. When every value gives the same answer (out of range, at the type's end as `lives >= 0` on a `u8`, a fraction or a non-exact number with `==`, `nan`; `holds` tries the hardest and the easiest end) it becomes a known true or false with the `always-true-or-false` warning. One in the middle of a chain stays written. `^` (`powers.cpp`) has its own typing: the answer is the base's type, the exponent any whole type; a negative exponent written in the code makes a decimal power, as a decimal side does; two written whole numbers fold exactly, 0, 1 and -1 at once, any other refused before it is worked out once (bits − 1) × exponent passes `wholeNumberBits`. A decimal power (`decimalPower`) takes a typed decimal side's type, else an f64; an f32 and an f64 are refused with a help line widening the f32 side; a written whole exponent is an i64, or a u64 past it, checked to fit. Two written numbers fold by the runtime's own `caracalPower` functions, in both decimal types, so folded and run-time bits agree. `fastPower` shares this typing. `/` is real division: whole numbers give an f64, decimals their own type; `//` and `%` round down, as in Python. Arithmetic that can fail while the program runs keeps its operator's position (`Instruction::at`) for the run-time error; a call keeps the called name's, and each function its name's (the script its file's start), for the call stack (`compiling.md`).
- **A whole number where a decimal is expected** (`meets`, then `widened`): calls, fields, variables, defaults and written return types take what a sum's side does, a tuple part by part, a written one as it is made (`makeTuple`). `fits` stays the strict question, for `mut` parameters (`takes`), what a method gives an interface, and returns whose type is worked out.
- **A const is its number** (`ConstInfo`): the script's are worked out first; a function's own, or one in a block, where it stands, bound from there to its block's end like a variable, but never living on after an `if`, whose branches could give it different values. Its formula is checked as any expression, then its instructions are taken back out (a binding's operand marks where they began). What's left is a written number's operand, kept without a type, or, after `->` or a written type, the one `integer` or `decimal` instruction's number and its type; anything else is `not-constant`. Each use is that operand again, as if written there, or its typed instruction; dividing by its zero doesn't warn (`Operand::fromConst`). A script's const calling a function is refused at the call (`callFunction`), as no body is checked yet and what it gives may not be known.
- **Intervals** (`docs/design/intervals.md`): `a .. b` and its open forms are a `makeInterval` value, its ends in the type a sum of them would have (`arithmeticType`, `meets`, `widened`). Two written ends make a `writtenInterval`, made only by `materialize` with the type it meets, as a written tuple is, so `0 .. 10` fits `Interval[u8]`; a pending return redoes its ends. `Interval[f64]` is a type wherever one is written: `[ ]` after `Interval` or `Range` (`Context::boxType`, in signatures through `typeAt`, in bodies through `index`). A `for` loop takes an interval of whole numbers, its variable in their type (`loopElement`), or a list (`lists.md`); `x in r` (`membership`) works a written `x` out in the ends' type when it fits it there, else as it would on its own. `a .. b by c` (`range`) is a `makeRange` of the interval and its step, which keeps its own whole type, a written one an i64 or a u64 past it; a written 0 is `zero-step`, decimal ends or steps not built yet; a `for` loop and `in` take it as they take an interval (`inRange`).
- **Lists**, made, read, changed and grown, and one of written whole numbers or none waiting for its type: [lists.md](lists.md).
- **`for _ in r`** counts in a local never put in scope, so nothing reads it and loops inside each other don't clash.
- **Empty intervals** (`empty_intervals.cpp`, the user's rule): an interval whose ends are both typed in place, not from a const, warns `empty-interval` when it holds nothing; one a `by` makes into a range (`noteRangeInterval` marks it before the line is read, through brackets) waits for its step and warns `empty-range`, its help turning the step round. A loop over written whole ends with no whole number between them warns too (`5 <..< 6`).
- **Tuples**, their types, `==`, unpacking and several changed at once: [tuples.md](tuples.md).
- **A condition, and each side of `and`, `or` and `not`, takes a bool** (`not-a-bool`, with the fix `count != 0`).
- **`true` and `false`** (`boolean` nodes) are bools known while compiling (`boolOperand`), so a const holds one, as 1 or 0 (`constant`). Python's `True` and `False` are told with a sure fix and taken as meant.

## Returns

- **A written return type** is checked against every `return`.
- **One left out** is worked out from the returns (`returns.cpp`): the first typed value decides it. A written number or tuple returned before that waits: it's emitted as a guess and patched once the type is known (`redoPending`, a tuple's numbers each in its `makeTuple`'s place), so `return 0` and then `return n / 2` gives an f64. The written ones alone are joined part by part (`pendingGuess`), a decimal making an f64. Tuples' names join (`joinNames`): a return without names takes another's. A disagreement names both lines (`return-types-differ`).
- **A function returning a value** must return on every path (`missing-return`). A block returns if it holds a `return`, or an `if` with an `else` whose every branch returns; loops never count.
- **A function whose returns were all mistakes** gets an error type as its copy's return type, holding the first one's cause (`unknownReturnCause`), so its calls stay silent; so does a return type written wrong.

## Mistakes

- **No cascades:** a failed part is an error operand that every later check accepts in silence, so `print(prnt(1))` gives one message. A local whose definition failed is broken, and its uses are silent too, after an `if` as well if one branch broke it and every branch names it (`leaveAfterIf`).
- **Each silence holds its cause** (`ErrorCause`, [research](../research/ERROR_RECEIPTS.md)): the receipt of the message told (`Reported`, which only the collector makes), or `Unknown`, for what waits for a call in a body nothing called or checked where written (`unknown()` refuses elsewhere). An error operand is made only by `Operand::broken`, a broken name only by `Binding::broken`, both taking a cause; the docs check refuses any other making. Each flag that silences later checks holds the first cause too (`brokenSignature`, `brokenDefaults`), and an error made of another passes its cause on. A type that couldn't be worked out is a broken type, `Type::error` or `Type::unknown`, made only by `BrokenTypes::make` from its cause and giving it back (`causeOf`; `broken_types.h`): a parameter's or field's type read wrong, a field holding its own struct, a return type. So no reader fetches a cause from beside a type, and reading a broken field gives an error operand at once. A message told later, once its notes are known (a copy's, a recursion's, a struct's `implements`), gives its receipt now from a promise (`Collector::hold`), kept by telling it or dropped for the receipt of the message that covers it; one left owing when checking ends is a compiler bug (`unkept`).
- **Its messages,** with their severity and lesson, are in `src/diagnostics/kinds.def`. `unused-value` is a line that only works out a value (a call is fine); `not-constant` names what needs the program running.
- **Not built yet:** printing or comparing an interval, a range or a function, `@` and `@=`, a `for` loop over anything else, functions, structs and interfaces inside blocks, decimal ranges, `in` on a list, `grid[i, j]`, a slice with a step, a list changed whole by arithmetic, a struct holding a list of its own kind, `each`, `private`. Each gives `not-built-yet`; everything else the checker accepts, lowering runs.

## Speed

`build/release/front_speed.exe` (`parser.md`) also checks its generated file. Its numbers are in `docs/BUILDLOG.md` (`docs-review-phase2`). The cost grows with the nodes, once. Looking a name up is one index. A suggestion grows with the names in reach, and only for a mistake. Not yet tuned: each statement's `TreeShape` and each block's list of names allocate.

## Tests

- **`tests/check_test.cpp`** checks the instructions themselves, printed as lines by `tests/program_text.h` (`3: add i64 %1 %2`).
- **`tests/const_test.cpp`** checks that a const gives the program its number written in place would.
- **`tests/suggest_test.cpp`** checks the distance, the limit, capitals and ties.
- **Every message** has a file in `tests/messages/check/`. `scopes.car`, `types.car` and `functions.car` hold what the checker accepts, and must give no message.
