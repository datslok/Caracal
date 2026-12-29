# The docs check

Covers: `tools/docs_check.py`, `tools/test_docs_check.py`

A Python script that keeps the docs true and small, so the rules in `.claude/rules/docs.md` are checked rather than remembered. Python, so a docs-only change needs no build. Ported from Ocelot's, with Caracal's differences.

| Command | Does |
|---|---|
| `python -I tools/docs_check.py` | Every check; prints each problem as `docs: file:line: what`; exit code 1 on any. Git's `pre-commit` hook runs it after the personal check, so a commit leaving the docs broken fails; it reads the working tree, not only what is staged |
| `python -I tools/docs_check.py --report` | Warnings for the end-of-phase docs review; never fails |
| `python -I tools/test_docs_check.py` | The check's own tests |

Every limit is a named constant at the top of the script.

## The checks

| Check | Fails when |
|---|---|
| Budgets | Root `CLAUDE.md` past 8 KB; a folder `CLAUDE.md`, rule, skill or cheat sheet (`.claude/cheatsheets/`) past 4 KB; `README.md`, `docs/DESIGN.md`, a design topic, an architecture or research file past 20 KB; the build log, a part of it (`docs/buildlog/`) or a file of finished steps (`docs/roadmap/`) past 30 KB |
| Rule lines | A prose line past 400 characters in a file Claude reads as rules (`CLAUDE.md` files, rules, skills, cheat sheets); tables and code blocks exempt |
| Roadmap steps | A `ROADMAP.md` step or substep past 120 characters of prose; code spans and link targets do not count |
| Lesson links | A lesson in `docs/learn/` other than the last does not end on a link to the next one, by file order (design/lessons.md) |
| README's lessons | `README.md` does not link a lesson in `docs/learn/` |
| Cheat sheets | A sheet in `.claude/cheatsheets/` has no link in its index, `.claude/rules/caracal.md`: nothing else loads it |
| Taken names | The syntax sheet's **Keywords** or **Built in** line leaves out a name the compiler takes, or has one it doesn't; read from the compiler's source (`TAKEN_NAMES`), so no build is needed, and a source where none is found is a problem too |
| Paths | A path in backticks in a current doc does not exist (below) |
| Index | A doc under `docs/` has no link in `docs/INDEX.md`, its target written from there (design/syntax.md) |
| Coverage | A code file in `src/`, `tests/` or `tools/` is on no architecture file's `Covers:` line |
| Layers | A quoted `#include` in `src/` comes from a higher layer or another folder of the same layer of `docs/LAYOUT.md`, uses `../`, or has no folder; or a source folder is not in the table |
| OS clock | A line in `src/` outside the clock's own files (`CLOCK_FILES`: `src/base/clock.h` and `.cpp`) reads the OS's time: `steady_clock`, `system_clock`, `high_resolution_clock`, `time()`, `clock()`, Windows' and POSIX's own (`OS_CLOCK`). One file more may (`PROGRAM_CLOCK_FILES`, the user's yes, Dec 28 2026): the names of Windows' calls for a window, whose beat the program reads, never the compiler. A line comment, and a name only containing such a word (`runtime()`, `timer.clock()`), pass. Rule 9 |
| Error values | A line in `src/` makes an error operand or a broken name other than by its one maker, `Operand::broken` or `Binding::broken`, which take the receipt of the message told (`ERROR_VALUE_MAKERS`; [research](../research/ERROR_RECEIPTS.md)). Comparing with the kind, a `case` and a comment pass. An error or unknown type (`ERROR_TYPE_MAKERS`) made other than by `BrokenTypes::make`, spelled anywhere but after `==`, `!=` or `case` |
| Repeats | Twelve identical words in a row in two current docs (one fact with two homes) |
| Mistake fixes | A ticked line of `ROADMAP.md` or `docs/roadmap/`, `A mistake at N: …`, ends in a branch that no row of `docs/MISTAKES.md` or `docs/MISTAKES_FIXED.md` names, so the user's answer may never have been written in |
| Old forms | Caracal in a form replaced on Dec 15 2026, `if x > 0:` or `x: mut f64`, in a doc's code block, a program or a test's string, unless its line holds `# old form`; found by `tools/move_syntax.py` ([syntax-move.md](syntax-move.md)). Code spans in prose aren't read: some name the old form on purpose |

**Current docs** are the ones saying how things are now: `CLAUDE.md` files, rules, cheat sheets, skills, `README.md`, `docs/INDEX.md`, `docs/LAYOUT.md` and architecture files. The roadmap, build log, research and design docs name what is planned or gone, so paths, repeats and the report skip them. Fenced code blocks are skipped everywhere: they hold examples, not claims.

## What counts as a path

A code span is a path when it names a repo file or folder: it has a `/`, or it is a bare name ending in `.md`, `.h`, `.cpp`, `.py` or `.ps1`, and it holds a letter (`//` is floor division). Not paths: placeholders (`<name>`), wildcards, commands (spaces, leading `-`), Windows paths, home folders (`~/`), links, build outputs under `build/` and the hooks' counts under `hook-log/` ([hook-counts.md](hook-counts.md)), whose page isn't checked as a doc either.

- **Found** from the repo root, `src/` or the doc's own folder, with or without `.h` or `.cpp` (a module by its stem); a bare name anywhere in the repo.
- **Planned folders:** a folder in `docs/LAYOUT.md`'s table, and the folders the check reads (`src/`, `tests/`, `tools/`, `docs/buildlog/`), may be named before they exist; a file inside them may not.

## Repeats

Shingling (Broder 1997, how search engines spot copied pages): each run of twelve lowercase words, punctuation and line breaks ignored, is a dictionary key. A run already seen in another doc is a repeat. The cost grows with the words read, not with pairs of docs. A repeat within one doc passes; each pair of docs is named once.

## The report

`--report` warns, in current docs, of:

- **Dates** (`2026-11-25`, `Nov 25`): history goes in the build log or roadmap. A decision's attribution keeps its date by Caracal's docs rules ("the user's rule, Dec 1 2026"), so its date is not warned of.
- **Timings** (`16 ms`, `60 fps`): if measured, the build log; a budget may stay.
- **Names the code no longer has:** a code span that looks like one name in code (a capital past its first letter, an underscore, `::` or a call, and no spaces) whose parts are not names in `src/`, `tests/`, `tools/` or the root build files. A span with spaces is Caracal code or a command, not one name. Hex numbers in capitals (`BF`) are not names. Warned once per span in a doc. A rule may name what a later branch builds, or a style (`camelCase`), which is why these are warnings.
- **Undecided mistakes:** a row of `docs/MISTAKES.md`'s table at count 3 or more (`MISTAKE_PROPOSAL_COUNT`) whose last cell gives no answer at a count, "at 4 the user approved", "declined" or "chose" (`USERS_ANSWER`), or whose count is past its last answer's, as an answer holds for its count only (the user's rule, Dec 17 2026). The session-start hook (`hooks.md`) shows the same lines each session.

## Tests

`tools/test_docs_check.py` (`unittest`): each test builds a small repo in a temporary folder and checks one rule, for both a problem and a pass. Planted bugs run the tests with `-B` after deleting Python's `__pycache__` folder in `tools/`: a plant of the same size written in the same second looks unchanged to Python's bytecode cache.
