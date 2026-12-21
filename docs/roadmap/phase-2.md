# Phase 2: finished steps

Moved here from `ROADMAP.md` by `tools/roadmap.py`, each under the steps it belongs to.

**Phase 2**

- [x] Research: [lexer](../research/LEXER.md), [parser and errors](../research/PARSER_AND_ERRORS.md), [Windows back end](../research/BACKEND_WINDOWS.md): `research-first-program`
- [x] Decisions: messages, names, numbers, precedence, chains, the compiler's insides: `decide-first-program`
- [x] Foundations: `base/` (interning, index vectors), `source/` (files, line and column), `diagnostics/`: `foundations`
- [x] `print(42)` end to end, each layer at its smallest, linked by lld with no C library; a timeout per test: `print-42`
- [x] Message tests: expected messages above their lines in `.car` tests, the update tool: `message-tests`
- [x] Unicode tables generated: names, subscripts, primes, [NFC](../research/NFC.md), look-alikes: `unicode-tables`
- [x] The lexer in full: names, indentation, numbers, maths symbols, superscripts, `%`: `decide-lexer-names`, `lexer`, `remainder-operator`
- [x] The parser in full: the [operator table](../research/PRECEDENCE.md), chains, blocks, recovery: `parser`
- [x] The checker: functions in any order, types, `:=`, "did you mean" ([CHECKER.md](../research/CHECKER.md)): `checker`
- [x] Lowering widened: functions, calls, `if`, loops, run-time errors ([LOWERING.md](../research/LOWERING.md)): `lower-slice`
- [x] Decimals at run time: printing them, `//` and `%` ([PRINT_DECIMALS.md](../research/PRINT_DECIMALS.md)): `print-decimals`
- [x] Messages' JSON form, help lines, exact fixes, colour, the limit of 20 ([DIAGNOSTICS_FORMS.md](../research/DIAGNOSTICS_FORMS.md)): `diagnostics-forms`
- [x] `caracal run` and `build`: the cache, the exit code, the timeout, the job object ([RUN_COMMAND.md](../research/RUN_COMMAND.md)): `run-command`
- [x] Milestone: `examples/fib.car`, its typo, compile time measured, the first lessons ([COMPILE_TIME.md](../research/COMPILE_TIME.md)): `fib-milestone`
- [x] Docs review closes the phase (`docs-review` skill): `docs-review-phase2`
