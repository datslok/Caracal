# Mistakes

Everything that goes wrong in Claude's work on Caracal: a shell that crashes, a command eaten or blocked, a bug made, a tool misread. **Rule (the user's, Dec 3 2026):** each goes here when it happens; one already here gets its count raised and its date updated. At 3, Claude proposes a rule, a skill or a hook that prevents it, and the line says which one was made.

Counts before Dec 3 2026 weren't kept: those mistakes start at 1, noted "earlier".

| Mistake | Count | Last | What prevents it |
|---|---|---|---|
| A decision offered an option worse in every case ("Pro: none that A lacks") instead of leaving it out in a line, against rule 1; the user caught it | 2 | Dec 3 2026 | Before sending options, check each has a pro the others lack |
| The branch hook checks a command before it runs, so `git checkout -b x && … git commit` in one command is refused as a commit on `main` | 3 | Dec 3 2026 | Hook (`mistake-hooks`): a branch made earlier in the command, joined by `&&`, counts; otherwise the refusal says to join with `&&` |
| Docs forgotten in a feature's branch, then committed straight onto `main` after the merge; the branch hook refused it | 1 | Dec 4 2026 | Before merging, read the docs hook's reminder and update the architecture docs it names on the branch |
| A source's link written from memory (a made-up address for Schubfach's paper), caught before committing | 1 | Dec 3 2026 | Cite only links a search or an existing doc gave |
| New sections appended to a research file without checking its budget; the docs check refused the commit | 1 | Dec 3 2026 | Check the file's size first; a new topic gets its own file |
| A find-and-replace written from a guess of a file's text, not the text read, found nothing | 1 | Dec 3 2026 | Read the lines before replacing them |
| C++ edited by a script (Python, or `sed` adding an include) skips the format hook, so the format check fails afterwards | 2 | Dec 4 2026 | Edit C++ with Edit, or run clang-format after a script |
| `tests.exe <word>` matches test names, not file names: `tests.exe lex`, then `tests.exe big`, found nothing; then `mismatched` (a message file's name) and `everyMessageFile` (a guessed name); and it minds capitals: `Const` skipped tests named `consts…`, so two plants looked uncaught | 5 | Dec 4 2026 | Name a word from the tests' names; proposed at 3: on no match, `tests.exe` lists the nearest names; at 5 the user approved: `tests.exe` matches the word without minding capitals (`roadmap-hook-and-test-filter`) |
| A commit changing code without touching ROADMAP.md is refused by the roadmap hook, also when the edit is in the same command, since hooks check before it runs | 3 | Dec 4 2026 | Tick or add the step's line in a command before the commit; at 3 the user approved: the hook lets a commit pass after `sed -i … ROADMAP.md` earlier in its `&&` chain (`roadmap-hook-and-test-filter`) |
| The Bash tool turns `\n` inside heredoc'd Python into real newlines, breaking C++ string escapes written that way; the third time, the user caught it; twenty-four times more the new hook caught it | 27 | Dec 4 2026 | Hook (`mistake-hooks`): a heredoc whose body holds a backslash is blocked; use Write or Edit |
| `git switch -c x && cat >> f <<'EOF'` … `EOF` then `git commit` in one command: the line after a heredoc's end starts a new chain, so the branch hook saw a commit on `main` and blocked the whole command | 1 | Dec 4 2026 | Make the branch in its own command before a heredoc |
| The suite's output filtered for its test count hid a failing format check (clang-format splits a long string literal anew on every run); only the tool's "Exit code 1" showed it | 1 | Dec 4 2026 | Print the suite's exit code with its output; build a long message from parts, never one long literal |
| A planted bug broke the build (a parameter left unused under `-Werror`; later a second `case` for one keyword, seen before it ran), while the command ran the old `tests.exe` whatever the build did, its output filtered away | 2 | Dec 4 2026 | Chain the test run after the build (`&&`; in PowerShell `if ($LASTEXITCODE -eq 0)`), so a failed build runs nothing; a plant changes behaviour, never the code's shape |
| `f32` was built without a test of each operator on it at run time: `//` and `%` on two f32s called the f64 runtime functions, and the compiler crashed on broken LLVM code; found while planning the next step | 1 | Dec 3 2026 | A new type gets a test of every operator on it, at run time and folded |
| The Stop hook decoded PowerShell's output with the Windows code page; one unreadable byte crashed it, which lets Claude stop; a flaky test showed it | 1 | Dec 3 2026 | Decode a program's output as UTF-8 with `errors="replace"`, as `git()` does |
| A test fed zero to `shortestDecimal` (below 1e-45, the smallest f32), which loops forever; the watchdog fired, then `tests.exe` hung in Windows' exit, unkillable, locking the file | 1 | Dec 3 2026 | Check a test's neighbours stay positive; rename a locked `tests.exe` aside to rebuild |
| `timeout 300 tests.exe \| tail` in Bash didn't stop a hung run, and left `timeout` and `tail` running | 1 | Dec 3 2026 | Run long tests through `Start-Process` with `WaitForExit(limit)`, output to a file |
| A script run before the file it reads was written (it failed before changing anything) | 1 | Dec 3 2026 | Write the input file in an earlier step |
| A backup copy written outside the repo and the scratchpad (one folder up; later `/tmp`), then deleted | 2 | Dec 4 2026 | Backups go in the scratchpad only |
| A size reported from a difference of `.git`'s size before and after a checkout, leaving out what the first step downloaded: the user was told 9 MB for 12.6 | 1 | Dec 4 2026 | Measure the thing itself (`git count-objects -vH`, a pack's size), not a difference |
| A `sed` replacement with an alternation matched nothing and said nothing; seen only when its output printed the old lines | 1 | Dec 4 2026 | Use Edit for code, or print the changed lines and look |
| A feature's code edited on `main` without making its branch first; noticed before any commit, the branch made then | 1 | Dec 4 2026 | Make the step's branch before its first edit, tests included |
| A shell function ran `sed … $1 > $2.ll` with input and output the same file, which emptied it; the link failed | 1 | Dec 4 2026 | Write a changed copy under a new name, never over the file read |
| Git Bash turned a git argument `/libc/` into a Windows path, so a sparse checkout took nothing | 1 | Dec 4 2026 | No leading slash in arguments to git from Git Bash |
| A Python function named like the module it uses (`fetch` in a file importing `fetch`) hid the module; caught on reading before the first run | 1 | Dec 4 2026 | Name a function for what it does, never a module's name |
| clang-format splits adjacent string literals mid-word | 1 (earlier) | earlier | `textLines({...})` in tests |
| clang-format reflows test lines, so a later Python find-and-replace on them fails | 1 (earlier) | earlier | Use Edit on formatted C++ |
| A Python script's `write_text` wrote CRLF line endings on Windows; git turned them to LF on commit | 1 | Dec 4 2026 | `write_text(..., newline="\n")` in scripts that write repo files |
| PowerShell 5.1's `Set-Content -Encoding utf8` adds a byte-order mark | 1 (earlier) | earlier | Strip the mark, or write through another tool |
