# Counting what the hooks block

Research and plan for `hook-counts`: a page showing how often each hook rule blocked something, kept up by the hooks alone (the user's ask, Dec 26 2026).

**The user's choice, Dec 26 2026: only on this computer,** in a folder git ignores. Weighed: the counts in a doc of the repo too, at each commit; that puts them on GitHub with every computer's in one place, but changes the doc in almost every commit, so branches conflict over it. The counts are about the workflow, not about Caracal.

## What is there already

Claude Code's docs, read Dec 26 2026:

| What | Why not enough |
|---|---|
| Telemetry: `tool_decision` tells of a call a hook refused, `hook_execution_complete` of a hook that blocked ([monitoring](https://code.claude.com/docs/en/monitoring-usage)) | Off unless asked for, and sent to a collector, a separate program |
| The session logs keep each refusal's text | Deleted after 30 days by default ([its folder](https://code.claude.com/docs/en/claude-directory)); a refusal's rule has to be guessed from its wording |

Each hook is given the session's id and, before a tool call, the call itself ([hooks](https://code.claude.com/docs/en/hooks)), so it can write all the page needs.

## The first look

The session logs on the laptop, Dec 1 to 26 2026, each call counted once: 1535 blocks. The 246 first told here missed five in six: most lines call the hook `command hook 2`, not by its file, which was all that was looked for.

| Rule | Blocked |
|---|---|
| A heredoc with a backslash | 486 |
| Held back once after another refusal | 321 |
| No roadmap line | 130 |
| Work thrown away in a chain | 119 |
| Tests after a build without `&&` | 94 |
| caracal without its tag | 68 |
| Code before its tests | 65 |
| A commit on `main` | 53 |
| Normal priority | 48 |
| The suite's output piped | 30 |
| The others together | 121 |

- **The heredoc rule is a third of all blocks,** still coming three weeks after it was made: a refusal doesn't teach, as each session starts anew. Telling each session of it is an idea not decided.
- **Holding back is a fifth,** though made only on Dec 17: maybe too eager.

## The plan

- **Claude's hooks first,** then the blocks of before, from the session logs, as those are deleted; then git's own hooks (personal details, the docs check, the recorded pass).
- **Every rule has a row,** at 0 too, so one that never fires is seen.
- **Kept for each:** when, blocked or asked or reminded, the rule, the reason, the start of the command, the branch and the session.
- **A count never changes an answer:** when it can't be written, the block still holds.
- **Cost:** grows with the number of rules, at each block; never with the history.
- **Left out:** whether a block was right, which a script can't tell.
