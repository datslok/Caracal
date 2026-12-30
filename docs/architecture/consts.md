# Consts in the checker

Covers: `src/check/constants.cpp`, `src/check/known_values.h`, `src/check/known_values.cpp`, `src/check/folding.h`, `tests/const_test.cpp`

A `const` is a number, a tuple or a struct worked out while compiling, which each use becomes as if written there ([what was decided](../design/consts.md)). When the script's are worked out: [checker.md](checker.md), its order of work.

## Working one out

- **Its formula is checked as any expression,** then its instructions are run by the compiler (`workOutFrom`), then taken back out of the program (`takeBack`; a binding's operand marks where they began), with the numbers, tuple parts and checks' arguments they added.
- **Running them** (`KnownRun`, `known_values.cpp`): one instruction after another on values known, passing over what a program would, an `and`'s right side or an `if`'s other branch. Each step is the one written numbers take (`folding.h`) or the runtime's own function, so the answer is the program's to the bit; a test compares every kind of step both ways. A new `Op` is refused until it has its case there.
- **Where it stops** (`KnownStop`): at what the program would stop with, told as an error of that kind; or at what only the program running can tell, a call, a variable, a list, `not-constant`, also where only a part not read needs it, `(f(2), 1)[1]`.
- **What is kept** (`heldByConst`, in `ConstInfo::value`): a written number's operand, or a `writtenTuple` of such, tuples and structs inside it too; one of a struct's type stands for the struct built. A number given a type, by `->`, a field or a written type, has it in `Operand::type`; one without keeps none.
- **A type written after the name** is met as a variable's is (`meets`, `reportMisfit`), then given to each part (`typedConst`), a whole number out of its range told at the number.
- **Where its name reaches:** a script's everywhere, before any body. A function's own, or one in a block, from its line to its block's end like a variable, but never living on after an `if`, whose branches could give it different values.
- **A script's const calling a function** is refused at the call (`callFunction`), as no body is checked yet and what it gives may not be known.
- **In an unnamed function** taken to another `T`, a const with a `T` in it gets the new type, its parts too (`giveType`, `function_values.cpp`).

## A field left to its default

- **A filler of the const's own** (`CopyInfo::forConst`) works the defaults out, as an ordinary build's does ([calls.md](calls.md)), and `KnownRun` steps into it (`fillDefaults`), so a side an `if` doesn't take costs nothing. It is apart from the program's, as it refuses any call of the program's own functions: a script's const comes before their bodies. It is checked as soon as it is made (`checkConstFiller`, or `bodyNeededAt` from inside another), and stays in the program, where LLVM drops it.
- **Which consts come first** (`ConstsUsed`, `check.cpp`): those the formula names, and those named in the defaults its structs leave out, found from the arguments as written, `use` parts too. A default given its value needs nothing.
- **The defaults themselves** are checked where written only after the consts, so those a const leaves out are checked early (`checkLeftOut`), each once (`FunctionInfo::defaultsChecked`). A default building a struct defined below it does the same.
- **One still waiting for its kind,** `Pair(1)`, keeps which fields it gives (`Operand::given`) and is built where it meets its kind; for another kind than its own, that kind's defaults and checks are tried there first (`tryDefaultsOfConst`).
- **One that stops, or needs the program,** names its field (`KnownStop::defaultOf`). Structs built in each other's defaults go `deepestDefaults` deep.

## A struct's checks

- **Met in the formula, run last:** the call of a struct's `check` function (`structs.md`) is noted with its fields' values (`KnownChecks`), and `runConstChecks` runs that function's own instructions once every body is checked. **Why:** a check may name consts and structs from anywhere in the file, and its body isn't checked when the script's consts are.
- **One still waiting for its kind,** `Pair(1, 2)`, has built nothing yet: `buildChecked` builds it as its kind alone, for its checks only. Where a use takes another kind, `materialize` notes those checks too.
- **Told once a place,** though several copies of a function hold the const; a struct built inside a check has its own checks run after, to `deepestChecks` deep.
- **A check calling a function of the program's own** is `not-built-yet`, only where the run comes to the call.

## Using one

- **Each use** (`constUsed`) is that operand again, what has a type made anew, so its cost is the tuple's or struct's size a use, without its checks, and a const nobody uses leaves nothing. A struct waiting for its kind is built at each use as one written there, its checks called.
- **A part read from it stays written,** as from any written tuple (`readPart`), unless the tuple holds a list or an `if`'s pick and so must be made whole (`isReadyInParts`). A struct's field has its type.
- **Dividing by its zero doesn't warn** (`Operand::fromConst`).
- **It can't change:** a use keeps its name in `Operand::constName`, and so does a part read from it, which `changeableLocal` refuses for every way to change one, a `mut` argument, a `mut self` method and a `mut` name too (`const-cant-change`).
- **A number in a tuple that doesn't fit** is told at the use, "300 in `green` is too large for a u8" (`Operand::inConstTuple`), as the name alone wouldn't say which.

## Offered in a message

A function naming a script's variable is told `const g := 9.81`, a tuple or a struct alike, if its formula, and each default its structs have, may be a const's and no line changes it or a part of it (`constInstead`, `unseen_names.cpp`; `changesName`, `check.cpp`).

## Cost

A formula's instructions are run up to three times, each once a run; the checks grow with the structs built in consts and the lines of their checks, the defaults with those left out in consts. A program without consts pays nothing.

## Tests

`tests/const_test.cpp` checks that a const gives the program its value written in place would, instruction by instruction, and works each kind of formula out both as a const and by the program.
