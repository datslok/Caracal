# Checks ahead of a loop

Covers: `src/codegen/checks_ahead.h`, `src/codegen/checks_ahead.cpp`, `tests/checks_ahead_test.cpp`, `tests/optimise_helpers.h`, `tests/optimise_helpers.cpp`

Before an innermost loop the program asks once whether the checks in it will all pass, and runs a copy without them if so, else the loop as it is ([what was decided](../design/index-checks.md), [what it gains](../research/CHECKS_COST.md)).

- **A step of our own in LLVM's optimiser** (`askChecksAhead`), once it has inlined and simplified, before its vectoriser. So a `while` loop, steps, counting down and checks in small functions called from the loop are all the same to it.
- **Which loops:** innermost, with a branch to a run-time error that LLVM didn't take out itself, counted (LLVM can say how many rounds it runs at most), and of at most `largestLoopCopied` LLVM instructions.
- **Which checks:** any that stops the program, if LLVM can say in which round it would. Else an index compared with a length, both known before the loop, or read ahead of it, but for the index's own steps; or an answer LLVM worked out before the loop already. A check that can't be asked ahead stays in the copy.
- **How an index is asked** (`fits`): the first and the last below the length, as the others lie between them. That needs the steps not to wrap round, so the way walked is asked too. An index that stays the same is asked once.
- **The loop's first check often stands in front of it already,** moved there by LLVM, and the next round's after the loop's own end. Such a check isn't reached in the last round, so it is asked up to the one before, and not at all for a loop of one round (`whatToAsk`).
- **LLVM does it itself** for a loop that changes nothing, like a sum, and writes out one of a few known rounds. The tests hide their numbers from it, and each checks that its loop was copied.
- **What LLVM knows of the function is kept right, not thrown away:** which block leads to which, the loops, its sums. A test compares it with the same worked out afresh.
- **A grid's rows:** their lengths and addresses are read once, ahead of the loop, and the copy uses those. The row's own check guards the reading, so the questions and readings go in the order of the loop's first round, a new block wherever something is read (`whatToDoAhead`, `askInFront`):

  ```
  v[j][i] = u[j - 1][i] + u[j + 1][i]
  # is j - 1 in u? then read that row's length: is every i in it? then is j + 1 in u? ...
  ```

- **Read ahead only if the first round is sure to read it** and nothing in the loop changes it. After a check not asked, a `break`, a call that may stop the program, or inside an `if`, a row stays looked up round by round. Past the loop's own end it is first asked that there is a round.
- **A whole number from a list,** as in `u[order[k]][i]`, is read ahead too, in a loop that writes decimals only: one that writes whole numbers of the same type may, for all LLVM knows, be changing `order` ([number-promise.md](number-promise.md)).
- **The checks' ways out are taken from the copy,** not only never used: a loop left at its own end alone is the easiest for LLVM's vectoriser.
- **Settings:** `checkLoopsAhead` (on) and `largestLoopCopied` (300, chosen by eye: the drum's loop has about 35).
- **Cost:** grows with the loops copied; the others are looked at once.

**The tests** build each program with the setting on and off, at `-O0` and `-O2`: all four must print the same, stop at the same place and say the same.
