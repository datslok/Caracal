"""Tests of tools/roadmap.py, which moves finished steps out of ROADMAP.md and writes its "Now".

Run from the repo root: python -I tools/test_roadmap.py (docs/architecture/roadmap.md)
"""

import contextlib
import io
import re
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS_FOLDER = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS_FOLDER))

import roadmap  # noqa: E402

BEFORE = """# Roadmap

## Now

Old words.

---

## Phase 3: Numbers (done, Dec 8 2026)

Milestone ✔: a table.

- [x] Powers, `^` ([POWERS.md](docs/research/POWERS.md)): `powers`

## Phase 4: Ownership

Milestone: a thousand particles.

- [x] Structs: `structs`
    - [x] Fields: `fields`
- [ ] Lists
    - [x] Printed: `print-list`
    - [ ] Slices
        - [x] Read: `read-windows`
        - [ ] Given back
        - [ ] In random programs
    - [x] Moved: `list-moves`
- [ ] Text

## Phase 5: Errors

- [ ] `try`

## Later and optional

- Units of measure
"""

AFTER = """# Roadmap

## Now

- **Phase:** 4: Ownership
- **Milestone:** a thousand particles.
- **In:** Lists > Slices
- **Next:** Given back
- **Then:** In random programs

---

## Phase 3: Numbers (done, Dec 8 2026)

Milestone ✔: a table.

## Phase 4: Ownership

Milestone: a thousand particles.

- [ ] Lists
    - [ ] Slices
        - [ ] Given back
        - [ ] In random programs
- [ ] Text

## Phase 5: Errors

- [ ] `try`

## Later and optional

- Units of measure
"""

PHASE_3 = """# Phase 3: finished steps, part 1

Moved here from `ROADMAP.md` by `tools/roadmap.py`, each under the steps it belongs to.

**Phase 3**

- [x] Powers, `^` ([POWERS.md](../research/POWERS.md)): `powers`
"""

PHASE_4 = """# Phase 4: finished steps, part 1

Moved here from `ROADMAP.md` by `tools/roadmap.py`, each under the steps it belongs to.

**Phase 4**

- [x] Structs: `structs`
    - [x] Fields: `fields`

**Lists**

- [x] Printed: `print-list`

**Lists > Slices**

- [x] Read: `read-windows`

**Lists**

- [x] Moved: `list-moves`
"""


# A roadmap in a temporary folder, tidied as the command line does it.
class RoadmapTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)

    def write(self, text, path="ROADMAP.md"):
        file = self.root / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(text.encode("utf-8"))

    def read(self, path="ROADMAP.md"):
        return (self.root / path).read_bytes().decode("utf-8")

    # The exit code and what was printed.
    def tidy(self):
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            code = roadmap.main(self.root)
        return code, printed.getvalue()

    def finished_files(self):
        return sorted(file.name for file in (self.root / "docs" / "roadmap").glob("*.md"))


class Moving(RoadmapTest):
    def test_finished_steps_move_to_their_phase_under_their_path(self):
        self.write(BEFORE)
        self.assertEqual(self.tidy()[0], 0)
        self.assertEqual(self.read(), AFTER)
        self.assertEqual(self.finished_files(), ["phase-3-part-1.md", "phase-4-part-1.md"])
        self.assertEqual(self.read("docs/roadmap/phase-3-part-1.md"), PHASE_3)
        self.assertEqual(self.read("docs/roadmap/phase-4-part-1.md"), PHASE_4)

    def test_a_second_run_changes_nothing(self):
        self.write(BEFORE)
        self.tidy()
        self.tidy()
        self.assertEqual(self.read(), AFTER)
        self.assertEqual(self.read("docs/roadmap/phase-4-part-1.md"), PHASE_4)

    # The history already there keeps every byte; a group going on under the same steps has no second heading.
    def test_later_steps_are_added_at_the_end(self):
        self.write(BEFORE)
        self.tidy()
        self.write(self.read().replace("- [ ] Text", "    - [x] Joined: `joined`\n- [ ] Text"))
        self.tidy()
        self.assertEqual(self.read("docs/roadmap/phase-4-part-1.md"), PHASE_4 + "- [x] Joined: `joined`\n")
        self.write(self.read().replace("- [ ] Text", "- [x] Text: `text`"))
        self.tidy()
        self.assertEqual(self.read("docs/roadmap/phase-4-part-1.md"),
                         PHASE_4 + "- [x] Joined: `joined`\n\n**Phase 4**\n\n- [x] Text: `text`\n")

    def test_a_step_moves_with_the_parts_it_has_left(self):
        self.write(BEFORE)
        self.tidy()
        done = self.read().replace("- [ ] Slices", "- [x] Slices").replace("- [ ] Given", "- [x] Given")
        self.write(done.replace("- [ ] In random", "- [x] In random"))
        self.tidy()
        self.assertEqual(self.read("docs/roadmap/phase-4-part-1.md"), PHASE_4 + "- [x] Slices\n    - [x] Given back\n"
                         "    - [x] In random programs\n")

    def test_a_line_going_on_below_its_step_moves_with_it(self):
        self.write(BEFORE.replace("    - [x] Moved: `list-moves`\n", "    - [x] Moved,\n      and copied\n"))
        self.tidy()
        self.assertTrue(self.read("docs/roadmap/phase-4-part-1.md").endswith("- [x] Moved,\n  and copied\n"))
        self.assertNotIn("and copied", self.read())

    def test_links_are_written_from_the_new_folder(self):
        self.write(BEFORE.replace("- [x] Structs: `structs`", "- [x] [a](docs/x.md#y), [b](README.md), [c](https://d.e/f)"))
        self.tidy()
        self.assertIn("- [x] [a](../x.md#y), [b](../../README.md), [c](https://d.e/f)\n",
                      self.read("docs/roadmap/phase-4-part-1.md"))

    def test_links_in_the_path_too(self):
        self.write(BEFORE.replace("- [ ] Lists", "- [ ] Lists ([LISTS.md](docs/research/LISTS.md))"))
        self.tidy()
        self.assertIn("**Lists ([LISTS.md](../research/LISTS.md)) > Slices**\n", self.read("docs/roadmap/phase-4-part-1.md"))

    # `sum[T](a: T)` is code, not a link.
    def test_code_that_looks_like_a_link_stays(self):
        self.write(BEFORE.replace("- [x] Structs: `structs`", "- [x] `sum[T](a: T)` ([how](docs/x.md)), `[T](b: T)`"))
        self.tidy()
        self.assertIn("- [x] `sum[T](a: T)` ([how](../x.md)), `[T](b: T)`\n", self.read("docs/roadmap/phase-4-part-1.md"))


class NothingLost(RoadmapTest):
    # Every line but "Now", counted before and after, over the repo's own roadmap too.
    def assertNothingLost(self, before):
        self.write(before)
        self.assertEqual(self.tidy()[0], 0)
        moved = "".join(self.read(f"docs/roadmap/{name}") for name in self.finished_files())
        steps = re.compile(r"- \[[ x]\] .*")

        def words(text):
            return sorted(re.sub(r"\]\([^)]*\)", "]", step) for step in steps.findall(text))
        self.assertEqual(words(before), words(self.read() + moved))
        self.assertNotIn("- [x]", self.read())

    def test_every_step_is_kept_word_for_word(self):
        self.assertNothingLost(BEFORE)

    def test_the_repos_own_roadmap(self):
        text = (TOOLS_FOLDER.parent / "ROADMAP.md").read_text(encoding="utf-8")
        if "## Now\n" not in text:
            text = text.replace("## Phase 0", "## Now\n\n---\n\n## Phase 0", 1)
        self.assertNothingLost(text + "\n## Phase 99: Test\n\n- [x] Done here\n")

    # The script's own check, given a move that lost, changed or doubled a line.
    def test_a_move_losing_a_line_is_refused(self):
        lines = ["- [x] One", "    - [x] Two", "- [ ] Three"]
        roadmap.check_nothing_lost(lines, ["- [ ] Three"], ["- [x] One", "    - [x] Two"])
        for kept, moved in [(["- [ ] Three"], ["- [x] One"]),
                            (["- [ ] Three"], ["- [x] One", "    - [x] Too"]),
                            (["- [ ] Three"], ["- [x] One", "    - [x] Two", "- [x] One"]),
                            ([], ["- [x] One", "    - [x] Two"])]:
            with self.assertRaises(roadmap.RoadmapProblem):
                roadmap.check_nothing_lost(lines, kept, moved)

    def assertRefused(self, text, *parts):
        self.write(text)
        code, printed = self.tidy()
        self.assertEqual(code, 1)
        for part in parts:
            self.assertIn(part, printed)
        self.assertEqual(self.read(), text)
        self.assertFalse((self.root / "docs" / "roadmap").exists())

    def test_a_finished_step_with_an_open_part_is_told(self):
        self.assertRefused(BEFORE.replace("- [ ] Slices", "- [x] Slices"), "ROADMAP.md:23", "Given back")

    def test_a_finished_step_outside_every_phase_is_told(self):
        self.assertRefused(BEFORE + "- [x] Lost\n", "ROADMAP.md:37", "phase")

    def test_a_roadmap_without_now_is_told(self):
        self.assertRefused(BEFORE.replace("## Now", "## Then"), "## Now")


class Parts(RoadmapTest):
    # A full file is left as it is; the next steps start a part of their own, their path said again.
    def test_a_full_file_goes_on_in_a_new_part(self):
        full = PHASE_4 + "x" * roadmap.LOG_PART_KILOBYTES * 1024 + "\n"
        self.write(full, "docs/roadmap/phase-4-part-1.md")
        self.write(AFTER.replace("- [ ] Text", "    - [x] Joined: `joined`\n- [ ] Text"))
        self.tidy()
        self.assertEqual(self.read("docs/roadmap/phase-4-part-1.md"), full)
        part = self.read("docs/roadmap/phase-4-part-2.md")
        self.assertTrue(part.startswith("# Phase 4: finished steps, part 2\n"))
        self.assertTrue(part.endswith("\n\n**Lists**\n\n- [x] Joined: `joined`\n"))

    # The path above the steps counts too: here the step alone would fit, by a byte.
    def test_no_part_passes_its_budget(self):
        step = "- [x] Text\n"
        room = roadmap.LOG_PART_KILOBYTES * 1024 - len(PHASE_4.encode("utf-8")) - len(step) - 1
        self.write(PHASE_4 + "x" * (room - 1) + "\n", "docs/roadmap/phase-4-part-1.md")
        self.write(AFTER.replace("- [ ] Text", "- [x] Text"))
        self.tidy()
        self.assertEqual(self.finished_files(), ["phase-4-part-1.md", "phase-4-part-2.md"])

    # Part 10 comes after part 9, which sorting by name would turn round.
    def test_steps_are_added_to_the_last_part(self):
        for number in (2, 9, 10):
            self.write(f"part {number}\n", f"docs/roadmap/phase-4-part-{number}.md")
        self.write("first\n", "docs/roadmap/phase-4-part-1.md")
        self.write(AFTER.replace("- [ ] Text", "- [x] Text"))
        self.tidy()
        self.assertEqual(self.read("docs/roadmap/phase-4-part-9.md"), "part 9\n")
        self.assertIn("- [x] Text", self.read("docs/roadmap/phase-4-part-10.md"))


class Now(RoadmapTest):
    def test_the_next_step_at_the_top_has_no_path(self):
        self.write("## Now\n\n---\n\n## Phase 5: Errors\n\n- [ ] `try`\n")
        self.tidy()
        self.assertEqual(self.read(), "## Now\n\n- **Phase:** 5: Errors\n- **Next:** `try`\n\n---\n\n"
                         "## Phase 5: Errors\n\n- [ ] `try`\n")

    def test_the_step_after_may_be_in_the_next_phase(self):
        self.write("## Now\n\n## Phase 4: Lists\n\n- [ ] Text\n\n## Phase 5: Errors\n\n- [ ] `try`\n")
        self.tidy()
        self.assertIn("- **Phase:** 4: Lists\n- **Next:** Text\n- **Then:** `try`\n\n## Phase 4", self.read())

    def test_nothing_open(self):
        self.write("## Now\n\n---\n\n## Phase 5: Errors\n")
        self.tidy()
        self.assertEqual(self.read(), "## Now\n\nEvery step is finished.\n\n---\n\n## Phase 5: Errors\n")


# What the merge hook asks of a branch's roadmap (tools/hooks/claude_hooks.py).
class Untidied(unittest.TestCase):
    def test_a_tidied_roadmap_passes(self):
        self.assertIsNone(roadmap.untidied(AFTER))
        # As git's output is read, without its last line break.
        self.assertIsNone(roadmap.untidied(AFTER.rstrip()))

    def test_finished_steps_left_are_counted_and_the_first_named(self):
        text = AFTER.replace("- [ ] Text\n", "- [ ] Text\n    - [x] Built: `text`\n    - [x] Printed\n")
        reason = roadmap.untidied(text)
        line = text.split("\n").index("    - [x] Built: `text`") + 1
        self.assertIn("2 finished", reason)
        self.assertIn(f"line {line}: Built: `text`", reason)

    def test_now_out_of_date_is_told(self):
        for text in [AFTER.replace("- **Next:** Given back\n", "- **Next:** Printed\n"),
                     AFTER.replace("        - [ ] Given back\n", "")]:
            self.assertNotEqual(text, AFTER)
            self.assertIn('"Now"', roadmap.untidied(text))

    def test_a_roadmap_without_now_is_told(self):
        self.assertIn("## Now", roadmap.untidied("# Roadmap\n\n- [ ] A step\n"))


if __name__ == "__main__":
    # The report on stdout: PowerShell 5.1 wraps a program's stderr in error records, which clutter the suite's log.
    unittest.main(testRunner=unittest.TextTestRunner(stream=sys.stdout))
