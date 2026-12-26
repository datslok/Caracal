"""Tests of tools/recorded_pass.py, and of git's hooks calling it: python -I -B tools/test_recorded_pass.py"""

import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))

import recorded_pass  # noqa: E402

AGREED = "Merge feature: more\n\nNo suite agreed: no C++ changed"


# A repo of its own with git's real hooks, but for pre-commit, which checks this repo's docs; one commit on main, a
# second on the branch `feature`, checked out. Made once and copied for each test, as git takes a second to make it.
class RepoTest(unittest.TestCase):
    made = None

    def setUp(self):
        # Started by a git hook, git's own variables would point every command here at the outer repo.
        self.environment = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
        if RepoTest.made is None:
            RepoTest.made = tempfile.TemporaryDirectory()
            unittest.addModuleCleanup(RepoTest.made.cleanup)
            self.root = Path(RepoTest.made.name) / "repo"
            self.make()
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        shutil.copytree(RepoTest.made.name, folder.name, dirs_exist_ok=True)
        self.root = Path(folder.name) / "repo"

    def make(self):
        hooks = self.root / "tools" / "githooks"
        hooks.mkdir(parents=True)
        for name in ["commit-msg", "pre-push", "checked.sh"]:
            if (TOOLS / "githooks" / name).exists():
                shutil.copy(TOOLS / "githooks" / name, hooks)
        for name in ["personal_check.py", "recorded_pass.py", "docs_only.py", "hook_counts.py"]:
            shutil.copy(TOOLS / name, self.root / "tools")
        self.git("init", "-q", "--bare", "../remote.git")
        self.git("init", "-q", "-b", "main")
        self.git("remote", "add", "origin", "../remote.git")
        self.write(".gitignore", "build\n__pycache__\n")
        self.commit("first")
        self.git("checkout", "-q", "-b", "feature")
        self.write("code.cpp", "one")
        self.commit("second")

    # Whether it succeeded, and what git printed, its errors too.
    def try_git(self, *arguments):
        done = subprocess.run(["git", "-c", "user.name=test", "-c", "user.email=", "-c", "core.autocrlf=false",
                               "-c", "core.hooksPath=tools/githooks", *arguments], cwd=self.root,
                              env=self.environment, capture_output=True, encoding="utf-8", timeout=30)
        return done.returncode == 0, done.stdout + done.stderr

    def git(self, *arguments):
        succeeded, printed = self.try_git(*arguments)
        self.assertTrue(succeeded, printed)
        return printed.strip()

    def write(self, path, text):
        (self.root / path).write_text(text, encoding="utf-8", newline="")

    def commit(self, message):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", message)

    # As the suite does after a pass.
    def record(self):
        tree = recorded_pass.clean_tree(self.root)
        self.assertIsNotNone(tree)
        recorded_pass.record(self.root, tree)

    def merge(self, message="Merge feature: more"):
        self.git("checkout", "-q", "main")
        return self.try_git("merge", "--no-ff", "feature", "-m", message)


class MergeTest(RepoTest):
    def test_a_merge_of_files_that_passed_goes_through(self):
        self.record()
        succeeded, printed = self.merge()
        self.assertTrue(succeeded, printed)

    def test_a_merge_never_tested_is_refused(self):
        succeeded, printed = self.merge()
        self.assertFalse(succeeded)
        self.assertIn("the whole suite hasn't passed on these files", printed)
        self.assertIn("git merge --abort", printed)
        self.assertIn(recorded_pass.AGREED, printed)

    def test_a_change_after_the_pass_is_refused(self):
        self.record()
        self.write("code.cpp", "two")
        self.commit("third")
        self.assertFalse(self.merge()[0])

    # Each side passed alone, but nothing ran on the two together.
    def test_a_moved_main_is_refused_until_the_branch_holds_it(self):
        self.record()
        self.git("checkout", "-q", "main")
        self.git("checkout", "-q", "-b", "other")
        self.write("other.cpp", "one")
        self.commit("other")
        self.record()
        self.git("checkout", "-q", "main")
        self.git("merge", "-q", "--no-ff", "other", "-m", "Merge other")
        self.assertFalse(self.merge()[0])
        self.git("merge", "--abort")
        self.git("checkout", "-q", "feature")
        self.git("merge", "-q", "main", "-m", "main brought in")
        self.record()
        succeeded, printed = self.merge()
        self.assertTrue(succeeded, printed)

    def test_an_agreed_exception_goes_through(self):
        succeeded, printed = self.merge(AGREED)
        self.assertTrue(succeeded, printed)

    # The words alone, or a reason git leaves out as a comment, agree to nothing.
    def test_an_exception_needs_its_reason(self):
        for message in ["Merge feature\n\nNo suite agreed:", "Merge feature\n\nNo suite agreed: ",
                        "Merge feature\n\n# No suite agreed: why", "Merge feature, No suite agreed: why"]:
            self.assertFalse(self.merge(message)[0], message)
            self.git("merge", "--abort")

    # Work on a branch is tested before it reaches main, not at each commit.
    def test_a_branch_is_not_checked(self):
        self.git("checkout", "-q", "main")
        self.git("checkout", "-q", "-b", "other")
        self.write("other.cpp", "one")
        self.commit("other")
        succeeded, printed = self.try_git("merge", "--no-ff", "feature", "-m", "Merge feature")
        self.assertTrue(succeeded, printed)


class PushTest(RepoTest):
    # A fast-forward makes no commit, so the merge's check never sees it.
    def test_main_is_checked_and_a_branch_is_not(self):
        self.git("push", "-q", "origin", "feature")
        self.git("checkout", "-q", "main")
        self.git("merge", "-q", "--ff-only", "feature")
        succeeded, printed = self.try_git("push", "origin", "main")
        self.assertFalse(succeeded)
        self.assertIn("the whole suite hasn't passed on these files", printed)
        self.record()
        self.git("push", "-q", "origin", "main")

    def test_an_agreed_merge_is_pushed(self):
        self.assertTrue(self.merge(AGREED)[0])
        self.git("push", "-q", "origin", "main")

    def test_deleting_a_branch_passes(self):
        self.git("push", "-q", "origin", "feature")
        self.git("push", "-q", "origin", "--delete", "feature")


class RecordTest(RepoTest):
    def test_uncommitted_or_new_files_have_no_clean_tree(self):
        self.assertEqual(recorded_pass.clean_tree(self.root), self.git("rev-parse", "HEAD^{tree}"))
        self.write("new.cpp", "new")
        self.assertIsNone(recorded_pass.clean_tree(self.root))
        (self.root / "new.cpp").unlink()
        self.write("code.cpp", "two")
        self.assertIsNone(recorded_pass.clean_tree(self.root))

    def test_only_the_last_passes_are_kept(self):
        trees = [str(number) for number in range(recorded_pass.MOST_KEPT + 2)]
        for tree in trees:
            recorded_pass.record(self.root, tree)
        self.assertEqual(recorded_pass.passed_trees(self.root), trees[2:])

    # A pass seen again is the newest, not kept twice.
    def test_a_tree_is_kept_once(self):
        for tree in ["a", "b", "a"]:
            recorded_pass.record(self.root, tree)
        self.assertEqual(recorded_pass.passed_trees(self.root), ["b", "a"])


if __name__ == "__main__":
    unittest.main()
