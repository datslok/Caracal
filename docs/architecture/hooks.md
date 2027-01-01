# Claude Code hooks

Covers: `tools/hooks/`, `.claude/settings.json`

Scripts Claude Code runs around Claude's own tool calls, so the hard rules in `CLAUDE.md` that a script can check are checked instead of remembered. They run only while Claude works, never in the compiler. Ported from Ocelot's, with Caracal's rule numbers; git's own hooks, which guard the user's commits too, are in `docs/architecture/personal-check.md` and [recorded-pass.md](recorded-pass.md).

| Command | Does |
|---|---|
| `python -I tools/hooks/claude_hooks.py <check>` | One check, the hook event as JSON on stdin; Claude Code runs it, as `.claude/settings.json` registers it |
| `python -I tools/hooks/test_claude_hooks.py` | The hooks' tests |

## How a check answers

- **Block:** exit code 2 with the reason on stderr. Claude Code cancels the whole call, so no part of a chained command ran, and shows the reason to Claude.
- **Ask:** a PreToolUse permission question (`permissionDecision` `ask`) shown to the user, who decides.
- **Remind:** text for Claude (`additionalContext`) and the user (`systemMessage`); the call goes ahead.
- **Pass:** exit code 0, nothing printed.

Each block, question and reminder is counted by its rule before it is given ([hook-counts.md](hook-counts.md)): a check stands beside its rule's name in `first_problem`'s lists.

The event is read as UTF-8 with an optional byte-order mark, which a PowerShell pipe puts first. A check that crashed would let the call through, so the tests feed it one.

## The checks

| Check | Event | Does |
|---|---|---|
| `commands` | PreToolUse, Bash and PowerShell | Blocks the plant tool or the random programs in the background, forbidden flags in a build, a heredoc with a backslash, `sed -i` on a repo file, a `sleep` in a loop, a copy or write into /tmp or above the repo, the suite piped on, a test program after a build not joined by `&&`, a command throwing work away (`git checkout --`, `restore`, `stash` but its reading `list` and `show`, `reset --hard`, `clean`) in a chain with others, breaks of the branch flow, a merge or push while files are uncommitted, a merge of a branch whose roadmap holds finished steps, a heavy run outside the progress window or while another goes, caracal at normal priority or with a window that would show, a commit on a feature branch changing code but not `ROADMAP.md`, and one bringing code before the branch committed tests; holds back the next commit, merge, push, `git stash pop` or suite run after any refusal of its own (but the suite's beside a commit) or of `build-files` within 10 minutes, and each such step within 5 seconds of the first held, so steps sent together are all held and a resend after a look runs (a hold starts no new window: it did once, and quick resends were held for ever, Dec 18 2026) (`refuse` and `refused_before`, the reason and what left it, "refused" or "held", in `build/hook-refused.txt`; the hooks' tests give it a folder of their own); asks before slow runs; reminds of the docs before a commit |
| `build-files` | PreToolUse, Edit and Write | Blocks a forbidden flag written into a build file, and a Python script that starts a program by a relative path with `/`, which Windows won't start, outside a line making it absolute |
| `format` | PostToolUse, Edit and Write | Formats the C++ file just written with `.clang-format` |
| `changed-format` | PostToolUse, Bash and PowerShell | Formats the C++ files git sees changed or new, as a script's edit skips `format` |
| `runs` | Stop | Keeps Claude's turn going while one of its runs of caracal goes |
| `decisions` | Stop | Keeps the turn going once when the reply asks "Decision needed:" (not "mistake at N") and `plan-change` was never loaded this session |
| `session-start` | SessionStart | Tells Claude and the user of a plant a killed run left in (`left_plants`), and reminds them of each mistake at 3 or more with cases since the user's last answer (`undecided_mistakes` in the docs check), so Claude asks about it |

**One at a time** (the user's rule, Dec 22 2026): never two builds at once, nor two of any program tuned to use the machine alone (the suite, `plant.py`, `random_programs.py`, the speed programs), unless the user agrees to that very case. A second starts only once the first has reported its end or was stopped, background ones too. **Why:** two builds at once filled the laptop's 15 GB of memory and all its cores, so Windows moved memory to the SSD, which wears it, and the PC couldn't be used.

- **The hook** (`second_heavy_run`; the user's go, Dec 22 2026): before a heavy run, the `commands` check lists every process (`all_processes`, through PowerShell) and blocks while a builder, `cc1plus`, a test or speed program, the plant tool, `update_messages.py`, the random programs, `run_checks.py`, `blind_reader.py` or the suite's scripts (`visible_tests.ps1`, `suite.py`) goes, naming it and its process id. The user's own builds count too, as they share the memory. A list it can't read blocks as well.
- **A merge or push waits too** (`merge_beside_run`; the user's choice, Dec 23 2026, at the third merge or commit sent before the result it needed): while any such run goes, or one was let through less than 5 seconds ago, `git merge` and `git push` are blocked, docs-only branches' too. `git merge --abort` and deleting a branch on GitHub pass. Whether the suite passed on these files, git's hooks ask ([recorded pass](recorded-pass.md)). Weighed: a line in the `merge-branch` skill alone, which has to be remembered.
- **The suite waits for a commit sent with it** (`suite_beside_commit`; the user's choice, Dec 29 2026, at the third step sent before the result it needed): one in its command, or before it in the same message, as the commit's reminder may ask for one more change. The session's file tells which calls share a message (`message.id`); a time wouldn't, as they run one after another, the suite's hook 6 s after the commit's when it happened. Claude Code may write that file late; then the suite runs.
- **Two sent in one message** are asked about before the first shows among the processes, so a run let through writes the time in `build/heavy-run.txt` (`claim_heavy_run`), and another asked for within 5 seconds is blocked. The file is locked while it is read and written, so of many at once one gets it.
- **The user's go** for one case is written in the command as a comment, `# two at once agreed: why` (`TWO_AGREED`).
- **Not counted:** `caracal` itself, a small program's run, which may go beside a build.
- **What it can't see:** two runs started inside one command with a single `&` or `Start-Process`, and a command still busy with something light before its build starts.

**Low priority** (the user's rule, Dec 6 2026, after a build on every core made the user's voice call lag): the `commands` check blocks caracal unless `nice` or the progress window's starter runs it; the heavy runs go through the starter, which lowers the priority itself. `nice -n 10` is Windows' below normal, as the starter sets for each part of the suite, and the programs they start inherit it.

**In the progress window** (`outside_the_window`): a heavy run not started through the window's starter ([progress window](progress-window.md)), or with its `--no-window`, is blocked, as the user can't see how far it is.

- **Heavy** is what may not run beside another (`starts_heavy`): a builder (`cmake`, `ninja`, a compiler), the test and speed programs, `plant.py`, `random_programs.py`, `update_messages.py`, `blind_reader.py`, `run_checks.py`. The suite opens the window itself, so it passes.
- **The reason is the line to send,** its row named as the starter would (`row_name`, `tools/run_names.py`), without `timeout` and `nice`: Windows has a `timeout` of its own, which only waits.
- **A script counts by its whole name,** when Python runs it (`python_script`), so `test_plant.py`, a quick test, isn't `plant.py`.
- **Quick runs too,** as a build of one file: the window opens only after 3 s.

**Claude's runs** (rule 11; the user's choice, `docs/design/building.md`): every caracal Claude runs carries `--set runName=claude`. The `commands` check blocks a run without it, whether caracal is the command's program (by any path, or PowerShell's `&`) or the program `Start-Process` starts; naming caracal otherwise (building it, `Get-Process caracal`, a commit message) passes. On each Stop, the `runs` check lists `caracal.exe` processes, `tasklist` first as it is quick and almost always finds none, then their command lines through PowerShell, both decoded as UTF-8 replacing what can't be read (an unreadable byte once left the output empty and crashed the hook), and blocks while one carries the tag, naming its process ids. The user's copies never carry it, so they are never counted. A program from `caracal build` run directly is not seen: only `caracal.exe` processes are listed.

**No window popping up** (`shown_window`; the user's go, Jan 1 2027): `caracal run` of a program naming `Window`, `animate` or `animateAll`, or of one the check can't read, needs `--set showWindows=false`; a picture comes from [`tools/photo.py`](desktop-window.md#photographed-unseen). A window the user asked to see has the comment `# window asked for: why` (`WINDOW_ASKED`). It can't see a built program run by itself, nor one a script starts.

**Forbidden flags** (rule 3): `-DNDEBUG` removes the asserts, `-ffast-math` changes floating-point results, `-Ofast` turns `-ffast-math` on. A command is blocked only when it builds (its program is CMake, Ninja, Make or a compiler) or sets a `FLAGS` variable, so searching for or writing about the flags passes. Build files are `CMakeLists.txt`, `CMakePresets.json` and `.cmake` files; a flag in a CMake comment passes.

**The branch flow** (rule 6): on `main`, every commit is blocked except the one finishing a merge (`MERGE_HEAD` exists), docs-only ones too. A merge into `main` needs `--no-ff`; `--abort`, `--continue` and `--quit` pass. The branch is read before the command runs, so a branch made in the same command (`git checkout -b`, `git switch -c`, their capital and long forms) counts for the commands after it only through a chain of `&&`: after `;`, a line break or `||`, the commit runs even when making the branch failed, so it counts as on `main`. The refusal says so.

**Uncommitted files** (`docs/MISTAKES_FIXED.md`; the user approved, Dec 14 2026): `git merge` and `git push` are blocked while any file is changed or new (`changed_paths`), naming the files, as a commit before them failed or was forgotten; once `main` on GitHub held tests without their code for it. A commit earlier in the line counts only through a chain of `&&`, which stops if it fails. `merge --abort`, `--continue` and `--quit` pass, and so does `push --delete` (`-d`), which publishes nothing. It can't see a commit that held less than meant because an edit beside it was refused: the files are clean then.

**Git's hooks skipped** (`skipped_git_hooks`; the user's go, Dec 25 2026): `--no-verify`, `git commit -n` and `-c core.hooksPath=` are blocked, as they skip the check for personal details and the [recorded pass](recorded-pass.md). `git merge -n` and `git push -n` mean something else and pass. It doesn't see `git config` turning the hooks off.

**Heredocs** (`docs/MISTAKES_FIXED.md`): a heredoc whose body holds a backslash is blocked. The Bash tool turned an escaped line break in one into a real one three times; the refusal says to write the script with Write, or change the file with Edit.

**Waiting in a loop** (`docs/MISTAKES_FIXED.md`; the user's go, Dec 22 2026): a `sleep` or `Start-Sleep` inside a loop, bash's or PowerShell's, is blocked (`sleep_in_loop`), as a background run tells its own end; one such loop watched for a line that never came. A sleep alone, before or after a loop passes, and so does the word in a message, a heredoc or a name. It doesn't see a loop inside a script or in quotes.

**The suite's output** (`docs/MISTAKES_FIXED.md`): `tools/visible_tests.ps1` piped into anything is blocked, as a pipe hides its exit code and `tail` or `grep` may cut off the one failure; three times it did or could have. The refusal says to send the output to `build/suite.txt`, print the exit code and search the file. Reading the script itself through a pipe passes.

**Tests after a build** (`docs/MISTAKES_FIXED.md`): a test program (`TEST_PROGRAMS`) run after a builder (`BUILDERS`) is blocked unless only `&&` joins them, since a failed build would leave the old program to run and pass; four times it did. A `;`, `||` or a line break anywhere between them breaks the join, and so does a pipe straight after the build, whose failure it hides; a pipe after a test leaves it. PowerShell's `if ($LASTEXITCODE -eq 0) { ... }` reads as one command, `if`, so it passes; so do tests run before a build, or with none.

**Backups and temporary files** (`docs/MISTAKES_FIXED.md`): a write into /tmp, C:/tmp or a path starting `..` is blocked (`is_outside`); four went there instead of the session's scratchpad. A write is a `cp`, `copy` or `Copy-Item`'s last word, a redirect's target (`> f`, `>>f`, `2> f`), and `tee`'s, `Out-File`'s, `Set-Content`'s and `Add-Content`'s paths (`written_paths`). Reading from there, `2>&1`, the null device, and paths inside a quoted message pass.

**The roadmap tidy** ([roadmap.md](roadmap.md); the user's go, Dec 21 2026): a merge into `main` is blocked while the merged branch's own `ROADMAP.md`, read from git, holds finished steps or an old "Now" (`untidied` in `tools/roadmap.py`), saying which and the script to run. A branch may hold them until then, as steps are ticked while it is built. It can't see a branch named in quotes, nor a merge in the same line as the checkout of `main`; two tidy branches merged may still leave an old "Now", which the next merge shows.

**The roadmap line** (rule 2, and Docs in `CLAUDE.md`): on a feature branch, a commit changing code (`src/`, `tests/`, `tools/`, the root build files) must change `ROADMAP.md` too, ticking or rewriting its step's line, or listing the piece it finishes. Docs-only commits and merge commits pass; `sed -i` is refused, so the line is changed with Edit before. It cannot see a split only announced in chat, which rule 2 covers: the pieces go on the roadmap before their code.

**Tests first** (rule 3; the user approved, Dec 9 2026, after code came before its tests five times): on a feature branch, a commit changing `src/` or a tool's Python is refused until an earlier commit on the branch (`git diff main...HEAD`) added a test: anything in `tests/` but its `CMakeLists.txt`, or a tool's `test_*.py`. Tests in the same commit don't count, so they go in their own command first. A change no test can see (a rename, a comment) passes with `No new tests:` and the reason in its message (`NO_NEW_TESTS`). Merges and `main` pass. The hook sees the order only; that the tests were seen failing is the plants' job (`tools/plant.py`).

**Plants in the foreground** (`docs/MISTAKES_FIXED.md`; the user approved, Dec 15 2026): `tools/plant.py` and `tools/random_programs.py` with the tool's `run_in_background` set are blocked (`FOREGROUND_SCRIPTS`), as both rebuild the compiler another run may use and a killed plant run leaves its bug in; three times one ran in the background. A run killed anyway, as by a session restarting, leaves the plant tool's backups in `build/plant-backup`, so the next session starts by naming the files and `plant.py --restore`.

**Slow runs:** building a target named in `SLOW_TARGETS`, with Ninja, Make or `cmake --build`, asks the user. The list is empty: each slow suite is added when it arrives.

**Formatting** (CLAUDE.md, "Conventions for the compiler's C++"): a C++ file Claude wrote that is ours to format is formatted in place with the project's `.clang-format`. Which files are ours and where clang-format is found are the format check's (`docs/architecture/format-check.md`), imported: one home for each. The project is found from `CLAUDE_PROJECT_DIR`, not the shell's folder, which a `cd` moves. Not finding clang-format, or its failing, is shown to Claude, so no file stays unformatted in silence. Only the file written changes. After each Bash or PowerShell command, `changed-format` does the same for every C++ file `git diff HEAD` or `git ls-files --others` names, so a script's edit or a planted bug is formatted too; clang-format rewrites only files it changes, so the cost grows with what changed. Both then show any word split across string literals in the files they formatted, with its line (`split_words_in`, the format check's), as clang-format leaves a long literal in pieces.

**The delete guard** (the user's go, Dec 28 2026) is no check of this repo's: a hook in the user's own settings, for every project, blocking recursive deletes outside the project and the session's scratchpad. It lives in the user's private `claude-setup` repo and is switched on once per PC. A session's start said so where it was missing, until the user dropped that on Dec 30 2026: they install it when they want the protection, and anyone else who clones Caracal was sent to a repo they can't see.

## Before a commit

Two reminders, never blocks: a number retuned on purpose vanishes too, and most commits (fixes, tuning) change nothing a doc describes. Changes are measured against `HEAD`, new files included, since `git add -A && git commit` stages in the same command.

- **Vanished facts** (`.claude/rules/docs.md`, "Compact, never lose meaning"): each fact a changed doc had at `HEAD` that no doc has now, by the doc it was in, at most 30. Facts are backticked names, link targets, and numbers that say something: a decimal, two digits or more, or a unit. A current doc's fact (`is_current_doc` in the docs check) is kept only by a current doc, so the build log naming it does not stand in for its description dropped from an architecture file. The roadmap's, build log's and research's facts may move anywhere.
- **Docs reminder:** changed code whose architecture file did not change, by that file. Code is anything in `src/`, `tests/` or `tools/`, the root build files, and whatever a `Covers:` line claims; never a doc. Its file is the one with the longest covering prefix (`covering_docs` in the docs check); code no line claims is named too, so it gets a home.

## Reading a command line

A check sees each program a line runs, never text that only names one. Heredoc bodies are dropped. Quoted text is masked while the line is split at `;`, `|`, `&&`, `||` and line breaks, so a `;` in a commit message starts no command. Each command remembers whether `&&` joined it to the one before. Each command's program is its first word after PowerShell's `&`, bash's `VAR=value` and the wrappers `timeout 600` and `nice -n 10` (which mark it low priority; before them, a `timeout` hid caracal from the tag check), and the progress window's starter up to its `--` (`after_window_starter`, low priority too), so every check sees the command it runs, by bare name (`C:\x\Ninja.EXE` is `ninja`). Its words have quoted text emptied, for the program and target checks; its text keeps the quotes, where a flag may hide (`CMAKE_CXX_FLAGS="-O2 -DNDEBUG"`).

## Cost

One Python start per shell command or file edit, a fraction of a second, growing with the command's length. A build, test or other heavy run adds one list of the running processes. A merge or push adds two git calls listing the changed files and one list of the running processes, a merge one more git call reading the branch's roadmap; a commit a few, and one read of every doc, since a fact may have moved to any of them.

## Tests

`tools/hooks/test_claude_hooks.py` (`unittest`): each check's logic as functions fed made-up commands, and the script run end to end as Claude Code runs it. Planted bugs run with `-B` after deleting Python's `__pycache__` folder in `tools/hooks/`, as for the docs check.
