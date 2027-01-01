"""Counts what the hooks block, ask and remind of, and writes the page showing it, on this computer only
(docs/architecture/hook-counts.md; the user's choice, Dec 26 2026).

Claude's hooks call record, tools/hook_history.py add_entries, and git's hooks, once a check refused, from the repo root:
    python -I tools/hook_counts.py <rule> <git's hook>    what the check said on stdin
"""

import contextlib
import datetime
import json
import msvcrt
import os
import sys
import time
from pathlib import Path

FOLDER = "hook-log"
LOG = f"{FOLDER}/log.jsonl"
COUNTS = f"{FOLDER}/counts.json"
PAGE = f"{FOLDER}/counts.md"
LOCK = f"{FOLDER}/lock"

KINDS = ("blocked", "asked", "reminded")

# How long an answer waits for the others being counted; then it goes uncounted, so no hook is held up.
LOCK_SECONDS = 5

# The most characters kept of a command, which may hold a whole script; the latest answers the page shows, and the
# most characters of a command and a reason there.
MOST_KEPT = 300
LATEST_SHOWN = 20
MOST_SHOWN = 100

# Each rule's name in the log and its row's words.
RULES = {
    "held-back": "Held back once after another refusal",
    "suite-beside-commit": "The suite sent beside a commit",
    "background-run": "Plants or random programs in the background",
    "forbidden-flags": "A flag that breaks the tests",
    "untagged-run": "caracal without its tag",
    "heredoc-backslash": "A heredoc with a backslash",
    "sed-in-place": "`sed -i` on a repo file",
    "sleep-in-loop": "Waiting in a loop",
    "write-outside": "A write into /tmp or above the repo",
    "discarding-in-chain": "Throwing work away in a chain",
    "git-hooks-skipped": "Git's hooks skipped",
    "normal-priority": "caracal at normal priority",
    "outside-window": "A heavy run outside the progress window",
    "shown-window": "A program's window popping up unasked",
    "piped-suite": "The suite's output piped on",
    "tests-after-build": "Tests after a build without `&&`",
    "main-branch": "A commit on `main`, or a merge without `--no-ff`",
    "untidied-roadmap": "A merge with finished steps on the roadmap",
    "roadmap-line": "Code committed without its roadmap line",
    "tests-first": "Code committed before its tests",
    "uncommitted-files": "A merge or push over uncommitted files",
    "merge-beside-run": "A merge or push while a heavy run goes",
    "second-heavy-run": "A second heavy run",
    "slow-run": "A slow suite",
    "docs-reminder": "Docs to look at before a commit",
    "relative-program": "A program started by a relative path",
    "formatting": "C++ not formatted, or a split word",
    "runs-going": "Claude's runs of caracal still going",
    "decision-unplanned": "A decision asked without `plan-change`",
    "left-plants": "A planted bug left in",
    "undecided-mistakes": "Mistakes waiting for the user's answer",
    "personal-details": "Git's: a personal detail in a commit",
    "docs-check": "Git's: docs untrue or too big",
    "recorded-pass": "Git's: a merge or push the suite hasn't passed on",
}

# The rule whose words may hold the very detail it kept out, so they aren't logged.
PERSONAL_RULE = "personal-details"


# Counts one answer of a hook. No error gets out, whatever it is: a hook that crashes lets the call through.
def record(root, kind, rule, reason, command="", session="", when=None):
    with contextlib.suppress(Exception):
        entry = {"when": (when or datetime.datetime.now()).isoformat(timespec="seconds"), "kind": kind, "rule": rule,
                 "reason": reason, "command": command[:MOST_KEPT], "branch": current_branch(root), "session": session}
        with one_at_a_time(root):
            write_entries(root, [entry])


# Adds the entries `choose` picks once it has seen the log's own, and gives how many. Reads the whole log.
def add_entries(root, choose):
    with one_at_a_time(root):
        entries = choose(log_entries(root))
        write_entries(root, entries)
    return len(entries)


# In the log, the counts and the page. The lock is the caller's.
def write_entries(root, entries):
    counts = counts_so_far(root)
    with open(root / LOG, "ab") as log:
        for entry in entries:
            log.write((json.dumps(entry, ensure_ascii=False) + "\n").encode("utf-8", errors="replace"))
            add(counts, entry)
    counts["log bytes"] = log_bytes(root)
    write_whole(root / COUNTS, json.dumps(counts, ensure_ascii=False, indent=1))
    write_whole(root / PAGE, page(counts))


# Read from git's own file, as starting git takes longer than all the rest.
def current_branch(root):
    try:
        head = (root / ".git" / "HEAD").read_text(encoding="utf-8").strip()
    except OSError:
        return ""
    return head.removeprefix("ref: refs/heads/")


# Calls sent together are blocked together, each by a hook process of its own. Windows' own waiting lock, LK_LOCK, tries
# only once a second, so eight at once took 7 s.
@contextlib.contextmanager
def one_at_a_time(root):
    give_up = time.monotonic() + LOCK_SECONDS
    (root / FOLDER).mkdir(exist_ok=True)
    with open(root / LOCK, "a+b") as file:
        file.seek(0)
        while True:
            try:
                msvcrt.locking(file.fileno(), msvcrt.LK_NBLCK, 1)
                break
            except OSError:
                if time.monotonic() > give_up:
                    raise
                time.sleep(0.01)
        try:
            yield
        finally:
            file.seek(0)
            msvcrt.locking(file.fileno(), msvcrt.LK_UNLCK, 1)


# Replaced in one go, so a reader never sees half a file.
def write_whole(path, text):
    beside = path.with_name(path.name + ".new")
    beside.write_text(text, encoding="utf-8", errors="replace", newline="\n")
    os.replace(beside, path)


def log_bytes(root):
    try:
        return (root / LOG).stat().st_size
    except OSError:
        return 0


# The counts kept, or made again from the log when they are lost, broken, or of a log of another length.
def counts_so_far(root):
    try:
        counts = json.loads((root / COUNTS).read_text(encoding="utf-8"))
        if counts["log bytes"] == log_bytes(root):
            return counts
    except (OSError, ValueError, KeyError, TypeError):
        pass
    return counts_from_log(root)


def counts_from_log(root):
    counts = {"rules": {}, "latest": [], "log bytes": 0}
    for entry in log_entries(root):
        with contextlib.suppress(KeyError, TypeError):
            add(counts, entry)
    return counts


# The log's lines, but for those that can't be read.
def log_entries(root):
    try:
        lines = (root / LOG).read_text(encoding="utf-8", errors="replace").splitlines()
    except OSError:
        return []
    entries = []
    for line in lines:
        with contextlib.suppress(ValueError):
            entries.append(json.loads(line))
    return entries


# Lines may come out of order, as older ones may be added later: the first, the last and the latest go by their time.
def add(counts, entry):
    when, kind = entry["when"], entry["kind"]
    row = counts["rules"].setdefault(entry["rule"], {"first": when, "last": when} | dict.fromkeys(KINDS, 0))
    row[kind] += 1
    row["first"] = min(row["first"], when)
    row["last"] = max(row["last"], when)
    counts["latest"] = sorted([entry, *counts["latest"]], key=lambda one: one["when"], reverse=True)[:LATEST_SHOWN]


def page(counts):
    rows = counts["rules"]
    empty = {"first": "", "last": ""} | dict.fromkeys(KINDS, 0)
    names = [*RULES, *sorted(set(rows) - set(RULES))]
    names.sort(key=lambda name: [-rows.get(name, empty)[kind] for kind in KINDS])
    blocked = sum(row["blocked"] for row in rows.values())
    since = day(min(row["first"] for row in rows.values()))
    lines = ["# What the hooks stopped", "",
             f"**{blocked} blocked since {since}.** Written by the hooks themselves, on this computer only.", "",
             "| Rule | Blocked | Asked | Reminded | First | Last |", "|---|---|---|---|---|---|"]
    for name in names:
        row = rows.get(name, empty)
        lines.append(f"| {RULES.get(name, name)} | {row['blocked']} | {row['asked']} | {row['reminded']} "
                     f"| {day(row['first'])} | {day(row['last'])} |")
    lines += ["", "## Latest", "", "| When | What | Rule | Branch | Command | Why |", "|---|---|---|---|---|---|"]
    for entry in counts["latest"]:
        lines.append(f"| {day(entry['when'])}, {entry['when'][11:16]} | {entry['kind']} "
                     f"| {RULES.get(entry['rule'], entry['rule'])} | {cell(entry['branch'])} "
                     f"| {cell(entry['command'])} | {cell(entry['reason'])} |")
    return "\n".join(lines) + "\n"


# "2026-12-21T09:30:05" as "Dec 21 2026", as the docs write dates.
def day(when):
    if not when:
        return ""
    date = datetime.datetime.fromisoformat(when)
    return f"{date:%b} {date.day} {date.year}"


# Text on one line of a table, its bars and backticks kept from meaning anything.
def cell(text):
    text = " ".join(text.split())
    if len(text) > MOST_SHOWN:
        text = text[:MOST_SHOWN] + "…"
    return text.replace("`", "'").replace("|", r"\|")


def main():
    rule, hook = sys.argv[1:]
    said = sys.stdin.buffer.read().decode("utf-8", errors="replace").replace("\r\n", "\n").rstrip()
    reason = "(not kept, as it may hold the detail)" if rule == PERSONAL_RULE else said
    record(Path.cwd(), "blocked", rule, reason, command=hook)


if __name__ == "__main__":
    main()
