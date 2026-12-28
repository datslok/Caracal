# Checks ahead of a loop

Covers: `tests/checks_ahead_test.cpp`

Before an innermost loop the program asks once whether every index in it will fit, and runs a copy without checks if so ([what was decided](../design/index-checks.md), [what it gains](../research/CHECKS_COST.md)). Being built: ROADMAP.md, phase 4.

**The tests** build each program with the setting `checkLoopsAhead` on and off, at `-O0` and `-O2`: all four must print the same, stop at the same place and say the same.
