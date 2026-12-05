# The checker

Covers: `src/check/`, `src/program/`, `tests/check_test.cpp`, `tests/types_test.cpp`, `tests/interval_test.cpp`, `tests/range_test.cpp`, `tests/suggest_test.cpp`, `tests/program_text.h`, `tests/program_text.cpp`, `tests/messages/check/`

The syntax tree into the checked program, after the parser (`compiling.md`): what every name means and what type every value has. What it checks is decided in `docs/design/syntax.md`, `functions.md` and `numbers.md`; the research behind it is in `docs/research/PARSER_AND_ERRORS.md` and `docs/research/CHECKER.md`.

## The checked program (`program/`)

- **Plain data, no pointers** (`program.h`): functions, the written numbers and the calls' arguments, each a vector named by small numbers. Each function holds its own instructions and locals, numbered from 0, so bodies can be checked in any order, one paused while another is checked. Lowering reads it and never calls the checker (`docs/LAYOUT.md`).
- **A body is a flat run of instructions.** An instruction giving a value is named by its index, and its operands are earlier instructions. Blocks are marked by start and end instructions, as WebAssembly's are: `ifStart`, `elseStart`, `ifEnd`; `loopStart`, `exitUnless`, `loopEnd`; `forStart` … `loopEnd`. So lowering reads a body front to back with a stack, and never recurses.
- **`elif`** is an `elseStart` followed by an `if` nested inside it, so the `if` ends with one `ifEnd` per `elif`, plus its own.
- **`and`, `or` and chains** skip their right side: `andStart` or `orStart` take the left value, the right side's instructions follow, and `shortCircuitEnd` gives the result. `0 < x <= 10` is `0 < x and x <= 10`, with `x` read once.
- **Locals are variables lowering stores.** A function's parameters are its first locals. A name defined in every branch of an `if` is one variable afterwards: each branch's local points to the first branch's `storage`.
- **The script** is a function of its own, with no parameters (`Program::script`). Its lines run when the program starts.

## Files

| File | Holds |
|---|---|
| `check.cpp` | The passes over the file, in order |
| `checker.h` | The parts the files share: the context, the operands, the body checker |
| `body.cpp` | The walk over a body's nodes: blocks, definitions, changes, returns |
| `expressions.cpp` | Operands, written numbers, operators, comparisons, calls |
| `constants.cpp` | `const`: a formula's number, taken back out of the program |
| `scopes.cpp` | Which name means what |
| `suggest.cpp` | "Did you mean": the distance between names |
| `tree_shape.cpp` | Where each node's subtree begins |
| `context.cpp` | Positions, messages, the built-in names |

## The passes

- **Functions and consts first:** the file's top-level statements come from `parse::topLevelStatements`; every function's and the script's consts' names are bound before any body is read, so both may be used above where they are defined. Then every first line is read: parameters, each with its type or with it left out, and a return type if one is written.
- **Then the script's consts,** each after the consts its formula names, and before any body, so a function sees them all. A loop is `const-loop`, its consts silent where used.
- **Copies** (`CopyInfo`): a body is checked once per set of parameter types, each a function of the program. A definition with every type written has one copy, made with its first line, so its functions keep file order before the script's; one with a type left out gets a copy per argument types its calls give, a written number an i64 or an f64 (`copyKey`, `Context::copyFor`), named by them (`Function::namedByTypes`, `double(f64)`). A call finds its copy in its definition's own list, so the search grows with the types it is called with. A function nothing calls, its types left out, makes no copy; at the end its body is checked once (`checkUncalledDefinitions`, `BodyChecker::UncalledDefinition`), its untyped parameters taken as already reported, on a scratch body joining no program, its calls making no copies.
- **Then the bodies, in the order their copies were made, the script after the typed ones, each checked when a call needs it** (`checkFrom`, `checkWaitingCopies`): a call of a copy whose return type is left out and whose body no one has started pauses the caller (`BodyChecker::run` gives that copy), its names hidden (`Scopes::hide`), until that body is finished; then the caller picks up at the same call. Paused bodies wait on a stack of `checkFrom`'s own, so a chain of 100,000 calls can't overflow the compiler's. A call of a body still open, its return type left out, is a function calling itself, which must write `-> T` (`recursion-needs-return-type`, once for each caller and called definition, naming the next on the stack as "through"). The script's consts are worked out by `orderByNeeds`, a depth-first walk with its own stack.
- **One pass over each body,** reading the nodes children first with a stack of operands, as Carbon's checker does. Start nodes (`ifStart`, `blockStart`) come before their contents, so instructions are emitted in the order they run.
- **The right side of `and`:** its nodes come before the `and` node, but `andStart` must be emitted before them. `TreeShape` finds where each `and`'s right side begins before the walk, and the walk starts the short circuit there.

## Names

- **One binding per name** (`scopes.h`): a name can't be defined again while it lives, so a table indexed by the name's number gives its one meaning, and a list of what each open block defined undoes it at the block's end. A lookup costs one index, however large the program.
- **Bindings:** a local, a function, `print`, `inf` and `nan` (operands like a written decimal), a const, a type (`i64`, `f64`, `f32`, `u8` and the rest), a name left over from some branches of an `if` (`defined-in-some-branches` when used), or a broken definition, which every use accepts in silence.
- **Functions don't see the script's variables:** the script's names are found before any body, so a function using one hears why (`script-variable-in-function`).
- **"Did you mean"** (`suggest.cpp`): Rust's way. A name differing only in ASCII capitals comes first. Otherwise, the closest within a third of the typed name's characters, counted by restricted Damerau-Levenshtein, where swapping neighbours is one edit. Ties go to the earliest candidate: the built-in names first, then the names in reach, in the order they were defined (rule 9). It runs only for an unknown name, over the names in reach. The suggestion is a help line with a `maybe` fix; so is "to change it, write `x = v`" for a variable defined again, and a decimal divided by a written zero gets a `sure` one, the same value spelled `inf`, `-inf` or `nan`.

## Types

- **Types** (`types.h`): the number types, true-or-false (spelled `boolean` in the code until its spelling is decided), and nothing, for a call that gives no value. A type built from others, an interval of `u8`, is a row of the program's `TypeTable`, made the first time it is asked for and the same number ever after; its number is past `Type::firstBuilt`.
- **A written number stays a number until something uses it:** `2 * g` makes the `2` an f64 when `g` is one. With nothing to decide, a whole number is an i64 and a decimal an f64. Two written whole numbers are worked out exactly while compiling, so only the final value must fit the type it meets (`constant`, `reportIfOutside`); a step past `wholeNumberBits` and a whole zero divisor are caught (`number-doesnt-fit`, `division-by-zero`), and a whole number past a decimal type's largest too; a decimal divided by a zero typed in place gives inf or nan with Caracal's first warning, `decimal-division-by-zero`, naming the answer when both sides were written and pointing to `inf` or `nan` (`warnWrittenZero`). Decimals are worked out in each type they may meet, step by step, as the program would: an operand carries its f64 (`Operand::decimal`) and its f32 (`Operand::decimalF32`), each step done in both (`foldDecimal`), `//` and `%` by the runtime's own C++ so the result is the program's to the bit (`runtime.md`); the type met picks one (`constant`). A written number is rounded once to each from its exact value (`nearestF32`): a whole number from its digits, a decimal from its text.
- **Typed values never mix,** but for a whole number meeting a decimal: an i32 and an i64, or an f32 and an f64, are an error until one is converted. In a sum, a whole side meeting a decimal is converted to it (`arithmeticType` picks the decimal's type, a written decimal an f64; `widened` emits the `convert` that `->` would); a compound assignment then finds an f64 for an i64 variable and refuses it, so `n += 0.5` stays an error. Comparisons are the exception: numbers of any two types (whole numbers, a whole number and a decimal, an f32 and an f64) each keep their own type and compare by their true values in lowering. A written number against a typed side is remade, while compiling, as `typed op bound` with the bound in the typed side's own type (`againstWritten`; a written number on the left mirrors the operator): against a whole number a decimal rounds to the right neighbour (`n < 999.5` is `n < 1000`); against a decimal a whole number it can't hold exactly becomes `x <= below` or `x >= above`. When every value gives the same answer (out of range, at the type's end as `lives >= 0` on a `u8`, a fraction or a non-exact number with `==`, `nan`; `holds` tries the hardest and the easiest end) it becomes a known true or false with the `always-true-or-false` warning. One in the middle of a chain stays written. `^` (`powers.cpp`) has its own typing: the answer is the base's type, the exponent any whole type; a negative exponent written in the code makes a decimal power, as a decimal side does; two written whole numbers fold exactly, 0, 1 and -1 at once, any other refused before it is worked out once (bits − 1) × exponent passes `wholeNumberBits`. A decimal power (`decimalPower`) takes a typed decimal side's type, else an f64; an f32 and an f64 are refused with a help line widening the f32 side; a written whole exponent is an i64, or a u64 past it, checked to fit. Two written numbers fold by the runtime's own `caracalPower` functions, in both decimal types, so folded and run-time bits agree. `/` always gives an f64, from two i64s or two f64s; `//` and `%` round down, as in Python. Arithmetic that can fail while the program runs keeps its operator's position (`Instruction::at`) for the run-time error; a call keeps the called name's, and each function its name's (the script its file's start), for the call stack (`compiling.md`).
- **A const is its number** (`ConstInfo`): the script's are worked out first; a function's own, or one in a block, where it stands, bound from there to its block's end like a variable, but never living on after an `if`, whose branches could give it different values. Its formula is checked as any expression, then its instructions are taken back out (a binding's operand marks where they began). What's left is a written number's operand, kept without a type, or, after `->` or a written type, the one `integer` or `decimal` instruction's number and its type; anything else is `not-constant`. Each use is that operand again, as if written there, or its typed instruction; dividing by its zero doesn't warn (`Operand::fromConst`).
- **Intervals** (`docs/design/intervals.md`): `a .. b` and its open forms are a `makeInterval` value, its ends in the type a sum of them would have (`arithmeticType`, `meets`, `widened`). `Interval[f64]` is a type wherever one is written: `[ ]` after `Interval` or `Range` (`Context::boxType`, in signatures through `typeAt`, in bodies through `index`). A `for` loop takes an interval of whole numbers, its variable in their type (`loopElement`); `x in r` (`membership`) works a written `x` out in the ends' type when it fits it there, else as it would on its own. `a .. b by c` (`range`) is a `makeRange` of the interval and its step, which keeps its own whole type, a written one an i64 or a u64 past it; a written 0 is `zero-step`, decimal ends or steps not built yet; a `for` loop and `in` take it as they take an interval (`inRange`).
- **Empty intervals** (`empty_intervals.cpp`, the user's rule): an interval whose ends are both typed in place, not from a const, warns `empty-interval` when it holds nothing; one a `by` makes into a range (`noteRangeInterval` marks it before the line is read, through brackets) waits for its step and warns `empty-range`, its help turning the step round. A loop over written whole ends with no whole number between them warns too (`5 <..< 6`).
- **A condition, and each side of `and`, `or` and `not`, takes true or false** (`not-true-or-false`, with the fix `count != 0`).

## Returns

- **A written return type** is checked against every `return`.
- **One left out** is worked out from the returns: the first typed value decides it. A written number returned before that waits: it's emitted as a guess and patched once the type is known, so `return 0` and then `return n / 2` gives an f64. A disagreement names both lines (`return-types-differ`).
- **A function returning a value** must return on every path (`missing-return`). A block returns if it holds a `return`, or an `if` with an `else` whose every branch returns; loops never count.
- **A function whose returns were all mistakes** keeps an unknown return type, so its calls stay silent.

## Mistakes

- **No cascades:** a failed part is an error operand that every later check accepts in silence, so `print(prnt(1))` gives one message. A local whose definition failed is broken, and its uses are silent too.
- **Its messages:** `unknown-name`, `already-defined`, `defined-in-some-branches`, `script-variable-in-function`, `not-a-type`, `not-a-value`, `no-value`, `not-callable`, `wrong-argument-count`, `wrong-argument-type`, `mismatched-types`, `cant-convert`, `not-true-or-false`, `number-doesnt-fit`, `division-by-zero`, `decimal-division-by-zero` (a warning), `zero-step`, `empty-interval` and `empty-range` (warnings), `not-assignable`, `parameter-cant-change`, `return-outside-function`, `outside-loop`, `return-types-differ`, `missing-return`, `recursion-needs-return-type`, `const-loop`, `not-constant` (naming the call, variable or parameter, or the script's variable, that needs the program running), `const-cant-change`, `not-built-yet`.
- **Not built yet:** printing true or false, an interval or a range, changing a `for` loop's variable (an open question), functions inside blocks, decimal ranges and indexing. Each gives `not-built-yet`; everything else the checker accepts, lowering runs.

## Speed

`build/release/front_speed.exe` (`parser.md`) also checks its generated file. Its numbers are in `docs/BUILDLOG.md` (`docs-review-phase2`). The cost grows with the nodes, once. Looking a name up is one index. A suggestion grows with the names in reach, and only for a mistake. Not yet tuned: each statement's `TreeShape` and each block's list of names allocate.

## Tests

- **`tests/check_test.cpp`** checks the instructions themselves, printed as lines by `tests/program_text.h` (`3: add i64 %1 %2`).
- **`tests/const_test.cpp`** checks that a const gives the program its number written in place would.
- **`tests/suggest_test.cpp`** checks the distance, the limit, capitals and ties.
- **Every message** has a file in `tests/messages/check/`. `scopes.car`, `types.car` and `functions.car` hold what the checker accepts, and must give no message.
