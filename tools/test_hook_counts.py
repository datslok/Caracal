"""Tests of tools/hook_counts.py, the count of what the hooks blocked, asked and reminded.

Run from the repo root: python -I tools/test_hook_counts.py (docs/architecture/hook-counts.md)
"""

import concurrent.futures
import datetime
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import hook_counts  # noqa: E402

MONDAY = datetime.datetime(2026, 12, 21, 9, 30, 5)
TUESDAY = datetime.datetime(2026, 12, 22, 10, 0, 0)


class HookCounts(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)

    def record(self, rule="sed-in-place", kind="blocked", when=MONDAY, reason="no", command="sed -i x"):
        hook_counts.record(self.root, kind, rule, reason, command=command, session="s1", when=when)

    def page(self):
        return (self.root / hook_counts.PAGE).read_text(encoding="utf-8")

    # A rule's row in the page's first table, as its cells.
    def row(self, rule):
        title = hook_counts.RULES[rule]
        for line in self.page().split("## Latest")[0].splitlines():
            if line.startswith(f"| {title} |"):
                return [cell.strip() for cell in line.strip("|").split("|")][1:]
        self.fail(f"no row for {rule}")

    def entries(self):
        return [json.loads(line) for line in (self.root / hook_counts.LOG).read_text(encoding="utf-8").splitlines()]

    def test_each_kind_is_counted_apart(self):
        self.record()
        self.record(when=TUESDAY)
        self.record(kind="asked", when=TUESDAY)
        self.record(kind="reminded", rule="docs-reminder")
        self.assertEqual(self.row("sed-in-place"), ["2", "1", "0", "Dec 21 2026", "Dec 22 2026"])
        self.assertEqual(self.row("docs-reminder"), ["0", "0", "1", "Dec 21 2026", "Dec 21 2026"])

    # A rule that never fires is worth seeing too.
    def test_every_rule_has_a_row(self):
        self.record()
        for rule in hook_counts.RULES:
            if rule != "sed-in-place":
                self.assertEqual(self.row(rule), ["0", "0", "0", "", ""], rule)

    def test_the_most_blocked_come_first(self):
        self.record(rule="tests-first")
        self.record(rule="sleep-in-loop")
        self.record(rule="sleep-in-loop")
        page = self.page()
        self.assertLess(page.index(hook_counts.RULES["sleep-in-loop"]), page.index(hook_counts.RULES["tests-first"]))

    def test_an_entry_keeps_what_happened(self):
        (self.root / ".git").mkdir()
        (self.root / ".git" / "HEAD").write_text("ref: refs/heads/list-order\n", encoding="utf-8")
        self.record(reason="changes nothing\nin silence")
        self.assertEqual(self.entries(), [{"when": "2026-12-21T09:30:05", "kind": "blocked", "rule": "sed-in-place",
                                           "reason": "changes nothing\nin silence", "command": "sed -i x",
                                           "branch": "list-order", "session": "s1"}])

    # A command can hold a whole script: only its start is kept.
    def test_a_long_command_is_cut(self):
        self.record(command="x" * 5000)
        self.assertEqual(len(self.entries()[0]["command"]), hook_counts.MOST_KEPT)

    # A line break or a bar in a command would break the table.
    def test_a_command_stays_in_its_cell(self):
        self.record(command="cat a |\nsed -i `x`")
        latest = [line for line in self.page().split("## Latest")[1].splitlines() if "cat a" in line]
        self.assertEqual(len(latest), 1)
        self.assertIn(r"cat a \| sed -i 'x'", latest[0])

    def test_the_latest_are_newest_first_and_few(self):
        for number in range(hook_counts.LATEST_SHOWN + 5):
            self.record(command=f"run{number}.", when=MONDAY + datetime.timedelta(minutes=number))
        latest = self.page().split("## Latest")[1]
        self.assertEqual(latest.count("run"), hook_counts.LATEST_SHOWN)
        self.assertNotIn("run4.", latest)
        self.assertLess(latest.index(f"run{hook_counts.LATEST_SHOWN + 4}."), latest.index("run5."))

    # The log is the truth: counts lost, broken or behind it are made again from it.
    def test_lost_counts_come_back_from_the_log(self):
        for spoil in [lambda file: file.unlink(), lambda file: file.write_text("{", encoding="utf-8"),
                      lambda file: file.write_text("[]", encoding="utf-8")]:
            before = len(self.entries()) if (self.root / hook_counts.LOG).exists() else 0
            self.record()
            spoil(self.root / hook_counts.COUNTS)
            self.record()
            self.assertEqual(self.row("sed-in-place")[0], str(before + 2))

    def test_a_line_added_to_the_log_by_hand_is_counted(self):
        self.record()
        line = json.dumps(dict(self.entries()[0], when="2026-12-01T08:00:00"))
        with open(self.root / hook_counts.LOG, "a", encoding="utf-8", newline="\n") as log:
            log.write(line + "\n")
        self.record(when=TUESDAY)
        self.assertEqual(self.row("sed-in-place"), ["3", "0", "0", "Dec 1 2026", "Dec 22 2026"])

    # Without a line cut short by a power cut, the rest still counts.
    def test_a_broken_line_is_skipped(self):
        self.record()
        with open(self.root / hook_counts.LOG, "a", encoding="utf-8", newline="\n") as log:
            log.write('{"when": "2026\n')
        self.record()
        self.assertEqual(self.row("sed-in-place")[0], "2")

    # Calls sent together are blocked together.
    def test_many_at_once_are_all_counted(self):
        with concurrent.futures.ThreadPoolExecutor(8) as pool:
            list(pool.map(lambda _: self.record(), range(8)))
        self.assertEqual((len(self.entries()), self.row("sed-in-place")[0]), (8, "8"))

    # The hook's answer matters more than its count.
    def test_a_folder_that_cannot_be_written_is_no_error(self):
        (self.root / hook_counts.FOLDER).write_text("a file in its place", encoding="utf-8")
        self.record()


# Git's real hooks in a repo of their own, the checks they run played by scripts that say and answer what a test wants.
class GitsHooks(unittest.TestCase):
    CHECKS = ("personal_check.py", "docs_check.py", "recorded_pass.py")

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name) / "repo"
        shutil.copytree(TOOLS / "githooks", self.root / "tools" / "githooks")
        shutil.copy(TOOLS / "hook_counts.py", self.root / "tools")
        for check in self.CHECKS:
            self.play(check, "", 0)
        # Started by a git hook, git's own variables would point every command here at the outer repo.
        self.environment = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
        self.git("init", "-q", "-b", "main")
        self.git("init", "-q", "--bare", "../remote.git")
        self.git("remote", "add", "origin", "../remote.git")

    def play(self, check, says, code):
        (self.root / "tools" / check).write_text(f"import sys\nif {says!r}:\n    print({says!r})\nsys.exit({code})\n",
                                                 encoding="utf-8")

    def git(self, *arguments):
        done = subprocess.run(["git", "-c", "user.name=test", "-c", "user.email=", "-c", "core.hooksPath=tools/githooks",
                               *arguments], cwd=self.root, env=self.environment, capture_output=True, encoding="utf-8",
                              timeout=30)
        return done.returncode, done.stdout + done.stderr

    def commit(self):
        self.git("add", "tools")
        return self.git("commit", "-m", "first")

    def counted(self):
        log = self.root / hook_counts.LOG
        entries = [json.loads(line) for line in log.read_text(encoding="utf-8").splitlines()] if log.exists() else []
        return [(entry["kind"], entry["rule"], entry["command"], entry["reason"]) for entry in entries]

    def test_a_refused_commit_is_counted_and_told(self):
        self.play("docs_check.py", "docs: a.md is \"too\" long", 1)
        code, printed = self.commit()
        self.assertNotEqual(code, 0)
        self.assertIn("docs: a.md is \"too\" long", printed)
        self.assertEqual(self.counted(), [("blocked", "docs-check", "pre-commit", "docs: a.md is \"too\" long")])

    # The log would keep the very detail the check kept out.
    def test_a_personal_detail_stays_out_of_the_log(self):
        self.play("personal_check.py", "a.md:2: someone's name", 1)
        code, printed = self.commit()
        self.assertNotEqual(code, 0)
        self.assertIn("someone's name", printed)
        self.assertEqual([entry[:3] for entry in self.counted()], [("blocked", "personal-details", "pre-commit")])
        for file in (self.root / hook_counts.FOLDER).iterdir():
            self.assertNotIn("someone", file.read_text(encoding="utf-8"), file.name)

    def test_a_refused_merge_and_push_are_counted(self):
        self.play("recorded_pass.py", "Refused: no pass", 1)
        self.assertNotEqual(self.commit()[0], 0)
        self.play("recorded_pass.py", "", 0)
        self.assertEqual(self.commit()[0], 0)
        self.play("recorded_pass.py", "Refused: no pass", 1)
        self.assertNotEqual(self.git("push", "origin", "main")[0], 0)
        self.assertEqual(self.counted(), [("blocked", "recorded-pass", "commit-msg", "Refused: no pass"),
                                          ("blocked", "recorded-pass", "pre-push", "Refused: no pass")])

    # The push's branches come on stdin, which the check must still get.
    def test_the_push_check_reads_what_git_gives(self):
        self.assertEqual(self.commit()[0], 0)
        (self.root / "tools" / "recorded_pass.py").write_text(
            "import sys\nsys.exit(0 if 'refs/heads/main' in sys.stdin.read() else 1)\n", encoding="utf-8")
        code, printed = self.git("push", "origin", "main")
        self.assertEqual(code, 0, printed)

    def test_a_commit_that_passes_is_not_counted(self):
        code, printed = self.commit()
        self.assertEqual(code, 0, printed)
        self.assertEqual(self.counted(), [])

    # The refusal must hold even when it can't be counted.
    def test_a_refusal_holds_without_its_count(self):
        self.play("docs_check.py", "docs: no", 1)
        (self.root / "tools" / "hook_counts.py").write_text("raise SystemExit(0)\n", encoding="utf-8")
        self.assertNotEqual(self.commit()[0], 0)


if __name__ == "__main__":
    unittest.main(testRunner=unittest.TextTestRunner(stream=sys.stdout, verbosity=1))
