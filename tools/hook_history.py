"""Adds to the hooks' counts what they answered before they counted, read from Claude Code's session logs
(docs/architecture/hook-counts.md).

    python -I tools/hook_history.py <Claude Code's folder of this project's logs, ~/.claude/projects/...>

Once a computer is enough; a second run adds nothing.
"""

import datetime
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hook_counts  # noqa: E402

# How each rule's words start, or what they hold: the logs keep the words only. After the |, how it once said it.
WORDINGS = [
    ("held-back", r"A call a hook refused shortly"),
    ("heredoc-backslash", r"This heredoc's body holds a backslash"),
    ("sed-in-place", r"sed -i changes nothing"),
    ("untagged-run", r"Add '--set runName"),
    ("normal-priority", r"Builds and tests run at low priority|Tests run at low priority"),
    ("tests-after-build", r"A test program runs after a build"),
    ("main-branch", r"Committing straight onto main|Merges into main use --no-ff"),
    ("piped-suite", r"A pipe hides the suite's exit code"),
    ("outside-window", r"A heavy run shows in the progress window|A build runs at low priority, in the progress window"),
    ("sleep-in-loop", r"A sleep in a loop"),
    ("write-outside", r"Temporary files and backups go in the scratchpad|Backups go in the scratchpad"),
    ("merge-beside-run", r"A merge or push waits for the suite's end"),
    ("second-heavy-run", r"One heavy run at a time"),
    ("roadmap-line", r"This commit changes code .* but not ROADMAP\.md"),
    ("tests-first", r"This commit changes code .* but no earlier commit"),
    ("untidied-roadmap", r"On \S+, .* run python -I tools/roadmap\.py"),
    ("discarding-in-chain", r"'.*' throws work away"),
    ("git-hooks-skipped", r"'.*' skips git's hooks"),
    ("background-run", r"'.*' runs in the foreground"),
    ("uncommitted-files", r"'.*' while files are uncommitted"),
    ("relative-program", r".* is a relative path with /"),
    ("forbidden-flags", r".* is never used here \(CLAUDE\.md rule 3\)"),
    ("runs-going", r"Your caracal runs are still going"),
    ("decision-unplanned", r"This reply asks a 'Decision needed:' question"),
    ("formatting", r"format: |clang-format "),
    ("docs-reminder", r"Docs reminder: |Gone from every doc"),
    ("left-plants", r"A plant run was killed"),
    ("undecided-mistakes", r"Decision needed: mistakes at"),
]
WORDINGS = [(rule, re.compile(words, re.DOTALL)) for rule, words in WORDINGS]

BLOCKED_CALL = re.compile(r"PreToolUse:\S+ hook error: \[[^\]]*\]: ")
STOPPED = re.compile(r"Stop hook feedback:\s*\[[^\]]*\]: ")
HOOK_NAME = re.compile(r"\[[^\]]*\]: ")

# A line worth reading: a tool call, for its command, or a hook's words.
WORTH_READING = re.compile(r'"tool_use"|hook error: |Stop hook feedback|"hook_(blocking_error|system_message|success)"')

# How much later than the hook's own count the same answer may stand in Claude Code's log.
SAME_ANSWER_SECONDS = 60


def rule_of(reason):
    for rule, words in WORDINGS:
        if words.match(reason):
            return rule
    return None


# A hook's words in one entry: (what names it, blocked or reminded, its reason).
def words_in(entry):
    content = (entry.get("message") or {}).get("content")
    if entry.get("type") == "attachment":
        attachment = entry["attachment"]
        return [(attachment.get("toolUseID"), "reminded", reason) for reason in reminder_in(attachment)]
    if entry.get("type") != "user":
        return []
    if isinstance(content, str):
        stopped = STOPPED.match(content)
        return [(entry.get("uuid"), "blocked", content[stopped.end():])] if stopped else []
    found = []
    for block in content or []:
        if block.get("type") == "tool_result" and block.get("is_error"):
            text = text_of(block.get("content"))
            refused = BLOCKED_CALL.match(text)
            if refused:
                found.append((block["tool_use_id"], "blocked", text[refused.end():]))
    return found


# What went ahead with a word to Claude: formatting, after the edit, and the reminders, which older versions of Claude
# Code kept as a message and newer ones as the hook's own output.
def reminder_in(attachment):
    kind = attachment.get("type")
    if kind == "hook_blocking_error" and attachment.get("hookEvent") == "PostToolUse":
        return [HOOK_NAME.sub("", attachment["blockingError"]["blockingError"], count=1)]
    if kind == "hook_system_message":
        return [attachment["content"]]
    if kind == "hook_success" and "systemMessage" in (attachment.get("stdout") or ""):
        return [json.loads(attachment["stdout"])["systemMessage"]]
    return []


def text_of(content):
    if isinstance(content, list):
        return "".join(part.get("text", "") for part in content if isinstance(part, dict))
    return content or ""


# The command or file of each tool call in an entry, by the call's name.
def commands_in(entry):
    content = (entry.get("message") or {}).get("content")
    if entry.get("type") != "assistant" or not isinstance(content, list):
        return {}
    calls = [block for block in content if block.get("type") == "tool_use"]
    return {call["id"]: call["input"].get("command") or call["input"].get("file_path") or "" for call in calls}


# Claude Code writes UTC; the hooks this computer's own time.
def local_time(when):
    moment = datetime.datetime.fromisoformat(when.replace("Z", "+00:00"))
    return moment.astimezone().replace(tzinfo=None).isoformat(timespec="seconds")


# Every answer in the logs, the oldest first, and the reasons no rule is known by. One in several logs counts once, and
# a copy without a time never does.
def answers_in(logs):
    answers = {}
    unknown = []
    for path in sorted(logs.rglob("*.jsonl")):
        commands = {}
        with open(path, encoding="utf-8", errors="replace") as lines:
            for line in lines:
                if not WORTH_READING.search(line):
                    continue
                try:
                    entry = json.loads(line)
                except ValueError:
                    continue
                commands |= commands_in(entry)
                if not entry.get("timestamp"):
                    continue
                for name, kind, reason in words_in(entry):
                    rule = rule_of(reason)
                    if rule is None:
                        unknown.append(reason)
                    elif (name, rule) not in answers:
                        answers[name, rule] = {
                            "when": local_time(entry["timestamp"]), "kind": kind, "rule": rule,
                            "reason": reason.rstrip(), "command": commands.get(name, "")[:hook_counts.MOST_KEPT],
                            "branch": entry.get("gitBranch", ""), "session": entry.get("sessionId", "")}
    return sorted(answers.values(), key=lambda answer: answer["when"]), unknown


# The answers the hooks' log doesn't hold yet. Each of its lines stands for one answer at most, as a command sent twice
# is blocked twice.
def not_counted_yet(answers, counted):
    left = {}
    for entry in counted:
        left.setdefault((entry["rule"], entry["command"]), []).append(entry["when"])
    new = []
    for answer in answers:
        times = left.get((answer["rule"], answer["command"]), [])
        same = next((when for when in times if seconds_apart(when, answer["when"]) <= SAME_ANSWER_SECONDS), None)
        if same is None:
            new.append(answer)
        else:
            times.remove(same)
    return new


def seconds_apart(one, other):
    return abs((datetime.datetime.fromisoformat(one) - datetime.datetime.fromisoformat(other)).total_seconds())


# Adds them to the hooks' log and page; gives how many, and the reasons no rule is known by.
def add_older(root, logs):
    answers, unknown = answers_in(logs)
    return hook_counts.add_entries(root, lambda counted: not_counted_yet(answers, counted)), unknown


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    added, unknown = add_older(Path.cwd(), Path(sys.argv[1]))
    print(f"{added} added to {hook_counts.PAGE}")
    for reason in unknown:
        print(f"no rule known by these words: {reason.strip()[:150]}")


if __name__ == "__main__":
    main()
