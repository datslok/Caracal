"""Tests of tools/blind_reader.py: python -I -B tools/test_blind_reader.py"""

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import blind_reader  # noqa: E402

REPORT = """No notes seen.
=== 01 a sum
rule: "adds"
expect: prints
because: it adds.
---
if true then
    print(1 + 1)
+++
2
=== 02 a mix
rule: "one type"
expect: error
because: a bool is no number.
---
print(1 + true)
+++
a bool in a sum
=== 03 unclear
rule: "maybe"
expect: unsure
because: it doesn't say.
---
print(3)
+++
it prints 3
it is an error
=== END
Unclear: maybe.
"""


class CutTest(unittest.TestCase):
    def kept(self, *lines):
        return blind_reader.cut("\n".join(lines)).text

    def test_a_section_as_built_goes_up_to_the_next_of_its_level(self):
        self.assertEqual(self.kept("# Lists", "decided", "## As built (told to the user, Dec 9 2026)", "- one",
                                   "### Deeper", "two", "## Next", "three"),
                         "# Lists\ndecided\n## Next\nthree")

    def test_a_bullet_as_built_goes_with_what_is_under_it(self):
        self.assertEqual(self.kept("- **Rule (the user's):** a", "- **The swap as built (Dec 14 2026):** b", "  - c",
                                   "", "  ```", "  d", "  ```", "- e"),
                         "- **Rule (the user's):** a\n\n- e")

    # The bullets stand no deeper than the line they belong to.
    def test_a_line_as_built_ending_in_a_colon_takes_its_bullets_and_code(self):
        for line in ["**As built** (Claude's choices, told to the user Dec 8 2026):",
                     "**As built (Dec 11 2026), my choices, told to the user:**",
                     "As built for lists (Dec 21 2026, not reviewed), as for `grid[1]`:",
                     "In an interface, as built (Dec 15 2026, told to the user, not reviewed):"]:
            self.assertEqual(self.kept("before", "", line, "", "```", "code", "```", "", "- **a:** b", "  - c", "",
                                       "**Why:** after"),
                             "before\n\n**Why:** after", line)

    def test_a_line_as_built_with_no_colon_goes_alone(self):
        self.assertEqual(self.kept("**As built on tuples** (Dec 24 2026, not reviewed): all of it.", "- decided"),
                         "- decided")

    def test_one_inside_a_bullet_ends_with_the_bullet(self):
        self.assertEqual(self.kept("- **Rule (the user's):** a", "", "  As built (not reviewed):", "  - b", "", "- c"),
                         "- **Rule (the user's):** a\n\n- c")

    def test_a_decision_among_notes_as_built_stays_with_what_is_under_it(self):
        self.assertEqual(self.kept("## As built", "- **One:** a", "- **Two (the user's choice, Dec 16 2026):** b",
                                   "  - c", "- **Three:** d"),
                         "- **Two (the user's choice, Dec 16 2026):** b\n  - c")

    def test_the_end_of_a_decided_line_as_built_goes(self):
        self.assertEqual(self.kept("- **Rule (the user's):** it is an error. As built (Dec 17 2026): \"`f` is\"."),
                         "- **Rule (the user's):** it is an error.")

    def test_a_heading_or_mark_inside_code_is_code(self):
        code = ["```", "# As built", "- **as built**", "```", "after"]
        self.assertEqual(self.kept(*code), "\n".join(code))

    def test_what_went_and_what_to_look_at_are_told(self):
        done = blind_reader.cut("- **A, as built:** b\n- a tuple's part does (told to the user, Dec 8 2026)\n"
                                "- **C (the user's go, told to the user, not reviewed):** d")
        self.assertEqual(done.gone, ["- **A, as built:** b"])
        self.assertEqual(done.look, ["kept: - a tuple's part does (told to the user, Dec 8 2026)",
                                     "cut: - **C (the user's go, told to the user, not reviewed):** d"])


class PacketTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        self.write("docs/design/lists.md", "- **Rule (the user's): a list waits.** See [memory](memory.md), "
                                           "[research](../research/LISTS.md).\n\n## As built\n\nSee [heap](heap.md).\n")
        self.write("docs/design/memory.md", "Memory. See [names](names.md).\n")
        self.write("docs/design/heap.md", "Heap.\n")
        self.write("docs/design/names.md", "Names.\n")
        self.write("docs/design/tuples.md", "Tuples.\n")
        self.write("docs/learn/01-first.md", "A lesson.\n")
        self.write(blind_reader.BRIEF.as_posix(), "Read RULE_FILE in FOLDER about RULE_WORDS.\n")

    def tearDown(self):
        self.folder.cleanup()

    def write(self, path, text):
        (self.root / path).parent.mkdir(parents=True, exist_ok=True)
        (self.root / path).write_text(text, encoding="utf-8")

    def files(self, packet):
        return sorted(path.relative_to(packet).as_posix() for path in packet.rglob("*") if path.is_file())

    # Only what the rule still links to once cut, one step away.
    def test_it_holds_the_rule_what_it_links_to_and_the_lessons(self):
        packet = blind_reader.make_packet(self.root, ["lists", "tuples"], "a list waits")
        self.assertEqual(self.files(packet), ["brief.md", "lessons/01-first.md", "rules/lists.md", "rules/memory.md",
                                              "rules/tuples.md"])
        self.assertNotIn("As built", (packet / "rules/lists.md").read_text(encoding="utf-8"))

    def test_the_brief_names_the_rule_and_the_folder(self):
        packet = blind_reader.make_packet(self.root, ["lists"], "a list waits")
        self.assertEqual((packet / "brief.md").read_text(encoding="utf-8"),
                         f'Read rules/lists.md in {packet.as_posix()} about "a list waits".\n')

    def test_words_the_reader_would_not_find_are_refused(self):
        with self.assertRaisesRegex(SystemExit, "See .heap"):
            blind_reader.make_packet(self.root, ["lists"], "See [heap]")

    def test_an_older_packet_is_gone(self):
        packet = blind_reader.make_packet(self.root, ["lists"], "a list waits")
        self.write((packet.parent / "predictions.txt").relative_to(self.root).as_posix(), "old")
        blind_reader.make_packet(self.root, ["lists"], "a list waits")
        self.assertFalse((packet.parent / "predictions.txt").exists())


class ReportTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)

    def tearDown(self):
        self.folder.cleanup()

    def transcript(self, *messages):
        path = self.root / "project" / "session" / "subagents" / "agent-abc.jsonl"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("\n".join(json.dumps(message) for message in messages), encoding="utf-8")

    def test_the_report_is_found_as_text_or_handed_back_by_a_tool(self):
        brief = {"message": {"role": "user", "content": "=== 01 the form"}}
        for part in [{"type": "text", "text": REPORT}, {"type": "tool_use", "input": {"to": "x", "report": REPORT}}]:
            self.transcript(brief, {"message": {"role": "assistant", "content": [part]}}, {"type": "summary"})
            self.assertEqual(blind_reader.report_of("abc", self.root), REPORT)

    def test_no_report_is_said(self):
        self.transcript({"message": {"role": "assistant", "content": [{"type": "text", "text": "working"}]}})
        for agent in ["abc", "gone"]:
            with self.assertRaises(SystemExit):
                blind_reader.report_of(agent, self.root)

    def test_cases_are_read(self):
        cases = blind_reader.cases_in(REPORT)
        self.assertEqual([(case.number, case.title, case.expects) for case in cases],
                         [("01", "a sum", "prints"), ("02", "a mix", "error"), ("03", "unclear", "unsure")])
        self.assertEqual(cases[0].program, "if true then\n    print(1 + 1)\n")
        self.assertEqual(cases[2].expected, "it prints 3\nit is an error")

    # A reader once indented each program whole, which changes nothing it says.
    def test_a_program_indented_whole_is_moved_back(self):
        moved = REPORT.replace("if true then\n    print(1 + 1)", "    if true then\n\n        print(1 + 1)")
        self.assertEqual(blind_reader.cases_in(moved)[0].program, "if true then\n\n    print(1 + 1)\n")

    # A case quietly left out would look like one that agreed.
    def test_a_case_in_another_form_is_refused(self):
        for broken in [REPORT.replace("---\nprint(3)", "print(3)"), REPORT.replace("expect: unsure", "expect: maybe"),
                       REPORT.replace("=== END", "")]:
            with self.assertRaises(SystemExit):
                blind_reader.cases_in(broken)

    def test_predictions_once_kept_do_not_change(self):
        kept = self.root / "predictions.txt"
        blind_reader.keep(kept, "first")
        blind_reader.keep(kept, "first")
        with self.assertRaises(SystemExit):
            blind_reader.keep(kept, "second")
        self.assertEqual(kept.read_text(encoding="utf-8"), "first")


class VerdictTest(unittest.TestCase):
    def verdict(self, index, code, output="", errors=""):
        case = blind_reader.cases_in(REPORT)[index]
        return blind_reader.verdict(case, blind_reader.Ran(code, output, errors))

    def test_printing_agrees_only_with_that_output_and_nothing_told(self):
        self.assertEqual(self.verdict(0, 0, "2\n"), "agrees")
        self.assertEqual(self.verdict(0, 0, "3\n"), "disagrees")
        self.assertEqual(self.verdict(0, 101, "2\n", "error at run time: x"), "disagrees")
        self.assertEqual(self.verdict(0, 0, "2\n", "warning: x"), "disagrees")

    # Only a reader can tell whether the message is the one meant. Stopped at its timeout or crashed is no error told.
    def test_an_error_is_to_be_read(self):
        self.assertEqual(self.verdict(1, 1, "", "error: x"), "read")
        self.assertEqual(self.verdict(1, 101, "", "error at run time: x"), "read")
        self.assertEqual(self.verdict(1, 0, "2\n"), "disagrees")
        self.assertEqual(self.verdict(1, 3, "", ""), "disagrees")
        self.assertEqual(self.verdict(1, None, "", "stopped"), "disagrees")

    def test_an_unsure_one_is_a_question(self):
        self.assertEqual(self.verdict(2, 0, "3\n"), "unsure")

    def test_the_summary_puts_disagreements_first_and_counts_all(self):
        cases = blind_reader.cases_in(REPORT)
        told = blind_reader.summary(cases, [blind_reader.Ran(0, "2\n", ""), blind_reader.Ran(0, "2\n", ""),
                                            blind_reader.Ran(0, "3\n", "")])
        self.assertIn("3 cases: 1 printed as predicted, 1 disagree, 0 errors to read, 1 the rule doesn't say", told)
        self.assertLess(told.index("02 a mix"), told.index("03 unclear"))
        self.assertNotIn("01 a sum", told)
        self.assertIn("print(1 + true)", told)


class RunTest(unittest.TestCase):
    def test_each_program_runs_tagged_with_a_timeout_and_a_cache_of_its_own(self):
        commands = []

        def run(command, **settings):
            commands.append((command, settings))
            if len(commands) == 3:
                raise subprocess.TimeoutExpired(command, settings["timeout"])
            return subprocess.CompletedProcess(command, 0, stdout="2\n", stderr="")

        with tempfile.TemporaryDirectory() as folder, mock.patch.object(blind_reader, "AT_ONCE", 1), \
                mock.patch.object(blind_reader.subprocess, "run", run):
            cases = blind_reader.cases_in(REPORT)
            ran = blind_reader.run_cases(["caracal.exe"], cases, Path(folder))
            self.assertEqual((Path(folder) / "case01.car").read_text(encoding="utf-8"), cases[0].program)
        self.assertEqual([one.code for one in ran], [0, 0, None])
        for command, settings in commands:
            self.assertIn("runName=claude", command)
            self.assertIn("showWindows=false", command)
            self.assertIn("windowFrames=30", command)
            self.assertTrue(any(word.startswith("cache.folder=") for word in command))
            self.assertGreater(settings["timeout"], 0)


if __name__ == "__main__":
    unittest.main()
