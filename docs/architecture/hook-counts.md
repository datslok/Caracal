# The hooks' counts

Covers: `tools/hook_counts.py`, `tools/test_hook_counts.py`, `tools/hook_history.py`, `tools/test_hook_history.py`

How often each rule of [Claude's hooks](hooks.md) blocked a call, asked the user or reminded Claude, and what git's own hooks refused, kept up by the hooks alone (the user's ask, Dec 26 2026; [why so](../research/HOOK_COUNTS.md)). Only on this computer: git ignores the folder (the user's choice).

## The files

All in the `hook-log` folder at the repo's root, not in `build`, which may be deleted any time:

| File | Holds |
|---|---|
| `hook-log/counts.md` | The page to read: a row per rule, the most blocked first, then the latest 20 |
| `hook-log/log.jsonl` | One line per answer, never shortened: when, blocked, asked or reminded, the rule, the reason, the first 300 characters of the command (an edit's: the file), the branch, the session |
| `hook-log/counts.json` | The counts so far, so the page is written without reading the log again |

## How it works

- **A hook answers, then it is counted:** `note` in the hooks calls `record`, which adds the log's line, raises the count and writes the page.
- **Git's hooks** run each check through `checked` (`tools/githooks/checked.sh`), which shows what the check says and, when it refuses, counts it with the hook's name as the command. The user's own commits count too, as git's hooks guard both. The suite's runs of the docs check don't.
- **What a personal detail was isn't kept,** as the log would hold the very thing the check kept out.
- **The log is the truth:** the counts say how long the log was when they were made. Lost, broken, or the log another length, and they are made again from it. A line that can't be read is skipped.
- **A count never changes an answer:** a folder that can't be written is passed over, and the block holds.
- **Calls sent together** take turns by a lock on `hook-log/lock`, tried every 10 ms; after 5 s (`LOCK_SECONDS`) an answer goes uncounted, so no hook is held up.
- **A new rule** gets its name and its row's words in `RULES`; a test compares them with the names the hooks use.

## The answers of before

`python -I tools/hook_history.py <folder>`, once a computer, from the repo root: adds what Claude's hooks answered before they counted, read from Claude Code's session logs of this project (its folder in `~/.claude/projects/`). Done on the laptop, Dec 26 2026.

- **The rule is known by its words** (`WORDINGS`), as the logs keep only those; words no rule is known by are printed, never dropped in silence.
- **Each answer once:** Claude Code keeps copies, without a time or in a resumed session. One already in the hooks' log, the same rule and command within 60 s, is left out, so a second run adds nothing.
- **Cost:** every session log is read, 5 s for the laptop's 642 MB.

## What counts as what

- **Blocked:** the call didn't run, or Claude's turn was kept going.
- **Asked:** the user got a permission question. What they answered isn't seen.
- **Reminded:** the call went ahead, with a word to Claude. Formatting problems count here, as they come after the edit.

## Cost

Per answer, one line, the counts and the page: it grows with the number of rules, never with the log. A call that passes costs nothing.

## Limits

Whether a block was right isn't known. Git's hooks are counted from Dec 26 2026 on: Claude Code's logs hold their words only among a command's other output. Of before, only what Claude Code still had: it deletes a session's log after 30 days by default.
