# The hooks' counts

Covers: `tools/hook_counts.py`, `tools/test_hook_counts.py`, `tools/test_hook_history.py`

How often each rule of [Claude's hooks](hooks.md) blocked a call, asked the user or reminded Claude, kept up by the hooks alone (the user's ask, Dec 26 2026; [why so](../research/HOOK_COUNTS.md)). Only on this computer: git ignores the folder (the user's choice).

## The files

All in the `hook-log` folder at the repo's root, not in `build`, which may be deleted any time:

| File | Holds |
|---|---|
| `hook-log/counts.md` | The page to read: a row per rule, the most blocked first, then the latest 20 |
| `hook-log/log.jsonl` | One line per answer, never shortened: when, blocked, asked or reminded, the rule, the reason, the first 300 characters of the command (an edit's: the file), the branch, the session |
| `hook-log/counts.json` | The counts so far, so the page is written without reading the log again |

## How it works

- **A hook answers, then it is counted:** `note` in the hooks calls `record`, which adds the log's line, raises the count and writes the page.
- **The log is the truth:** the counts say how long the log was when they were made. Lost, broken, or the log another length, and they are made again from it. A line that can't be read is skipped.
- **A count never changes an answer:** a folder that can't be written is passed over, and the block holds.
- **Calls sent together** take turns by a lock on `hook-log/lock`, tried every 10 ms; after 5 s (`LOCK_SECONDS`) an answer goes uncounted, so no hook is held up.
- **A new rule** gets its name and its row's words in `RULES`; a test compares them with the names the hooks use.

## What counts as what

- **Blocked:** the call didn't run, or Claude's turn was kept going.
- **Asked:** the user got a permission question. What they answered isn't seen.
- **Reminded:** the call went ahead, with a word to Claude. Formatting problems count here, as they come after the edit.

## Cost

Per answer, one line, the counts and the page: it grows with the number of rules, never with the log. A call that passes costs nothing.

## Limits

Whether a block was right isn't known. Git's own hooks aren't counted yet, nor what was blocked before Dec 26 2026.
