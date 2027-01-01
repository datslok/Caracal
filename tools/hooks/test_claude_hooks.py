"""Tests of tools/hooks/claude_hooks.py, the checks Claude Code runs around Claude's tool calls.

Run from the repo root: python -I tools/hooks/test_claude_hooks.py (docs/architecture/hooks.md)
"""

import concurrent.futures
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
import unittest.mock
from pathlib import Path

HOOKS_FOLDER = Path(__file__).resolve().parent
sys.path.insert(0, str(HOOKS_FOLDER))

import claude_hooks  # noqa: E402
import hook_counts  # noqa: E402

SCRIPT = HOOKS_FOLDER / "claude_hooks.py"
REPO_ROOT = HOOKS_FOLDER.parents[1]

# Checks called inside this process take their project's root from here: a folder of the tests' own, so a refusal's
# mark never lands in the repo's build folder.
TESTS_PROJECT = tempfile.TemporaryDirectory()
os.environ["CLAUDE_PROJECT_DIR"] = TESTS_PROJECT.name


# A refusal's mark left by a check called in this process, taken away so it holds back no later test's step.
def clear_mark():
    (Path(TESTS_PROJECT.name) / claude_hooks.REFUSED_MARK).unlink(missing_ok=True)


# Runs the hook script as Claude Code does: the check's name as argument, the event as JSON on stdin, the project's
# root in CLAUDE_PROJECT_DIR when given.
# A hook run in a project folder of its own, a fresh empty one unless given, so a refusal's mark never reaches the
# repo's own build folder.
def run_hook(check, event, project=None, **variables):
    with tempfile.TemporaryDirectory() as fresh:
        environment = dict(os.environ, CLAUDE_PROJECT_DIR=str(project if project is not None else fresh), **variables)
        return subprocess.run([sys.executable, "-I", str(SCRIPT), check], input=json.dumps(event),
                              capture_output=True, text=True, encoding="utf-8", timeout=60, env=environment)


def run_start(project):
    return run_hook("session-start", {}, project)


class ReadingTheEvent(unittest.TestCase):
    # PowerShell pipes put a byte-order mark before the JSON; a hook that crashed on it would let every call through.
    def test_byte_order_mark_is_skipped(self):
        event = {"tool_name": "Bash", "tool_input": {"command": "ls"}}
        stream = io.BytesIO(b"\xef\xbb\xbf" + json.dumps(event).encode("utf-8"))
        self.assertEqual(claude_hooks.read_event(stream), event)

    # Some events come with nothing on stdin.
    def test_empty_input_is_an_empty_event(self):
        self.assertEqual(claude_hooks.read_event(io.BytesIO(b"")), {})


class Answers(unittest.TestCase):
    # A block exits 2 with the reason on stderr, which Claude Code shows to Claude.
    def test_block_exits_2(self):
        with self.assertRaises(SystemExit) as stop:
            with unittest.mock.patch("sys.stderr", new_callable=io.StringIO) as stderr:
                claude_hooks.block("no")
        self.assertEqual((stop.exception.code, stderr.getvalue()), (2, "no\n"))

    # A question goes to the user through the permission JSON.
    def test_ask_is_a_permission_question(self):
        with unittest.mock.patch("sys.stdout", new_callable=io.StringIO) as stdout:
            claude_hooks.ask("slow")
        decision = json.loads(stdout.getvalue())["hookSpecificOutput"]
        self.assertEqual((decision["hookEventName"], decision["permissionDecision"],
                          decision["permissionDecisionReason"]), ("PreToolUse", "ask", "slow"))

    # A reminder reaches both Claude (additionalContext) and the user (systemMessage).
    def test_remind_reaches_both(self):
        with unittest.mock.patch("sys.stdout", new_callable=io.StringIO) as stdout:
            claude_hooks.remind("docs")
        answer = json.loads(stdout.getvalue())
        self.assertEqual((answer["systemMessage"], answer["hookSpecificOutput"]["additionalContext"]), ("docs", "docs"))


class SplittingCommands(unittest.TestCase):
    # Each program a line runs, by its bare name, after PowerShell's & and bash's VAR=value.
    def test_programs(self):
        line = ('$env:PATH = "C:\\msys64\\ucrt64\\bin;" + $env:PATH; & "build/release/caracal.exe" run fib.car '
                "&& CXX=g++ C:\\msys64\\ucrt64\\bin\\Ninja.EXE -C build/debug | tail")
        self.assertEqual([command.program for command in claude_hooks.commands_run(line)],
                         ["$env:path", "caracal", "ninja", "tail"])

    # A ; or | inside quotes is part of a message, not a break between commands; heredoc bodies run nothing.
    def test_quotes_and_heredocs(self):
        line = "git commit -m \"x; ninja slow | y\"\ncat > a.txt <<'EOF'\nninja slow\nEOF\necho done"
        self.assertEqual([command.program for command in claude_hooks.commands_run(line)], ["git", "cat", "echo"])

    # timeout and nice run another program: the command is that program's, and nice marks it low priority.
    def test_wrappers(self):
        line = ("timeout 600 nice -n 10 cmake --build build/release && timeout 30 build/release/caracal.exe run a.car"
                " && nice -10 ninja")
        commands = claude_hooks.commands_run(line)
        self.assertEqual([command.program for command in commands], ["cmake", "caracal", "ninja"])
        self.assertEqual([command.low_priority for command in commands], [True, False, True])

    # The progress window's starter too, which lowers the priority itself: the command is what stands after its --,
    # however the script's path is written. Any other script keeps its own --.
    def test_the_progress_windows_starter(self):
        for starter in ['python -I tools/run.py --name "All of it" --', "python -I tools\\run.py --",
                        'timeout 600 python -I "C:/x y/tools/run.py" --name Build --',
                        "nice -n 10 python -I tools/run.py --name Build -- nice -n 10"]:
            command = claude_hooks.commands_run(f"{starter} ninja -C build/release -j 4")[0]
            self.assertEqual((command.program, command.low_priority), ("ninja", True), starter)
            self.assertEqual(command.words, ["ninja", "-C", "build/release", "-j", "4"])
        for line in ["python -I tools/docs_check.py -- ninja", "python -I tools/run.py --name ninja",
                     "git diff -- tools/run.py -- ninja"]:
            self.assertNotEqual(claude_hooks.commands_run(line)[0].program, "ninja", line)

    # Quoted text is emptied in the words but kept in the text, where a flag may hide.
    def test_quoted_text(self):
        command = claude_hooks.commands_run('cmake -DCMAKE_CXX_FLAGS="-O2 -DNDEBUG" ..')[0]
        self.assertEqual(command.words, ["cmake", '-DCMAKE_CXX_FLAGS=""', ".."])
        self.assertEqual(command.text, 'cmake -DCMAKE_CXX_FLAGS="-O2 -DNDEBUG" ..')


class ForbiddenFlags(unittest.TestCase):
    # -DNDEBUG removes the asserts the tests rely on; -ffast-math and -Ofast change floating-point results.
    def test_flags_in_builds_are_blocked(self):
        for line in ['cmake --preset release -DCMAKE_CXX_FLAGS="-O2 -DNDEBUG"', "g++ -ffast-math -c a.cpp",
                     "cmake -B build -D CMAKE_CXX_FLAGS=-Ofast", '$env:CXXFLAGS = "-ffast-math"; cmake --preset debug',
                     "CXXFLAGS=-ffast-math ninja -C build/debug", "clang++ -D NDEBUG x.cpp"]:
            self.assertIsNotNone(claude_hooks.forbidden_flags(line), line)

    # The reason names Caracal's rule: tests first (rule 3).
    def test_reason_names_the_rule(self):
        self.assertIn("rule 3", claude_hooks.forbidden_flags("g++ -ffast-math -c a.cpp"))

    # Searching for the flags, or writing about them, is not building with them.
    def test_mentions_pass(self):
        for line in ['grep -n -E "NDEBUG|fast-math" CMakePresets.json', "ninja -C build/release",
                     'git commit -m "never -ffast-math; cmake stays clean"', 'git log --grep "-DNDEBUG"']:
            self.assertIsNone(claude_hooks.forbidden_flags(line), line)

    # Build files: a flag in their text is blocked, in a CMake comment it is not; other files may name the flags.
    def test_build_files(self):
        self.assertIsNotNone(claude_hooks.forbidden_flags_in_build_file(
            "E:/r/CMakePresets.json", '"CMAKE_CXX_FLAGS_RELEASE": "-O2 -DNDEBUG"'))
        self.assertIsNotNone(claude_hooks.forbidden_flags_in_build_file(
            "E:/r/src/lexer/CMakeLists.txt", "target_compile_options(lexer PRIVATE -ffast-math)\n"))
        self.assertIsNotNone(claude_hooks.forbidden_flags_in_build_file("E:/r/cmake/flags.cmake", "-Ofast\n"))
        self.assertIsNone(claude_hooks.forbidden_flags_in_build_file(
            "E:/r/CMakeLists.txt", "# Never -DNDEBUG or -ffast-math (they break the tests).\n"))
        self.assertIsNone(claude_hooks.forbidden_flags_in_build_file("E:/r/docs/a.md", "Never -ffast-math.\n"))

    # A Python script starting a program by a relative path is blocked; a full path or the shared helper passes.
    def test_relative_program_in_script(self):
        starts = "import subprocess\n"
        for line in ['subprocess.run(["build/debug/tests.exe", "--filter", "x"])',
                     "subprocess.run(['./build/release/caracal.exe', 'run'])",
                     'TESTS = "build/debug/tests.exe"', 'subprocess.Popen(["build/debug/caracal"])']:
            self.assertIsNotNone(claude_hooks.relative_program_in_script("C:/s/try.py", starts + line), line)
        for line in ['subprocess.run([os.path.abspath("build/debug/tests.exe")])',
                     'subprocess.run([str(Path("build/debug/tests.exe").resolve())])',
                     'subprocess.run(["E:/Code/r/build/debug/tests.exe"])', 'print("build/debug/tests.exe")']:
            self.assertIsNone(claude_hooks.relative_program_in_script("C:/s/try.py", starts + line), line)
        self.assertIsNone(claude_hooks.relative_program_in_script("C:/s/try.py", 'print("build/debug/tests.exe")'))
        self.assertIsNone(claude_hooks.relative_program_in_script(
            "C:/s/notes.md", starts + 'subprocess.run(["build/debug/tests.exe"])'))


class SlowRuns(unittest.TestCase):
    # Nothing is slow yet: the list starts empty, and with it nothing asks.
    def test_empty_list_asks_nothing(self):
        self.assertEqual(claude_hooks.SLOW_TARGETS, ())
        for line in ["ninja -C build/release", "ninja -C build/release test", "cmake --build build --target all"]:
            self.assertIsNone(claude_hooks.slow_run(line), line)

    # A listed target asks the user first, however it is built.
    def test_listed_targets_ask(self):
        with unittest.mock.patch.object(claude_hooks, "SLOW_TARGETS", ("bench",)):
            for line in ["ninja -C build/release bench", "cmake --build build/release --target bench",
                         '$env:PATH = "C:\\msys64\\ucrt64\\bin;" + $env:PATH; ninja -C build/release bench']:
                self.assertIsNotNone(claude_hooks.slow_run(line), line)

    # The routine builds, and text that only names a slow target, pass.
    def test_routine_passes(self):
        with unittest.mock.patch.object(claude_hooks, "SLOW_TARGETS", ("bench",)):
            for line in ["ninja -C build/release", 'git commit -m "ninja bench later"', "grep -rn bench docs",
                         "ninja -C build/bench-notes"]:
                self.assertIsNone(claude_hooks.slow_run(line), line)


class LowPriority(unittest.TestCase):
    # caracal runs below normal priority, so the user's calls and games keep the CPU (the user's rule).
    def test_low_priority_runs_pass(self):
        for line in ["nice -n 10 build/release/caracal.exe run a.car", "timeout 30 nice -10 caracal build a.car",
                     "python -I tools/run.py --name Run -- build/release/caracal.exe run a.car"]:
            self.assertIsNone(claude_hooks.normal_priority_run(line), line)

    # The same at normal priority is blocked, however it is named or wrapped, and the reason says how to run it.
    def test_normal_priority_runs_are_blocked(self):
        for line in ["build/release/caracal.exe run a.car", "timeout 30 caracal build a.car",
                     '& "build/release/caracal.exe" run a.car --set runName=claude']:
            self.assertIn("nice -n 10", claude_hooks.normal_priority_run(line) or "", line)

    def test_other_commands_pass(self):
        for line in ["git status", "grep -rn caracal.exe docs", 'git commit -m "caracal run"']:
            self.assertIsNone(claude_hooks.normal_priority_run(line), line)


# The commands check: every heavy run shows in the progress window (the user's wish, Dec 22 2026).
class OutsideTheWindow(unittest.TestCase):
    STARTER = 'python -I tools/run.py --name "x y" --'
    HEAVY = ["ninja -C build/release -j 4", "cmake --build build/release", "g++ -c a.cpp",
             "build/release/tests.exe npacking", "build/release/compile_speed.exe", "build/release/front_speed.exe",
             "build/release/every_f32.exe", "python -I tools/plant.py p.txt", "python -I tools/update_messages.py",
             "python -I tools/random_programs.py --count 300", "python -I -X utf8 tools/run_checks.py",
             "python -I tools/blind_reader.py run lists abc"]

    def test_runs_in_the_window_pass(self):
        for command in self.HEAVY:
            for line in [f"{self.STARTER} {command}", f"timeout 600 {self.STARTER} {command}",
                         f"{self.STARTER} nice -n 10 {command}", f"cd x && {self.STARTER} {command} > build/o.txt"]:
                self.assertIsNone(claude_hooks.outside_the_window(line), line)

    # nice alone isn't enough: the user sees nothing of such a run.
    def test_runs_outside_it_are_blocked(self):
        for command in self.HEAVY:
            for line in [command, f"nice -n 10 {command}", f"timeout 600 nice -n 10 {command}",
                         f"git status && {command}"]:
                self.assertIsNotNone(claude_hooks.outside_the_window(line), line)

    # One run in the window doesn't let the next pass.
    def test_each_run_of_a_line_is_looked_at(self):
        line = f"{self.STARTER} ninja -C build/release && build/release/tests.exe look"
        self.assertIn("-- build/release/tests.exe look", claude_hooks.outside_the_window(line))

    def test_the_starter_without_its_window_is_blocked(self):
        line = "python -I tools/run.py --no-window --name Build -- ninja -C build/release"
        self.assertIn("-- ninja -C build/release", claude_hooks.outside_the_window(line))

    # However a script's path is written.
    def test_quoted_and_backslashed_scripts_are_seen(self):
        for line in ['python -I "tools/plant.py" p.txt', "python -I tools\\plant.py p.txt",
                     'python "C:/x y/tools/plant.py" p.txt', "cd tools && python plant.py p.txt"]:
            self.assertIsNotNone(claude_hooks.outside_the_window(line), line)

    # A tool's quick test isn't the tool, nor is a file only named; the suite opens the window itself.
    def test_other_commands_pass(self):
        for line in ["git status", "grep -rn tests.exe docs", 'git commit -m "cmake --build"',
                     "python tools/docs_check.py", "ls build/release/*.exe", "python -I -B tools/test_plant.py",
                     "python -I tools/test_random_programs.py", "python -I tools/personal_check.py tools/plant.py",
                     "powershell -File tools/visible_tests.ps1", "python -I tools/suite.py",
                     "nice -n 10 build/release/caracal.exe run a.car"]:
            self.assertIsNone(claude_hooks.outside_the_window(line), line)

    # The reason is a line to send as it stands: timeout and nice left out, as Windows has a timeout of its own.
    def test_the_reason_says_how(self):
        for line, wanted in [
                ("nice -n 10 ninja -C build/debug", '--name "Build" -- ninja -C build/debug\''),
                ('timeout 60 nice -n 10 build/debug/tests.exe "a b"',
                 '--name "Tests" -- build/debug/tests.exe "a b"\''),
                ("python -I tools/plant.py p.txt", '--name "Planted bugs" -- python -I tools/plant.py p.txt\''),
                ("python -I tools/random_programs.py", '--name "Random programs" -- python'),
                ("python -I tools/update_messages.py", '--name "Messages" -- python'),
                ("python -I tools/run_checks.py", '--name "Checks" -- python'),
                ("python -I tools/blind_reader.py run lists abc", '--name "Blind reader" -- python'),
                ("build/release/compile_speed.exe", '--name "compile_speed" -- build')]:
            self.assertIn(f"python -I tools/run.py {wanted}", claude_hooks.outside_the_window(line), line)

    def test_the_commands_check_blocks_it(self):
        result = run_hook("commands", {"tool_input": {"command": "nice -n 10 build/release/tests.exe look"}})
        self.assertEqual(result.returncode, 2)
        self.assertIn("progress window", result.stderr)


class SuiteOutput(unittest.TestCase):
    # A pipe after the suite hides its exit code, and often its one failure line, however the suite is started.
    def test_a_piped_suite_is_blocked(self):
        for line in ["powershell -File tools/visible_tests.ps1 | tail -12",
                     "git status && powershell -File tools/visible_tests.ps1 2>&1 | grep tests",
                     "(powershell -File tools/visible_tests.ps1) | head",
                     '& "tools/visible_tests.ps1" | Select-Object -Last 5',
                     'powershell -File "tools/visible_tests.ps1" | tail -3', "python -I tools/suite.py | tail"]:
            self.assertIsNotNone(claude_hooks.piped_suite(line), line)

    # The whole output in a file, then searched; and commands that only read or name the script.
    def test_other_commands_pass(self):
        for line in ["powershell -File tools/visible_tests.ps1",
                     "powershell -File tools/visible_tests.ps1 > build/suite.txt; grep FAILED build/suite.txt | head",
                     "powershell -File tools/visible_tests.ps1 || echo failed",
                     "cat tools/visible_tests.ps1 | head -30", "grep -n x tools/visible_tests.ps1 | head",
                     'git commit -m "powershell -File tools/visible_tests.ps1 | tail"']:
            self.assertIsNone(claude_hooks.piped_suite(line), line)

    # Blocked through the commands check, the reason saying how to run it.
    def test_the_commands_check_blocks_it(self):
        command = "powershell -File tools/visible_tests.ps1 | tail -12"
        result = run_hook("commands", {"tool_name": "Bash", "tool_input": {"command": command}})
        self.assertEqual(result.returncode, 2)
        self.assertIn("> build/suite.txt", result.stderr)


class MainBranch(unittest.TestCase):
    # Every commit straight onto main skips the branch flow, docs-only ones too (CLAUDE.md rule 6).
    def test_commit_on_main_is_blocked(self):
        for line in ['git commit -m "x"', "git add -A && git commit -q -F msg.txt", "git -C E:/Code/Caracal commit",
                     'git -c user.name=x commit -m "y"']:
            self.assertIsNotNone(claude_hooks.main_branch_problem(line, "main", False), line)

    # The reasons name Caracal's rule: branches (rule 6).
    def test_reasons_name_the_rule(self):
        self.assertIn("rule 6", claude_hooks.main_branch_problem('git commit -m "x"', "main", False))
        self.assertIn("rule 6", claude_hooks.main_branch_problem("git merge lexer", "main", False))

    # Finishing a merge (after resolving conflicts) commits on main legitimately.
    def test_commit_finishing_a_merge_passes(self):
        self.assertIsNone(claude_hooks.main_branch_problem("git commit --no-edit", "main", True))

    # Feature branches commit freely; commands that only mention a commit pass.
    def test_other_commands_pass(self):
        self.assertIsNone(claude_hooks.main_branch_problem('git commit -m "x"', "claude-hooks", False))
        self.assertIsNone(claude_hooks.main_branch_problem('git log --grep "commit"', "main", False))
        self.assertIsNone(claude_hooks.main_branch_problem("git show HEAD:commit.txt", "main", False))

    # Merges into main keep the branch visible in history; stopping a merge is not a merge.
    def test_merges(self):
        self.assertIsNotNone(claude_hooks.main_branch_problem("git merge claude-hooks", "main", False))
        self.assertIsNotNone(claude_hooks.main_branch_problem("git merge --ff-only claude-hooks", "main", False))
        self.assertIsNone(claude_hooks.main_branch_problem("git merge --no-ff claude-hooks -F m.txt", "main", False))
        self.assertIsNone(claude_hooks.main_branch_problem("git merge --abort", "main", True))
        self.assertIsNone(claude_hooks.main_branch_problem("git merge main", "claude-hooks", False))

    # A branch made earlier in the same command, joined by && so the commit runs only if it was made, is the
    # commit's branch (docs/MISTAKES_FIXED.md).
    def test_branch_made_in_the_same_command(self):
        for line in ["git checkout -b x && git add -A && git commit -m y", "git switch -c x && git commit",
                     "git switch --create x && git commit", "git checkout -B x && git commit"]:
            self.assertEqual(claude_hooks.commit_branch(line, "main"), "x", line)
            self.assertIsNone(claude_hooks.main_branch_problem(line, "main", False), line)

    # Joined by anything but &&, the commit runs on main even when making the branch failed.
    def test_branch_made_without_and_is_main(self):
        for line in ["git switch -c x; git commit", "git switch -c x\ngit commit", "git switch -c x || git commit",
                     "git switch -c x && git add -A; git commit", "git commit && git switch -c x"]:
            self.assertEqual(claude_hooks.commit_branch(line, "main"), "main", line)
            self.assertIsNotNone(claude_hooks.main_branch_problem(line, "main", False), line)

    # The refusal says how to make the branch so the commit sees it.
    def test_refusal_says_how(self):
        self.assertIn("&&", claude_hooks.main_branch_problem("git switch -c x; git commit", "main", False))

    # Switching to an existing branch, or naming a file, is not making one.
    def test_other_checkouts_change_nothing(self):
        self.assertEqual(claude_hooks.commit_branch("git checkout a.txt && git commit", "main"), "main")
        self.assertEqual(claude_hooks.commit_branch("git commit", "feature"), "feature")


class UntidiedRoadmap(unittest.TestCase):
    TIDY = "## Now\n\n- **Phase:** 5: Errors\n- **Next:** `try`\n\n## Phase 5: Errors\n\n- [ ] `try`"
    FINISHED = TIDY + "\n- [x] Built: `errors`"

    # The refusal of a line run on a branch, main unless told, each branch's roadmap given by its name.
    def problem(self, line, branch="main", **roadmaps):
        return claude_hooks.unmoved_steps_problem(line, branch, lambda name: roadmaps.get(name, ""))

    # Finished steps left in the roadmap of the branch merged, however the merge is written.
    def test_a_branch_with_finished_steps_left_is_refused(self):
        for line in ["git merge --no-ff lexer", 'git merge --no-ff lexer -m "Merge lexer: words"',
                     'git merge --no-ff -m "Merge lexer" lexer', "git merge --no-ff -F m.txt lexer",
                     'git merge --no-ff -qm "Merge lexer" lexer', "git status && git merge --no-ff lexer"]:
            self.assertIsNotNone(self.problem(line, lexer=self.FINISHED), line)

    # The refusal names the branch, what is wrong and the script that puts it right.
    def test_refusal_says_what_to_do(self):
        problem = self.problem("git merge --no-ff lexer", lexer=self.FINISHED)
        for words in ["lexer", "Built: `errors`", "tools/roadmap.py"]:
            self.assertIn(words, problem)

    def test_now_out_of_date_is_refused(self):
        self.assertIn('"Now"', self.problem("git merge --no-ff lexer", lexer=self.TIDY.replace("**Next:** `try`", "**Next:** x")))

    def test_a_tidy_roadmap_passes(self):
        self.assertIsNone(self.problem('git merge --no-ff lexer -m "x"', lexer=self.TIDY))

    # A message's file isn't the branch, and a branch git can't find is git's to refuse.
    def test_only_the_branch_is_read(self):
        self.assertIsNone(self.problem("git merge --no-ff lexer -F notes", lexer=self.TIDY, notes=self.FINISHED))
        self.assertIsNone(self.problem("git merge --no-ff gone"))

    # Steps are finished on a branch before they are moved, so only main is kept tidy; a merge begun is let end.
    def test_other_commands_pass(self):
        self.assertIsNone(self.problem("git merge main", branch="lexer", main=self.FINISHED))
        for line in ["git merge --abort", "git merge --continue", "git log lexer", "git push origin lexer"]:
            self.assertIsNone(self.problem(line, lexer=self.FINISHED), line)

    # The commands check reads the branch's own roadmap from git, not the files checked out.
    def test_the_commands_check_asks(self):
        self.addCleanup(clear_mark)
        clear_mark()
        answers = {("rev-parse", "--abbrev-ref", "HEAD"): "main", ("show", "lexer:ROADMAP.md"): self.FINISHED}
        with unittest.mock.patch.object(claude_hooks, "changed_paths", return_value=[]), \
                unittest.mock.patch.object(claude_hooks, "git", side_effect=lambda *words: answers.get(words, "")), \
                unittest.mock.patch("sys.stderr", new_callable=io.StringIO) as stderr, \
                self.assertRaises(SystemExit):
            claude_hooks.check_commands({"tool_input": {"command": "git merge --no-ff lexer"}})
        self.assertIn("Built: `errors`", stderr.getvalue())


class UncommittedFiles(unittest.TestCase):
    # A merge or push sent beside a commit that failed ran without it, leaving main on GitHub with tests but not their
    # code (docs/MISTAKES_FIXED.md).
    def test_merge_or_push_over_changes_is_blocked(self):
        for line in ["git merge --no-ff x -m y", "git push origin main", "git -C E:/r push", "git push",
                     "git checkout -q main && git merge --no-ff x"]:
            self.assertIsNotNone(claude_hooks.uncommitted_problem(line, ["src/a.cpp"]), line)

    # The refusal names the files.
    def test_refusal_names_the_files(self):
        self.assertIn("src/a.cpp", claude_hooks.uncommitted_problem("git push", ["src/a.cpp"]))

    # With everything committed, both pass.
    def test_nothing_uncommitted_passes(self):
        self.assertIsNone(claude_hooks.uncommitted_problem("git merge --no-ff x && git push", []))

    # A commit joined by && stops the line if it fails, so what follows is safe.
    def test_after_a_commit_joined_by_and_passes(self):
        for line in ["git add -A && git commit -m x && git push", "git commit -qam x && git log -1 && git push"]:
            self.assertIsNone(claude_hooks.uncommitted_problem(line, ["a.md"]), line)

    # Joined otherwise, or coming after, the commit proves nothing.
    def test_after_a_commit_joined_otherwise_is_blocked(self):
        for line in ["git commit -am x; git push", "git commit -am x\ngit push", "git commit -am x || git push",
                     "git commit -am x && ls; git push", "git push && git commit -am x"]:
            self.assertIsNotNone(claude_hooks.uncommitted_problem(line, ["a.md"]), line)

    # Stopping or finishing a merge, deleting a branch on GitHub, and other commands bring nothing unfinished.
    def test_harmless_commands_pass(self):
        for line in ["git merge --abort", "git merge --continue", "git push origin --delete x", "git push -d origin x",
                     "git status", "git commit -m 'merge and push'", "git log --merges", "git stash push -- src"]:
            self.assertIsNone(claude_hooks.uncommitted_problem(line, ["a.md"]), line)

    # The commands check asks it of the files changed now, for a push alone too.
    def test_the_commands_check_asks(self):
        for line in ["git push origin main", "git merge x"]:
            self.addCleanup(clear_mark)
            clear_mark()
            with unittest.mock.patch.object(claude_hooks, "changed_paths", return_value=["a.md"]), \
                    unittest.mock.patch.object(claude_hooks, "git", return_value="feature"), \
                    unittest.mock.patch("sys.stderr", new_callable=io.StringIO) as stderr, \
                    self.assertRaises(SystemExit):
                claude_hooks.check_commands({"tool_input": {"command": line}})
            self.assertIn("a.md", stderr.getvalue())


class Heredocs(unittest.TestCase):
    # The Bash tool turns \n in a heredoc's body into a real line break, breaking escapes (docs/MISTAKES_FIXED.md).
    def test_backslash_in_a_body_is_blocked(self):
        for line in ["python - <<'EOF'\nprint('a\\nb')\nEOF", 'cat > a.cpp <<EOF\nx = "\\t";\nEOF\nls']:
            self.assertIsNotNone(claude_hooks.heredoc_backslash(line), line)

    # The refusal names what to do instead.
    def test_refusal_says_how(self):
        self.assertIn("Write", claude_hooks.heredoc_backslash("python - <<'EOF'\n'\\n'\nEOF"))

    # Bodies without a backslash, and backslashes outside a body, pass.
    def test_others_pass(self):
        for line in ["cat > a.txt <<'EOF'\nplain\nEOF", "ls C:\\x", "git commit -F msg.txt"]:
            self.assertIsNone(claude_hooks.heredoc_backslash(line), line)


class SedInPlace(unittest.TestCase):
    # sed changes nothing in silence when its text isn't found; Edit refuses (docs/MISTAKES_FIXED.md, count 9).
    def test_in_place_on_the_repos_files_is_blocked(self):
        root = str(claude_hooks.project_root()).replace("\\", "/")
        for line in ["sed -i 's/a/b/' src/x.cpp", "nice -n 10 sed -Ei 's/a|b/c/' ROADMAP.md && git commit -m x",
                     "sed -i.bak -e 's/a/b/' tools/x.py", "sed --in-place 's/a/b/' docs/a.md",
                     f"sed -i 's/a/b/' {root}/src/x.cpp", "sed -ni '3p' build/x.txt",
                     "sed -i 's/a/b/' D:/scratch/a.txt src/x.cpp"]:
            self.assertIsNotNone(claude_hooks.sed_in_place(line), line)

    # The refusal names what to do instead.
    def test_refusal_says_how(self):
        self.assertIn("Edit", claude_hooks.sed_in_place("sed -i 's/a/b/' src/x.cpp"))

    # sed that only reads passes, and so does an edit of a file outside the repo, the scratchpad's.
    def test_others_pass(self):
        for line in ["sed -n '1,20p' src/x.cpp", "sed 's/a/b/' src/x.cpp > D:/scratch/y.cpp",
                     "sed -i 's/a/b/' D:/scratch/a.txt", "grep -i x src/x.cpp", "git commit -m 'sed -i x'"]:
            self.assertIsNone(claude_hooks.sed_in_place(line), line)


class SleepInALoop(unittest.TestCase):
    # A loop asking again and again whether a run is done, 9 minutes past its end (docs/MISTAKES_FIXED.md).
    def test_sleep_in_a_loop_is_blocked(self):
        for line in ["for n in 1 2 3; do sleep 50; tail -1 x | grep -q Entering || break; done; tail -5 x",
                     "until grep -q done x; do sleep 5; done", "while true\ndo\n    ls\n    sleep 5\ndone",
                     "while sleep 5; do ls; done", "for a in 1 2; do for b in 1; do ls; done; sleep 1; done",
                     "while ! test -f x; do if true; then sleep 2; fi; done",
                     "while (-not (Test-Path x)) { Start-Sleep 5 }", "do { Start-Sleep -Seconds 5 } while ($true)",
                     "foreach ($n in 1..9) { ls; if ($n) { ls }; sleep 5 }",
                     "1..9 | ForEach-Object { Start-Sleep 5 }", "1..9 | % { Start-Sleep 5 }"]:
            self.assertIsNotNone(claude_hooks.sleep_in_loop(line), line)

    # The refusal names what to do instead.
    def test_refusal_says_how(self):
        self.assertIn("background", claude_hooks.sleep_in_loop("until ls x; do sleep 5; done"))

    # A sleep alone, before or after a loop, a loop without one, and the word in a name, a message or a script.
    def test_others_pass(self):
        for line in ["sleep 7", "sleep 60; tail -3 x", "for f in *.car; do ls $f; done; sleep 2",
                     "sleep 2; while read x; do echo $x; done < y", "for f in sleep wake; do echo $f; done",
                     "for f in *; do grep sleep $f; done", "git commit -m 'while x; do sleep 5; done'",
                     "cat > a.sh <<'EOF'\nwhile true; do sleep 5; done\nEOF",
                     "foreach ($n in 1..9) { ls }; Start-Sleep 5", "do { ls } while ($false); Start-Sleep 5",
                     "while ($a) { ls }\nStart-Sleep 5"]:
            self.assertIsNone(claude_hooks.sleep_in_loop(line), line)


class DiscardingCommands(unittest.TestCase):
    # A command that throws work away, slipped into a chain (docs/MISTAKES_FIXED.md): it must run alone.
    def test_discarding_in_a_chain_is_blocked(self):
        for line in ["cd x && git checkout -- src/a.cpp", "nice ninja; git checkout -- .",
                     "git stash -q && git stash pop -q", "make && git restore src/a.cpp", "ls || git reset --hard", "git clean -fd && ls",
                     "nice -n 10 ninja -C build && git checkout -- 2>/dev/null; ls"]:
            self.assertIsNotNone(claude_hooks.discarding_in_chain(line), line)

    # The refusal says to run it alone.
    def test_refusal_says_alone(self):
        self.assertIn("alone", claude_hooks.discarding_in_chain("ls && git restore a.cpp"))

    # Alone it passes, as do a branch switch, a soft reset, and the words inside a message.
    def test_alone_or_harmless_passes(self):
        for line in ["git checkout -- src/a.cpp", "git stash", "git restore a.cpp",
                     "git checkout -q main && git merge x", "git commit -qm 'undo with git checkout -- x' && git log", "git status && git diff",
                     "git reset HEAD~1 && git status", "git status && git stash list", "ls; git stash show -p"]:
            self.assertIsNone(claude_hooks.discarding_in_chain(line), line)


class SkippedGitHooks(unittest.TestCase):
    # Git's hooks check for personal details, and that the suite passed on what a merge brings.
    def test_skipping_them_is_blocked(self):
        for line in ["git commit --no-verify -m x", "git commit -n -m x", "git commit -qnm x",
                     "git merge --no-ff --no-verify x", "git status && git push --no-verify origin main",
                     "git -c core.hooksPath=none commit -m x", "git -c core.hookspath= merge --no-ff x"]:
            self.assertIsNotNone(claude_hooks.skipped_git_hooks(line), line)

    # A merge's -n leaves out its summary and a push's only tries; a message may hold the words.
    def test_the_rest_passes(self):
        for line in ["git merge -n --no-ff x", "git push -n origin main", "git commit -m 'about --no-verify'",
                     "git commit -m -n", "git config core.hooksPath tools/githooks", "git log -n 3",
                     "git -c user.name=x commit -m y", "grep -rn -e --no-verify docs"]:
            self.assertIsNone(claude_hooks.skipped_git_hooks(line), line)

    def test_the_commands_check_blocks_it(self):
        with unittest.mock.patch("sys.stderr", new_callable=io.StringIO) as stderr:
            with self.assertRaises(SystemExit) as ended:
                claude_hooks.check_commands({"tool_input": {"command": "git push --no-verify origin main"}})
        self.assertEqual(ended.exception.code, 2)
        self.assertIn("skips git's hooks", stderr.getvalue())


class Backups(unittest.TestCase):
    # A copy made into /tmp or above the repo outlives the session's scratchpad (docs/MISTAKES_FIXED.md).
    def test_copy_into_tmp_or_above_the_repo_is_blocked(self):
        for line in ["cp src/a.cpp /tmp/a.bak", "cp a.cpp ../a.cpp.bak", "Copy-Item src/a.cpp /tmp/a.bak",
                     "cd x && cp -r src /tmp/", "cp a.cpp ..", "copy a.cpp C:/tmp/a.bak"]:
            self.assertIsNotNone(claude_hooks.backup_outside(line), line)

    # A write by redirect, tee or PowerShell's file commands is the same slip (docs/MISTAKES_FIXED.md, count 4).
    def test_writes_into_tmp_or_above_the_repo_are_blocked(self):
        for line in ["printf x > ../row.tmp", "echo x >> /tmp/log", "make 2> /tmp/err", "echo x >../a",
                     "cmd | tee ../out.txt", "cmd | tee -a /tmp/out", "echo x | Out-File C:/tmp/a.txt",
                     "Set-Content -Path ../a.txt -Value x", "Add-Content ../a.txt x"]:
            self.assertIsNotNone(claude_hooks.backup_outside(line), line)

    def test_writes_inside_the_repo_or_discarded_pass(self):
        for line in ["cmd > build/suite.txt 2>&1", "cmd > /dev/null", "cmd 2>$null", "echo x | tee build/a.txt",
                     "git commit -m 'printf x > ../a'", "cat ../README.md", "Set-Content -Path build/a.txt -Value x"]:
            self.assertIsNone(claude_hooks.backup_outside(line), line)

    # The refusal names where backups go.
    def test_refusal_says_where(self):
        self.assertIn("scratchpad", claude_hooks.backup_outside("cp a /tmp/a"))

    # Copying back from there, inside the repo, or into the scratchpad passes; so does /tmp named in a message.
    def test_others_pass(self):
        for line in ["cp /tmp/a.bak src/a.cpp", "cp a b", "cp a.cpp D:/temp/claude/s/1/scratchpad/a",
                     "git commit -m 'cp a /tmp/b'", "ls /tmp"]:
            self.assertIsNone(claude_hooks.backup_outside(line), line)


class TestsAfterABuild(unittest.TestCase):
    # A failed build left the old tests.exe to run and pass, so a broken plant looked uncaught (docs/MISTAKES_FIXED.md).
    def test_tests_after_a_build_not_joined_by_and_are_blocked(self):
        for line in ["nice -n 10 cmake --build build/debug; nice -n 10 build/debug/tests.exe struct",
                     "nice -n 10 cmake --build build/debug | tail -3 && nice -n 10 build/debug/tests.exe x",
                     "nice -n 10 ninja -C build/debug || echo failed; nice -n 10 build/debug/tests.exe x",
                     "nice -n 10 cmake --build build/debug && echo built; nice -n 10 build/debug/caracal run a.car",
                     "nice -n 10 cmake --build build/debug\nnice -n 10 build/debug/tests.exe x",
                     "python -I tools/run.py -- ninja -C build/debug; nice -n 10 build/debug/tests.exe x"]:
            self.assertIsNotNone(claude_hooks.tests_after_failed_build(line), line)

    def test_joined_by_and_guarded_or_without_a_build_pass(self):
        for line in ["nice -n 10 cmake --build build/debug && nice -n 10 build/debug/tests.exe struct",
                     "cd x && nice -n 10 cmake --build build/debug && echo ok && nice -n 10 build/debug/tests.exe x",
                     "cmake --build build/debug; if ($LASTEXITCODE -eq 0) { build/debug/tests.exe struct }",
                     "nice -n 10 build/debug/tests.exe x; nice -n 10 build/debug/tests.exe y",
                     "nice -n 10 build/debug/tests.exe x; nice -n 10 cmake --build build/debug",
                     # A pipe after a test, not after the build, leaves the build's && in force.
                     "nice -n 10 cmake --build b && nice -n 10 b/tests.exe x | tail -3 && nice -n 10 b/tests.exe y",
                     "git commit -m 'cmake --build b; tests.exe'"]:
            self.assertIsNone(claude_hooks.tests_after_failed_build(line), line)


class TestsFirst(unittest.TestCase):
    # Rule 3: a branch's tests are committed before its code (docs/MISTAKES_FIXED.md, count 5).
    def test_code_on_a_branch_without_tests_yet_is_blocked(self):
        for changed in [["src/check/check.cpp"], ["tools/docs_check.py", "ROADMAP.md"],
                        ["src/x.cpp", "tests/x_test.cpp"], ["tools/hooks/claude_hooks.py", "tests/CMakeLists.txt"]]:
            self.assertIsNotNone(claude_hooks.tests_first_problem(changed, "lexer", False, [], "git commit -m x"),
                                 changed)

    def test_code_after_a_commit_of_tests_passes(self):
        for earlier in [["tests/lexer_test.cpp"], ["tests/messages/lexer.txt"], ["tools/test_docs_check.py"],
                        ["tools/hooks/test_claude_hooks.py", "ROADMAP.md"]]:
            self.assertIsNone(claude_hooks.tests_first_problem(["src/x.cpp"], "lexer", False, earlier, "git commit"),
                              earlier)

    # A build file is not a test: adding a test file to CMake comes with the test.
    def test_an_earlier_build_file_alone_is_not_tests(self):
        self.assertIsNotNone(claude_hooks.tests_first_problem(["src/x.cpp"], "lexer", False, ["tests/CMakeLists.txt"],
                                                              "git commit -m x"))

    def test_tests_docs_and_build_files_alone_pass(self):
        for changed in [["tests/x_test.cpp"], ["tools/test_plant.py"], ["docs/BUILDLOG.md", "ROADMAP.md"],
                        ["CMakeLists.txt"]]:
            self.assertIsNone(claude_hooks.tests_first_problem(changed, "lexer", False, [], "git commit -m x"), changed)

    def test_merges_and_main_pass(self):
        self.assertIsNone(claude_hooks.tests_first_problem(["src/x.cpp"], "lexer", True, [], "git commit"))
        self.assertIsNone(claude_hooks.tests_first_problem(["src/x.cpp"], "main", False, [], "git commit"))

    # A change no test can see (a rename, a comment) says so in its message, with the reason.
    def test_no_new_tests_in_the_message_passes(self):
        line = "git commit -m 'Rename tokenStart. No new tests: a rename only'"
        self.assertIsNone(claude_hooks.tests_first_problem(["src/x.cpp"], "lexer", False, [], line))


class RoadmapLine(unittest.TestCase):
    # Each step's commit ticks or rewrites its roadmap line (CLAUDE.md, Docs): code changed without it is blocked.
    def test_code_without_the_roadmap_is_blocked(self):
        for changed in [["tools/docs_check.py"], ["src/lexer/lexer.h", "docs/BUILDLOG.md"],
                        ["tests/CMakeLists.txt"], ["CMakeLists.txt"]]:
            self.assertIsNotNone(claude_hooks.roadmap_problem(changed, "lexer", False), changed)

    def test_code_with_the_roadmap_passes(self):
        self.assertIsNone(claude_hooks.roadmap_problem(["tools/x.py", "ROADMAP.md"], "lexer", False))

    # Research and docs alone are not a step's code.
    def test_docs_alone_pass(self):
        self.assertIsNone(claude_hooks.roadmap_problem(["docs/research/LANGUAGE_PLAN.md"], "lexer", False))

    # A merge commit brings others' commits, each of which passed; main has its own check (MainBranch).
    def test_merges_and_main_pass(self):
        self.assertIsNone(claude_hooks.roadmap_problem(["tools/x.py"], "lexer", True))
        self.assertIsNone(claude_hooks.roadmap_problem(["tools/x.py"], "main", False))



class VanishedFacts(unittest.TestCase):
    # A doc's facts: backticked names, link targets, numbers with a decimal, two digits or a unit (with it); not bare
    # one-digit counts, and a number inside backticks only as the name it is part of.
    def test_facts(self):
        text = ("Budgets of 8 KB and 120 characters (`LONGEST_ROADMAP_STEP`, `--port 47620`), timers at 1 s, 3 tabs, "
                "0.5 of a frame, [the plan](docs/research/LANGUAGE_PLAN.md), https://example.com/a, 16 ms.")
        self.assertEqual(claude_hooks.doc_facts(text),
                         ["`LONGEST_ROADMAP_STEP`", "`--port 47620`", "docs/research/LANGUAGE_PLAN.md",
                          "https://example.com/a", "8 KB", "120", "1 s", "0.5", "16 ms"])

    # A fact moved to another doc, or kept reworded around it, is kept; one gone from every doc is named, by the doc
    # it was in. A doc deleted whole loses what no other doc holds.
    def test_vanished(self):
        old = {"docs/architecture/a.md": "Cut at `tokenStart` 0.1, 400 px before, 48 B.",
               "docs/architecture/gone.md": "Only here: 17 ms."}
        new = {"docs/architecture/a.md": "Cut at 0.1 (`tokenStart`).", "README.md": "It was 400 px."}
        self.assertEqual(claude_hooks.vanished_facts(old, new),
                         [("docs/architecture/a.md", "48 B"), ("docs/architecture/gone.md", "17 ms")])
        self.assertEqual(claude_hooks.vanished_facts(old, {**new, "docs/architecture/c.md": "48 B, 17 ms"}), [])

    # A current doc's fact is kept only by a current doc, while the roadmap's, build log's and research's facts may
    # move anywhere.
    def test_records_keep_only_records(self):
        old = {"docs/architecture/a.md": "Records are 48 B.", "docs/BUILDLOG.md": "Measured 17 ms.",
               "docs/research/X.md": "Zig uses 64 KB."}
        new = {"docs/architecture/a.md": "Records.", "docs/BUILDLOG.md": "Records went to 48 B.",
               "ROADMAP.md": "17 ms", "docs/architecture/b.md": "64 KB"}
        self.assertEqual(claude_hooks.vanished_facts(old, new), [("docs/architecture/a.md", "48 B")])

    # The reminder names each vanished fact up to a limit, and none when nothing vanished.
    def test_reminder(self):
        self.assertIsNone(claude_hooks.vanished_reminder([]))
        self.assertIn("docs/a.md: 48 B", claude_hooks.vanished_reminder([("docs/a.md", "48 B")]))
        many = claude_hooks.vanished_reminder([("docs/a.md", f"{n} ms") for n in range(10, 50)])
        self.assertIn("(and 10 more)", many)
        self.assertNotIn("45 ms", many)


class DocsReminder(unittest.TestCase):
    COVERING = {"src/lexer/": "docs/architecture/lexer.md", "src/lexer/numbers/": "docs/architecture/numbers.md",
                "tools/hooks/": "docs/architecture/hooks.md", ".claude/settings.json": "docs/architecture/hooks.md",
                "CMakeLists.txt": "docs/architecture/build.md"}

    # Changed code whose architecture file did not change is named with that file; the longest prefix wins.
    def test_stale_doc_is_named(self):
        reminder = claude_hooks.docs_reminder(["src/lexer/numbers/digits.cpp", "CMakeLists.txt"], self.COVERING)
        self.assertIn("src/lexer/numbers/digits.cpp changed; docs/architecture/numbers.md did not", reminder)
        self.assertIn("CMakeLists.txt changed; docs/architecture/build.md did not", reminder)

    # Changed code whose doc changed too, docs themselves and files outside the code pass.
    def test_described_changes_pass(self):
        self.assertIsNone(claude_hooks.docs_reminder(
            [".claude/settings.json", "tools/hooks/claude_hooks.py", "docs/architecture/hooks.md", "ROADMAP.md",
             ".gitignore", "src/lexer/CLAUDE.md"], self.COVERING))

    # Code no Covers: line claims is named, so it gets a home.
    def test_uncovered_code_is_named(self):
        reminder = claude_hooks.docs_reminder(["src/parser/parser.cpp"], self.COVERING)
        self.assertIn("src/parser/parser.cpp changed; no docs/architecture file's Covers: line claims it", reminder)


class Formatting(unittest.TestCase):
    # Which files are ours to format is tested with the format check (tools/test_format_check.py).

    # The hook formats a written file with the project's .clang-format, the project found from CLAUDE_PROJECT_DIR,
    # not from the shell's folder (a cd into src leaves the shell there).
    def test_format_hook(self):
        with tempfile.TemporaryDirectory() as folder:
            shutil.copy(REPO_ROOT / ".clang-format", Path(folder) / ".clang-format")
            source = Path(folder) / "src" / "a.cpp"
            source.parent.mkdir()
            source.write_bytes(b"int f(int a){if(a) return 1; return 2;}\n")
            event = {"tool_name": "Write", "cwd": str(source.parent), "tool_input": {"file_path": str(source)}}
            result = run_hook("format", event, project=folder)
            self.assertEqual((result.returncode, result.stderr), (0, ""))
            self.assertEqual(source.read_bytes(),
                             b"int f(int a) {\n    if (a) {\n        return 1;\n    }\n    return 2;\n}\n")

    # A word split across string literals, as clang-format leaves a long one (MISTAKES_FIXED.md), is shown to Claude
    # once the file is formatted, with its line, so it is rewritten at once, not found later in a test's output.
    def test_a_split_word_is_shown(self):
        with tempfile.TemporaryDirectory() as folder:
            shutil.copy(REPO_ROOT / ".clang-format", Path(folder) / ".clang-format")
            source = Path(folder) / "src" / "a.cpp"
            source.parent.mkdir()
            source.write_bytes(b'int x;\nconst char* text = "carac" "al";\n')
            event = {"tool_name": "Write", "tool_input": {"file_path": str(source)}}
            result = run_hook("format", event, project=folder)
            self.assertEqual(result.returncode, 2)
            self.assertIn("a.cpp:2: a word split across string literals", result.stderr)

    # Files not ours to format, and paths that are not files, are left alone.
    def test_other_files_are_left_alone(self):
        with tempfile.TemporaryDirectory() as folder:
            shutil.copy(REPO_ROOT / ".clang-format", Path(folder) / ".clang-format")
            script = Path(folder) / "tools" / "a.py"
            script.parent.mkdir()
            script.write_bytes(b"x=1\n")
            for path in [script, Path(folder) / "src" / "missing.cpp"]:
                event = {"tool_name": "Write", "tool_input": {"file_path": str(path)}}
                result = run_hook("format", event, project=folder)
                self.assertEqual((result.returncode, result.stderr), (0, ""), path)
            self.assertEqual(script.read_bytes(), b"x=1\n")

    # A clang-format that cannot run is shown to Claude, so no file stays unformatted in silence.
    def test_missing_clang_format_is_shown(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "src" / "a.cpp"
            source.parent.mkdir()
            source.write_bytes(b"int x;\n")
            event = {"tool_input": {"file_path": str(source)}}
            with unittest.mock.patch.dict("os.environ", {"CLAUDE_PROJECT_DIR": folder}):
                with unittest.mock.patch.object(claude_hooks, "clang_format", return_value=None):
                    with self.assertRaises(SystemExit) as stop:
                        with unittest.mock.patch("sys.stderr", new_callable=io.StringIO) as stderr:
                            claude_hooks.check_format(event)
            self.assertEqual(stop.exception.code, 2)
            self.assertIn("clang-format was not found", stderr.getvalue())


class FormattingChangedFiles(unittest.TestCase):
    # After a command, the C++ files git sees changed or new are formatted: a script's edit skips the Edit hook
    # (MISTAKES_FIXED.md). A committed file left as it was, and a file not C++, stay untouched, so the cost grows with
    # what changed.
    def test_changed_cpp_files_are_formatted(self):
        unformatted = b"int f(int a){return a;}\n"
        formatted = b"int f(int a) {\n    return a;\n}\n"
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            shutil.copy(REPO_ROOT / ".clang-format", root / ".clang-format")
            (root / "src").mkdir()
            for name in ["changed.cpp", "kept.cpp"]:
                (root / "src" / name).write_bytes(unformatted)
            subprocess.run(["git", "init", "-q", folder], check=True)
            subprocess.run(["git", "-C", folder, "add", "-A"], check=True)
            subprocess.run(["git", "-C", folder, "-c", "user.name=t", "-c", "user.email=test", "commit", "-q", "-m", "a"],
                           check=True)
            (root / "src" / "changed.cpp").write_bytes(unformatted + b"int  y;\n")
            (root / "src" / "new.h").write_bytes(unformatted)
            (root / "src" / "new.py").write_bytes(b"x=1\n")
            event = {"tool_name": "Bash", "tool_input": {"command": "python edit.py"}}
            result = run_hook("changed-format", event, project=folder)
            self.assertEqual((result.returncode, result.stderr), (0, ""))
            self.assertEqual((root / "src" / "changed.cpp").read_bytes(), formatted + b"int y;\n")
            self.assertEqual((root / "src" / "new.h").read_bytes(), formatted)
            self.assertEqual((root / "src" / "kept.cpp").read_bytes(), unformatted)
            self.assertEqual((root / "src" / "new.py").read_bytes(), b"x=1\n")

    # A script's edit leaving a word split across string literals is shown as an Edit's is.
    def test_a_split_word_in_a_changed_file_is_shown(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            shutil.copy(REPO_ROOT / ".clang-format", root / ".clang-format")
            (root / "src").mkdir()
            subprocess.run(["git", "init", "-q", folder], check=True)
            (root / "src" / "new.cpp").write_bytes(b'const char* text = "never fr" "eed";\n')
            event = {"tool_name": "Bash", "tool_input": {"command": "python edit.py"}}
            result = run_hook("changed-format", event, project=folder)
            self.assertEqual(result.returncode, 2)
            self.assertIn("new.cpp:1: a word split across string literals", result.stderr)


class ShownWindows(unittest.TestCase):
    # A window of Claude's pops up over what the user does, so it opens only unseen, or once they asked to see it (their
    # go, Jan 1 2027).
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        (self.folder / "deep").mkdir()
        for name, text in [("game.car", "window := Window(300, 200)\n"), ("one.car", "animate(a, b, c, d)\n"),
                           ("deep/many.car", "print(1)\nanimateAll(a, b, c, d)\n"),
                           ("deep/plain.car", "print(1)\n"),
                           ("sum.car", "# No Window here, and nothing to animate.\nprint(1 + 1)\n")]:
            (self.folder / name).write_text(text, encoding="utf-8")

    def asked(self, line):
        return claude_hooks.shown_window(line, self.folder)

    def test_a_window_that_would_show_is_blocked(self):
        for line in ["nice -n 10 caracal run game.car --set runName=claude",
                     "timeout 60 nice -n 10 build/release/caracal.exe run one.car --set showWindows=true",
                     "cd deep; nice -n 10 ../caracal.exe run many.car --set runName=claude",
                     f'& caracal run "{self.folder / "game.car"}"',
                     'Start-Process caracal -ArgumentList "run game.car --set runName=claude"',
                     "nice -n 10 caracal run sum.car && nice -n 10 caracal run game.car"]:
            self.assertIn("tools/photo.py", self.asked(line) or "", line)

    # It may open one, and only the file could tell.
    def test_a_program_that_cant_be_read_is_blocked(self):
        self.assertIn("showWindows=false", self.asked("nice -n 10 caracal run gone.car") or "")

    def test_unseen_windows_pass(self):
        for line in ["nice -n 10 caracal run game.car --set showWindows=false --set windowFrames=20",
                     "nice -n 10 caracal run one.car --set 'showWindows=false'",
                     'Start-Process caracal -ArgumentList "run","game.car","--set","showWindows=false"',
                     "nice -n 10 caracal run gone.car --set showWindows=false"]:
            self.assertIsNone(self.asked(line), line)

    # Building opens nothing, a program without a window neither, and naming caracal runs nothing.
    def test_what_opens_no_window_passes(self):
        for line in ["nice -n 10 caracal build game.car", "nice -n 10 caracal run sum.car", "caracal --version",
                     'git commit -m "caracal run game.car"', "grep -n run game.car"]:
            self.assertIsNone(self.asked(line), line)

    # Found after a cd, and by a drive as bash writes it: what can't be found is blocked.
    def test_a_program_is_found_where_the_line_has_gone(self):
        drive, rest = self.folder.as_posix().split(":")
        for line in ["cd deep && nice -n 10 caracal run plain.car",
                     f"cd /{drive.lower()}{rest}/deep; nice -n 10 caracal run plain.car",
                     f"nice -n 10 caracal run /{drive.lower()}{rest}/deep/plain.car"]:
            self.assertIsNone(self.asked(line), line)

    def test_one_the_user_asked_to_see_passes(self):
        self.assertIsNone(self.asked("nice -n 10 caracal run game.car  # window asked for: they want to see the game"))


class ClaudesRuns(unittest.TestCase):
    # Claude's runs of caracal carry the tag, whether run directly, by the call operator or started in the background.
    def test_tagged_runs_pass(self):
        for command_line in ["build/release/caracal.exe --version --set runName=claude",
                             '& "E:/r/build/debug/caracal.exe" run a.car --set "runName=claude"',
                             'Start-Process build/release/caracal.exe -ArgumentList "run a.car --set runName=claude"',
                             "Start-Process caracal -ArgumentList 'run','a.car','--set','runName=claude'"]:
            self.assertIsNone(claude_hooks.untagged_run(command_line), command_line)

    # A run without the tag would be invisible to the Stop hook, so it is blocked.
    def test_untagged_runs_are_blocked(self):
        for command_line in ["caracal --version", '& "E:/r/caracal.exe" run a.car', r".\build\release\caracal.exe",
                             "ninja -C build/release && build/release/caracal.exe settings",
                             'Start-Process build/release/caracal.exe -ArgumentList "run a.car"',
                             "caracal run a.car --set runName=claudette",
                             "timeout 30 nice -n 10 build/release/caracal.exe run a.car"]:
            self.assertIsNotNone(claude_hooks.untagged_run(command_line), command_line)

    # The reason says what to add and why.
    def test_reason_names_the_tag(self):
        reason = claude_hooks.untagged_run("caracal --version")
        self.assertIn("--set runName=claude", reason)
        self.assertIn("rule 11", reason)

    # Naming caracal without running it passes: building it, looking for it, stopping it, writing about it.
    def test_mentions_pass(self):
        for command_line in ["ninja -C build/release caracal.exe", "Get-Process caracal", "grep -n caracal README.md",
                             'git commit -m "Run caracal --version"', "Stop-Process -Name caracal"]:
            self.assertIsNone(claude_hooks.untagged_run(command_line), command_line)

    # Only tagged copies are Claude's; the user's copies and processes whose command line cannot be read are left alone.
    def test_claudes_runs_among_processes(self):
        processes = [(10, '"E:\\r\\caracal.exe" run a.car'), (11, '"E:\\r\\caracal.exe" run a.car --set runName=claude'),
                     (12, None), (13, "caracal.exe --set runName=claudette"), (14, "caracal.exe --set runName=claude")]
        self.assertEqual(claude_hooks.claudes_runs(processes), [11, 14])

    # The process list holds this test's own Python, with its command line.
    def test_processes_named_finds_a_real_process(self):
        processes = dict(claude_hooks.processes_named(Path(sys.executable).name))
        self.assertIn(os.getpid(), processes)
        self.assertIn(Path(sys.executable).name.lower(), processes[os.getpid()].lower())

    # A program that is not running is found in no process.
    def test_processes_named_finds_none(self):
        self.assertEqual(claude_hooks.processes_named("no-such-program-here.exe"), [])

    # While one of Claude's runs is going, the Stop hook keeps the turn going and names it.
    def test_stop_blocks_while_a_run_goes(self):
        running = [(10, "caracal.exe run a.car"), (11, "caracal.exe run a.car --set runName=claude")]
        with unittest.mock.patch.object(claude_hooks, "processes_named", return_value=running):
            with self.assertRaises(SystemExit) as stop:
                with unittest.mock.patch("sys.stderr", new_callable=io.StringIO) as stderr:
                    claude_hooks.check_runs({})
        self.assertEqual(stop.exception.code, 2)
        self.assertIn("11", stderr.getvalue())
        self.assertNotIn("10", stderr.getvalue())
        self.assertIn("rule 11", stderr.getvalue())

    # With only the user's copies running, Claude may stop.
    def test_stop_passes_with_only_the_users_runs(self):
        with unittest.mock.patch.object(claude_hooks, "processes_named", return_value=[(10, "caracal.exe run a.car")]):
            claude_hooks.check_runs({})


def assistant_text(text):
    return {"type": "assistant", "message": {"content": [{"type": "text", "text": text}]}}


def skill_call(name):
    return {"type": "assistant",
            "message": {"content": [{"type": "tool_use", "name": "Skill", "input": {"skill": name}}]}}


class Decisions(unittest.TestCase):
    # Runs the decisions check on a transcript of the given entries; the exit code and stderr.
    def check(self, entries, **event):
        with tempfile.TemporaryDirectory() as folder:
            transcript = Path(folder) / "session.jsonl"
            transcript.write_text("\n".join(json.dumps(entry) for entry in entries) + "\n", encoding="utf-8")
            result = run_hook("decisions", dict(event, transcript_path=str(transcript)))
        return result.returncode, result.stderr

    # A question for the user's decision, with plan-change never loaded this session, keeps the turn going.
    def test_decision_without_plan_change_is_stopped(self):
        code, reason = self.check([assistant_text("Decision needed: may a method use up its own value?")])
        self.assertEqual(code, 2)
        self.assertIn("plan-change", reason)

    # The skill loaded earlier in the session, by Claude or by the user's /plan-change, lets it through.
    def test_decision_after_plan_change_passes(self):
        typed = {"type": "user", "message": {"content": "<command-name>/plan-change</command-name>"}}
        for loaded in [skill_call("plan-change"), typed]:
            code, _ = self.check([loaded, assistant_text("Decision needed: keep self?")])
            self.assertEqual(code, 0, loaded)

    # Another skill loaded does not count.
    def test_other_skill_does_not_count(self):
        code, _ = self.check([skill_call("merge-branch"), assistant_text("Decision needed: keep self?")])
        self.assertEqual(code, 2)

    # Only the last reply counts: an old question already passed or was stopped.
    def test_only_the_last_reply_counts(self):
        code, _ = self.check([assistant_text("Decision needed: keep self?"), assistant_text("Built and merged.")])
        self.assertEqual(code, 0)

    # A mistake at 3, or asked again past its fix, is not a design decision, and a reply with no question passes.
    def test_mistake_at_3_and_plain_replies_pass(self):
        for text in ["Decision needed: mistake at 3. Add a line to the skill?",
                     "Decision needed: mistake at 11. Another line?", "All tests pass."]:
            code, _ = self.check([assistant_text(text)])
            self.assertEqual(code, 0, text)

    # Claude Code's own copy of the last reply is read first when the event has one.
    def test_last_message_from_the_event(self):
        code, _ = self.check([assistant_text("All tests pass.")], last_assistant_message="Decision needed: keep self?")
        self.assertEqual(code, 2)

    # Stopped once already, the turn may end: the hook never loops.
    def test_never_stops_twice(self):
        code, _ = self.check([assistant_text("Decision needed: keep self?")], stop_hook_active=True)
        self.assertEqual(code, 0)

    # No transcript to read: nothing to check.
    def test_missing_transcript_passes(self):
        result = run_hook("decisions", {"transcript_path": "no/such/file.jsonl"})
        self.assertEqual(result.returncode, 0)


# A step sent beside a call a hook refused would run without it (MISTAKES_FIXED.md): the next commit, merge, push,
# `git stash pop` or suite run is refused once, so Claude looks first (the user's choice A, Dec 17 2026).
class RefusedBefore(unittest.TestCase):
    REFUSED = {"tool_name": "Bash", "tool_input": {"command": "python - <<'EOF'\n'\\n'\nEOF"}}

    def project(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        return Path(folder.name)

    def command(self, line):
        return {"tool_name": "Bash", "tool_input": {"command": line}}

    def age_mark(self, root, seconds):
        mark = root / claude_hooks.REFUSED_MARK
        old = mark.stat().st_mtime - seconds
        os.utime(mark, (old, old))

    # Sent again after a look, which takes longer than the short window of a held step, it runs.
    def test_the_step_after_a_refusal_is_refused_once(self):
        root = self.project()
        self.assertEqual(run_hook("commands", self.REFUSED, root).returncode, 2)
        stopped = run_hook("commands", self.command("git stash pop"), root)
        self.assertEqual(stopped.returncode, 2)
        self.assertIn("refused", stopped.stderr)
        self.assertIn("heredoc", stopped.stderr)
        self.age_mark(root, claude_hooks.HELD_MARK_SECONDS + 1)
        self.assertEqual(run_hook("commands", self.command("git stash pop"), root).returncode, 0)

    # Steps sent together come a fraction of a second apart: each beside a held one is held too (the user's choice D,
    # Dec 17 2026), as a merge sent beside a held commit once ran.
    def test_a_step_beside_a_held_one_is_held_too(self):
        root = self.project()
        run_hook("commands", self.REFUSED, root)
        self.assertEqual(run_hook("commands", self.command("git commit -m x"), root).returncode, 2)
        beside = run_hook("commands", self.command("git merge --no-ff b"), root)
        self.assertEqual(beside.returncode, 2)
        self.assertIn("heredoc", beside.stderr)
        self.assertEqual(run_hook("commands", self.command("git push origin main"), root).returncode, 2)

    # A hold doesn't start the window again: resent before it closed, a step was held, and held, for ever (Dec 18 2026).
    def test_the_held_window_runs_from_the_first_hold(self):
        root = self.project()
        run_hook("commands", self.REFUSED, root)
        self.assertEqual(run_hook("commands", self.command("git stash pop"), root).returncode, 2)
        self.age_mark(root, claude_hooks.HELD_MARK_SECONDS - 2)
        self.assertEqual(run_hook("commands", self.command("git stash pop"), root).returncode, 2)
        self.age_mark(root, 3)
        self.assertEqual(run_hook("commands", self.command("git stash pop"), root).returncode, 0)

    def test_a_refused_edit_counts_too(self):
        root = self.project()
        edit = {"tool_name": "Edit", "tool_input": {"file_path": "E:/r/CMakePresets.json", "new_string": "-DNDEBUG"}}
        self.assertEqual(run_hook("build-files", edit, root).returncode, 2)
        self.assertEqual(run_hook("commands", self.command("git stash pop"), root).returncode, 2)

    def test_other_commands_leave_the_mark_for_the_step(self):
        root = self.project()
        run_hook("commands", self.REFUSED, root)
        self.assertEqual(run_hook("commands", self.command("ls"), root).returncode, 0)
        self.assertEqual(run_hook("commands", self.command("git stash pop"), root).returncode, 2)

    def test_an_old_refusal_is_forgotten(self):
        root = self.project()
        run_hook("commands", self.REFUSED, root)
        self.age_mark(root, claude_hooks.REFUSED_MARK_SECONDS + 60)
        self.assertEqual(run_hook("commands", self.command("git stash pop"), root).returncode, 0)

    def test_the_steps_it_holds_back(self):
        for line in ["git commit -m x", "git add a && git commit -m x", "git merge --no-ff b", "git push origin main",
                     "git stash pop", "powershell -File tools/visible_tests.ps1 > build/suite.txt"]:
            self.assertTrue(claude_hooks.holds_back(line), line)
        for line in ["git status", "git stash", "ls", "git log --oneline -1", "cat tools/visible_tests.ps1"]:
            self.assertFalse(claude_hooks.holds_back(line), line)

    # A check called inside the tests' own process marks a folder of the tests' own, never the repo's, whose mark
    # would hold back Claude's next commit. The repo may hold a real mark, from Claude's own refusal: left as it was.
    def test_a_refusal_inside_the_tests_marks_no_repo(self):
        self.addCleanup(clear_mark)
        repo_mark = REPO_ROOT / claude_hooks.REFUSED_MARK
        before = repo_mark.read_text(encoding="utf-8") if repo_mark.exists() else None
        with unittest.mock.patch("sys.stderr", new_callable=io.StringIO), self.assertRaises(SystemExit):
            claude_hooks.refuse("a test's refusal")
        self.assertNotEqual(claude_hooks.project_root().resolve(), REPO_ROOT.resolve())
        after = repo_mark.read_text(encoding="utf-8") if repo_mark.exists() else None
        self.assertEqual(after, before)


class EndToEnd(unittest.TestCase):
    # A routine command passes silently: exit 0, nothing on stdout. Not a build, as the suite may be running these tests.
    def test_routine_command_passes(self):
        result = run_hook("commands", {"tool_name": "Bash", "tool_input": {"command": "nice -n 10 git status"}})
        self.assertEqual((result.returncode, result.stdout, result.stderr), (0, "", ""))

    # A forbidden flag blocks the command: exit 2, the reason on stderr.
    def test_forbidden_flag_blocks(self):
        result = run_hook("commands", {"tool_name": "PowerShell", "tool_input": {"command": "g++ -ffast-math a.cpp"}})
        self.assertEqual(result.returncode, 2)
        self.assertIn("-ffast-math", result.stderr)

    # An edit writing a forbidden flag into a build file is blocked.
    def test_build_file_edit_blocks(self):
        event = {"tool_name": "Edit", "tool_input": {"file_path": "E:/r/CMakePresets.json", "old_string": "-O2",
                                                     "new_string": "-O2 -DNDEBUG"}}
        result = run_hook("build-files", event)
        self.assertEqual(result.returncode, 2)
        self.assertIn("CMakePresets.json", result.stderr)

    # A script written to start tests.exe by a relative path is blocked through the same check.
    def test_relative_program_write_blocks(self):
        event = {"tool_name": "Write", "tool_input": {"file_path": "C:/s/try.py", "content":
                                                      'import subprocess\nsubprocess.run(["build/debug/tests.exe"])\n'}}
        result = run_hook("build-files", event)
        self.assertEqual(result.returncode, 2)
        self.assertIn("tests_program.py", result.stderr)

    # Claude running caracal without the tag is blocked through the commands check.
    def test_untagged_run_blocks(self):
        result = run_hook("commands", {"tool_name": "PowerShell", "tool_input": {"command": "caracal --version"}})
        self.assertEqual(result.returncode, 2)
        self.assertIn("runName=claude", result.stderr)

    # A window that would show is blocked through the commands check, its program found from the call's own folder.
    def test_shown_window_blocks(self):
        line = "nice -n 10 caracal run examples/snake.car --set runName=claude"
        for folder in [REPO_ROOT, REPO_ROOT / "examples"]:
            asked = line if folder == REPO_ROOT else line.replace("examples/", "")
            result = run_hook("commands", {"tool_name": "Bash", "tool_input": {"command": asked}, "cwd": str(folder)})
            self.assertEqual(result.returncode, 2)
            self.assertIn("snake.car opens a window", result.stderr)

    # A heredoc with a backslash is blocked through the commands check.
    def test_heredoc_backslash_blocks(self):
        result = run_hook("commands", {"tool_name": "Bash", "tool_input": {"command": "python - <<'EOF'\n'\\n'\nEOF"}})
        self.assertEqual(result.returncode, 2)
        self.assertIn("heredoc", result.stderr)

    # sed changing a repo file in place is blocked through the commands check.
    def test_sed_in_place_blocks(self):
        result = run_hook("commands", {"tool_name": "Bash", "tool_input": {"command": "sed -i 's/a/b/' src/x.cpp"}})
        self.assertEqual(result.returncode, 2)
        self.assertIn("Edit", result.stderr)

    # A sleep in a loop is blocked through the commands check.
    def test_sleep_in_a_loop_blocks(self):
        line = "until grep -q x y; do sleep 5; done"
        result = run_hook("commands", {"tool_name": "Bash", "tool_input": {"command": line}})
        self.assertEqual(result.returncode, 2)
        self.assertIn("background", result.stderr)

    # The Stop hook with none of Claude's runs going lets Claude stop, silently.
    def test_stop_with_nothing_running_passes(self):
        result = run_hook("runs", {"hook_event_name": "Stop", "stop_hook_active": False})
        self.assertEqual((result.returncode, result.stdout, result.stderr), (0, "", ""))

    # An ordinary edit passes silently.
    def test_ordinary_edit_passes(self):
        event = {"tool_name": "Write", "tool_input": {"file_path": "E:/r/docs/a.md", "content": "Never -Ofast."}}
        result = run_hook("build-files", event)
        self.assertEqual((result.returncode, result.stdout, result.stderr), (0, "", ""))


# What a hook answers is counted by itself (docs/architecture/hook-counts.md).
class Counted(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)

    def entries(self):
        log = self.root / hook_counts.LOG
        return [json.loads(line) for line in log.read_text(encoding="utf-8").splitlines()] if log.exists() else []

    def run_command(self, line):
        event = {"tool_name": "Bash", "session_id": "s7", "tool_input": {"command": line}}
        return run_hook("commands", event, self.root)

    def test_a_block_is_counted_with_its_rule(self):
        self.assertEqual(self.run_command("sed -i 's/a/b/' src/x.cpp").returncode, 2)
        self.assertEqual(self.run_command("git commit -m x").returncode, 2)
        said = [(entry["kind"], entry["rule"], entry["command"], entry["session"]) for entry in self.entries()]
        self.assertEqual(said, [("blocked", "sed-in-place", "sed -i 's/a/b/' src/x.cpp", "s7"),
                                ("blocked", "held-back", "git commit -m x", "s7")])

    def test_a_refused_edit_names_its_file(self):
        event = {"tool_name": "Edit", "tool_input": {"file_path": "E:/r/CMakePresets.json", "new_string": "-DNDEBUG"}}
        run_hook("build-files", event, self.root)
        self.assertEqual([(entry["rule"], entry["command"]) for entry in self.entries()],
                         [("forbidden-flags", "E:/r/CMakePresets.json")])

    def test_a_reminder_at_the_start_is_counted(self):
        (self.root / "docs").mkdir()
        (self.root / "docs" / "MISTAKES.md").write_text(
            "| Mistake | Count | Last | Fix |\n|---|---|---|---|\n| Stray cat | 3 | Dec 9 2026 | x |\n",
            encoding="utf-8", newline="\n")
        run_start(self.root)
        self.assertEqual([(entry["kind"], entry["rule"]) for entry in self.entries()],
                         [("reminded", "undecided-mistakes")])

    def test_a_passed_call_is_not_counted(self):
        self.assertEqual(self.run_command("ls").returncode, 0)
        self.assertEqual(self.entries(), [])

    # The block must hold even when its count can't be written.
    def test_a_block_holds_without_its_count(self):
        (self.root / hook_counts.FOLDER).write_text("a file in its place", encoding="utf-8")
        result = self.run_command("sed -i 's/a/b/' src/x.cpp")
        self.assertEqual(result.returncode, 2)
        self.assertIn("Edit", result.stderr)

    # The rules named where the hooks answer are the ones the page has rows for.
    def test_the_rules_are_the_pages(self):
        source = SCRIPT.read_text(encoding="utf-8")
        named = re.findall(r'\("([a-z-]+)", lambda', source)
        named += re.findall(r'note\(event, "[a-z]+", "([a-z-]+)"', source)
        for hook in (REPO_ROOT / "tools" / "githooks").iterdir():
            named += re.findall(r"^checked ([a-z-]+) ", hook.read_text(encoding="utf-8"), re.MULTILINE)
        self.assertEqual(set(named), set(hook_counts.RULES))


# The commands check: one heavy run at a time (the user's rule, Dec 22 2026).
class OneRunAtATime(unittest.TestCase):
    STARTER = "python -I tools/run.py --name x --"
    NINJA = f"{STARTER} ninja -C build/release tests.exe"
    BUILDING = [(7, "explorer.exe", "explorer.exe"), (8, "ninja.exe", "ninja -C build/release")]
    QUIET = [(7, "explorer.exe", "explorer.exe"), (9, "python.exe", "python -I tools/docs_check.py"),
             (10, "caracal.exe", "caracal.exe run a.car"), (11, "bash.exe", "bash"),
             (12, "python.exe", "python -I tools/test_plant.py")]

    # Each test begins with no run just started.
    def setUp(self):
        (Path(TESTS_PROJECT.name) / claude_hooks.HEAVY_MARK).unlink(missing_ok=True)

    # As if a heavy run had been let through so many seconds ago.
    def mark_started(self, seconds):
        (Path(TESTS_PROJECT.name) / claude_hooks.HEAVY_MARK).write_text(str(time.time() - seconds), encoding="ascii")

    # What the commands check says to the line while these processes run: its exit code, its stderr, and whether it
    # asked for the processes at all.
    def check(self, line, processes, in_background=False):
        event = {"tool_input": {"command": line, "run_in_background": in_background}}
        with unittest.mock.patch.object(claude_hooks, "all_processes", return_value=processes) as asked:
            with unittest.mock.patch("sys.stderr", new_callable=io.StringIO) as stderr:
                try:
                    claude_hooks.check_commands(event)
                except SystemExit as stop:
                    return stop.code, stderr.getvalue(), asked.called
        return 0, stderr.getvalue(), asked.called

    def test_a_second_heavy_run_is_blocked(self):
        in_window = [f"{self.STARTER} {command}" for command in OutsideTheWindow.HEAVY]
        for line in [*in_window, "powershell -File tools/visible_tests.ps1 > build/suite.txt",
                     "python -I tools/suite.py"]:
            self.setUp()
            code, said, _ = self.check(line, self.BUILDING)
            self.assertEqual(code, 2, line)
            self.assertIn("ninja.exe", said)
            self.assertIn("process 8", said)

    # The mistake it is for: a build in the background, then another.
    def test_a_background_run_counts_alike(self):
        self.assertEqual(self.check(self.NINJA, self.BUILDING, in_background=True)[0], 2)

    def test_each_heavy_program_running_is_seen(self):
        for name, line in [("ninja.exe", "ninja"), ("cc1plus.exe", "cc1plus a.cpp"), ("tests.exe", "tests.exe look"),
                           ("cmake.exe", ""), ("Compile_Speed.exe", ""),
                           ("python.exe", "python -I tools/plant.py p.txt"),
                           ("python.exe", r'"C:\x\python.exe" -I "tools\random_programs.py" --count 3'),
                           ("python.exe", r"C:\x\python.exe -I C:\y\tools\suite.py --build release"),
                           ("python.exe", "python -I -X utf8 tools/run_checks.py"),
                           ("powershell.exe", "powershell -File tools/visible_tests.ps1")]:
            self.setUp()
            self.assertEqual(self.check(self.NINJA, [(5, name, line)])[0], 2, name)

    # A run alone passes, beside an editor, a small Caracal program or a docs check.
    def test_a_run_alone_passes(self):
        self.assertEqual(self.check(self.NINJA, self.QUIET)[:2], (0, ""))

    # Light commands pass while a build runs, and pay for no list of processes.
    def test_light_commands_pass_beside_a_build(self):
        for line in ["git status", "grep -rn ninja docs", "python -I tools/docs_check.py", "ls build/release/tests.exe",
                     "python -I tools/test_plant.py",
                     "nice -n 10 caracal run a.car --set runName=claude --set showWindows=false"]:
            self.assertEqual(self.check(line, self.BUILDING), (0, "", False), line)

    # Two sent in one message come before either shows among the processes.
    def test_two_sent_together_are_held_to_one(self):
        self.assertEqual(self.check(self.NINJA, self.QUIET)[0], 0)
        code, said, _ = self.check(self.NINJA, self.QUIET)
        self.assertEqual(code, 2)
        self.assertIn("just started", said)

    # A while later the processes alone say.
    def test_a_later_run_passes(self):
        self.assertEqual(self.check(self.NINJA, self.QUIET)[0], 0)
        self.mark_started(claude_hooks.HEAVY_MARK_SECONDS + 1)
        self.assertEqual(self.check(self.NINJA, self.QUIET)[0], 0)

    # Of many asking at the same moment, one gets it, also over an old mark.
    def test_only_one_of_many_at_once_gets_it(self):
        for old in [False, True]:
            if old:
                self.mark_started(claude_hooks.HEAVY_MARK_SECONDS + 1)
            with concurrent.futures.ThreadPoolExecutor(8) as pool:
                got = list(pool.map(lambda _: claude_hooks.claim_heavy_run(), range(8)))
            self.assertEqual(got.count(True), 1, old)

    # The user's go is written in the command.
    def test_the_users_go_lets_two_run(self):
        self.assertEqual(self.check(f"{self.NINJA} # {claude_hooks.TWO_AGREED} timing both", self.BUILDING)[0], 0)

    # Not knowing what runs is no reason to start.
    def test_an_unread_list_blocks(self):
        code, said, _ = self.check(self.NINJA, [])
        self.assertEqual(code, 2)
        self.assertIn("couldn't be read", said)

    # The mistake it is for: a merge and push sent once the C++ tests had passed, the random programs still going.
    def test_a_merge_or_push_waits_for_the_suite(self):
        random_left = [(9, "powershell.exe", "powershell -File tools/visible_tests.ps1"),
                       (10, "python.exe", "python -I tools/random_programs.py --count 1000")]
        for line in ["git merge --no-ff x -m y", "git push -q origin main", "git merge -q --no-ff x && git push",
                     "git -C . push origin main", f"git push # {claude_hooks.TWO_AGREED} no such go"]:
            for running in [self.BUILDING, random_left]:
                said = self.waits(line, running)
                self.assertIn("is running (process", said, line)
                self.assertIn("'Passed: Build,'", said)
                self.assertIn("'Passed in part'", said)

    def test_a_merge_with_nothing_running_passes(self):
        self.assertIsNone(self.waits("git merge --no-ff x && git push origin main", self.QUIET))

    # One sent in the same message as the suite comes before the suite shows among the processes.
    def test_a_merge_beside_a_run_just_started_waits(self):
        self.mark_started(1)
        self.assertIn("just started", self.waits("git merge --no-ff x", self.QUIET))
        self.mark_started(claude_hooks.HEAVY_MARK_SECONDS + 1)
        self.assertIsNone(self.waits("git merge --no-ff x", self.QUIET))

    # What brings nothing into main never waits, and asks for no list of processes.
    def test_ending_a_merge_or_deleting_a_branch_passes_beside_a_run(self):
        for line in ["git merge --abort", "git push origin --delete x", "git push -d origin x", "git commit -m merge",
                     "git log --merges", "grep merge a.txt"]:
            with unittest.mock.patch.object(claude_hooks, "all_processes", return_value=self.BUILDING) as asked:
                self.assertIsNone(claude_hooks.merge_beside_run(line), line)
                self.assertFalse(asked.called, line)

    def test_a_merge_with_an_unread_list_waits(self):
        self.assertIn("couldn't be read", self.waits("git push", []))

    # Through the whole check, with nothing uncommitted.
    def test_the_commands_check_holds_a_push(self):
        self.addCleanup(clear_mark)
        clear_mark()
        with unittest.mock.patch.object(claude_hooks, "changed_paths", return_value=[]):
            code, said, _ = self.check("git push origin main", self.BUILDING)
            self.assertEqual(code, 2)
            self.assertIn("ninja.exe is running (process 8)", said)
            clear_mark()
            self.assertEqual(self.check("git push origin main", self.QUIET)[0], 0)

    # Why the line waits while these processes run, or None.
    def waits(self, line, processes):
        with unittest.mock.patch.object(claude_hooks, "all_processes", return_value=processes):
            return claude_hooks.merge_beside_run(line)

    # The real list holds this test's own Python.
    def test_all_processes_finds_a_real_one(self):
        found = {pid: name for pid, name, _ in claude_hooks.all_processes()}
        self.assertEqual(found.get(os.getpid(), "").lower(), Path(sys.executable).name.lower())


# The commands check: the suite sent beside a commit, whose answer may ask for one more change (docs/MISTAKES.md).
class SuiteBesideACommit(unittest.TestCase):
    SUITE = "powershell -File tools/visible_tests.ps1 > build/suite.txt; echo \"exit $?\""
    COMMIT = "git add -A && git commit -qm 'A step'"

    # What the check says to the last of the calls, each (message, command): its exit code and stderr. A session's file
    # holds each call of a message on a line of its own, under one id, as here. The suite runs these tests, so what
    # really runs isn't looked at.
    def check(self, *calls):
        with tempfile.TemporaryDirectory() as folder:
            transcript = Path(folder) / "session.jsonl"
            entries = [{"type": "assistant", "message": {"id": message, "content": [
                {"type": "tool_use", "id": f"call{index}", "name": "Bash", "input": {"command": command}}]}}
                for index, (message, command) in enumerate(calls)]
            transcript.write_text("\n".join(json.dumps(entry) for entry in entries) + "\n", encoding="utf-8")
            event = {"tool_use_id": f"call{len(calls) - 1}", "transcript_path": str(transcript),
                     "tool_input": {"command": calls[-1][1]}}
            return self.answer(event)

    def answer(self, event):
        (Path(TESTS_PROJECT.name) / claude_hooks.HEAVY_MARK).unlink(missing_ok=True)
        quiet = [(7, "explorer.exe", "explorer.exe")]
        with unittest.mock.patch.object(claude_hooks, "all_processes", return_value=quiet):
            with unittest.mock.patch("sys.stderr", new_callable=io.StringIO) as stderr:
                try:
                    claude_hooks.check_commands(event)
                except SystemExit as stop:
                    return stop.code, stderr.getvalue()
        return 0, stderr.getvalue()

    def setUp(self):
        clear_mark()
        self.addCleanup(clear_mark)

    # However long the commit took: calls of one message run one after another, the suite's hook 6 s after the commit's
    # when this happened, so no time tells them apart.
    def test_the_suite_in_the_commits_message_waits(self):
        for calls in [[("a", self.COMMIT), ("a", self.SUITE)],
                      [("a", self.COMMIT), ("a", "git status -s"), ("a", self.SUITE)]]:
            code, said = self.check(*calls)
            self.assertEqual(code, 2, calls)
            self.assertIn("commit's answer", said)

    def test_the_suite_in_the_commits_command_waits(self):
        code, said = self.check(("a", f"{self.COMMIT} && {self.SUITE}"))
        self.assertEqual(code, 2)
        self.assertIn("commit's answer", said)

    # Sent by itself it runs at once, however soon after the commit; so does one with no commit beside it.
    def test_the_suite_in_a_message_of_its_own_passes(self):
        for calls in [[("a", self.COMMIT), ("b", self.SUITE)], [("a", "git status -s"), ("a", self.SUITE)],
                      [("a", "echo git commit"), ("a", self.SUITE)]]:
            self.assertEqual(self.check(*calls), (0, ""), calls)

    # Sent again at once, it isn't held a second time as a step after a refusal.
    def test_the_suite_sent_again_passes(self):
        self.assertEqual(self.check(("a", self.COMMIT), ("a", self.SUITE))[0], 2)
        self.assertEqual(self.check(("b", self.SUITE)), (0, ""))

    # Another command beside a commit is nothing to this check, and a session that can't be read lets the suite run.
    def test_other_calls_and_an_unread_session_pass(self):
        self.assertEqual(self.check(("a", self.COMMIT), ("a", "git status -s"))[0], 0)
        event = {"tool_use_id": "x", "transcript_path": "no/such/file.jsonl", "tool_input": {"command": self.SUITE}}
        self.assertEqual(self.answer(event), (0, ""))


# The commands check: runs that must stay in the foreground.
class BackgroundRuns(unittest.TestCase):
    PLANTS = "nice -n 10 python -I tools/plant.py plants.txt"
    RANDOM = "timeout 590 nice -n 10 python -I tools/random_programs.py --count 300 > build/r.txt"

    # Planting rebuilds the compiler another run may use, and a killed one leaves its bug in (MISTAKES_FIXED.md).
    def test_plants_and_random_programs_in_the_background_are_blocked(self):
        for line in [self.PLANTS, self.RANDOM, "cd x && nice -n 10 python -I tools\\plant.py p.txt"]:
            self.assertIsNotNone(claude_hooks.background_run(line, True), line)

    def test_the_same_in_the_foreground_pass(self):
        for line in [self.PLANTS, self.RANDOM]:
            self.assertIsNone(claude_hooks.background_run(line, False), line)

    def test_other_runs_in_the_background_pass(self):
        for line in ["nice -n 10 cmake --build build/debug", "git status", "grep -n plant.py docs/x.md",
                     "python -I tools/test_plant.py"]:
            self.assertIsNone(claude_hooks.background_run(line, True), line)

    def test_the_hook_reads_the_background_flag(self):
        result = run_hook("commands", {"tool_input": {"command": self.PLANTS, "run_in_background": True}})
        self.assertEqual(result.returncode, 2)
        self.assertIn("foreground", result.stderr)


# The session-start check (SessionStart): mistakes at 3 still waiting for the user's answer, shown to both; a plant
# left in.
class UndecidedMistakesAtStart(unittest.TestCase):
    def project(self, mistakes):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        root = Path(folder.name)
        (root / "docs").mkdir()
        (root / "docs" / "MISTAKES.md").write_text(mistakes, encoding="utf-8", newline="\n")
        return root

    def test_undecided_ones_reach_claude_and_the_user(self):
        root = self.project("| Mistake | Count | Last | Fix |\n|---|---|---|---|\n| Stray cat | 3 | Dec 9 2026 | x |\n")
        result = run_start(root)
        self.assertEqual(result.returncode, 0, result.stderr)
        answer = json.loads(result.stdout)
        self.assertEqual(answer["hookSpecificOutput"]["hookEventName"], "SessionStart")
        self.assertIn("Stray cat", answer["hookSpecificOutput"]["additionalContext"])
        self.assertIn("Stray cat", answer["systemMessage"])

    def test_none_undecided_says_nothing(self):
        root = self.project("| Mistake | Count | Last | Fix |\n|---|---|---|---|\n"
                            "| Stray cat | 3 | Dec 9 2026 | at 3 the user approved: a hook |\n")
        result = run_start(root)
        self.assertEqual((result.returncode, result.stdout), (0, ""), result.stderr)

    # A plant run killed leaves its bug in the source and its backup on disk: the next session is told first.
    def test_a_plant_left_in_is_told(self):
        root = self.project("| Mistake | Count | Last | Fix |\n|---|---|---|---|\n")
        backup = root / "build" / "plant-backup" / "src" / "check"
        backup.mkdir(parents=True)
        (backup / "context.cpp").write_text("x", encoding="utf-8")
        result = run_start(root)
        self.assertEqual(result.returncode, 0, result.stderr)
        answer = json.loads(result.stdout)
        for text in [answer["systemMessage"], answer["hookSpecificOutput"]["additionalContext"]]:
            self.assertIn("src/check/context.cpp", text)
            self.assertIn("plant.py --restore", text)
        self.assertNotIn("Decision needed", answer["systemMessage"])

    # The user's own hooks for every project are no business of this repo's, which others clone.
    def test_nothing_is_told_about_the_users_own_settings(self):
        root = self.project("| Mistake | Count | Last | Fix |\n|---|---|---|---|\n")
        with tempfile.TemporaryDirectory() as folder:
            result = run_hook("session-start", {}, root, CLAUDE_CONFIG_DIR=folder)
        self.assertEqual((result.returncode, result.stdout), (0, ""), result.stderr)


if __name__ == "__main__":
    # The report on stdout: PowerShell 5.1 wraps a program's stderr in error records, which clutter the suite's log.
    unittest.main(testRunner=unittest.TextTestRunner(stream=sys.stdout, verbosity=1))
