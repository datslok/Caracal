# Consts in the checker

Covers: `src/check/constants.cpp`, `tests/const_test.cpp`

A `const` is a number or a tuple worked out while compiling, which each use becomes as if written there ([what was decided](../design/syntax.md)). When the script's are worked out: [checker.md](checker.md), its order of work.

## Working one out

- **Its formula is checked as any expression,** then its instructions are taken back out of the program (`takeBack`; a binding's operand marks where they began), with the numbers and tuple parts they added.
- **What is kept** (`heldByConst`, in `ConstInfo::value`): a written number's operand, or a `writtenTuple` of such, tuples inside it too. A number given a type, by `->` or a written type, has it in `Operand::type`, read from its `integer` or `decimal` instruction; one without keeps none. Anything else is `not-constant`, also where only a part not read needs the program running, `(f(2), 1)[1]` (`needsRunning`).
- **A type written after the name** is met as a variable's is (`meets`, `reportMisfit`), then given to each part (`typedConst`), a whole number out of its range told at the number.
- **Where its name reaches:** a script's everywhere, before any body. A function's own, or one in a block, from its line to its block's end like a variable, but never living on after an `if`, whose branches could give it different values.
- **A script's const calling a function** is refused at the call (`callFunction`), as no body is checked yet and what it gives may not be known.
- **In an unnamed function** taken to another `T`, a const with a `T` in it gets the new type, its parts too (`giveType`, `function_values.cpp`).

## Using one

- **Each use** (`constUsed`) is that operand again, what has a type made anew, so its cost is the tuple's size a use, and a const nobody uses leaves nothing.
- **A part read from it stays written,** as from any written tuple (`readPart`), unless the tuple holds a list or an `if`'s pick and so must be made whole (`isReadyInParts`).
- **Dividing by its zero doesn't warn** (`Operand::fromConst`).
- **It can't change:** a use keeps its name in `Operand::constName`, and so does a part read from it, which `changeableLocal` refuses for every way to change one, a `mut` argument and a `mut` name too (`const-cant-change`).
- **A number in a tuple that doesn't fit** is told at the use, "300 in `green` is too large for a u8" (`Operand::inConstTuple`), as the name alone wouldn't say which.

## Offered in a message

A function naming a script's variable is told `const g := 9.81`, or a tuple, if its formula may be a const's and no line changes it or a part of it (`constInstead`, `unseen_names.cpp`; `changesName`, `check.cpp`).

## Tests

`tests/const_test.cpp` checks that a const gives the program its value written in place would, instruction by instruction.
