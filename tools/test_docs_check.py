"""Tests of tools/docs_check.py, the checks that keep the docs true and small.

Run from the repo root: python -I tools/test_docs_check.py (docs/architecture/docs-check.md)
"""

import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS_FOLDER = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS_FOLDER))

import docs_check  # noqa: E402


# Each test builds a small repo of its own in a temporary folder: {relative path: text}.
class FakeRepo:
    def __init__(self, files):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        for path, text in files.items():
            self.write(path, text)

    def write(self, path, text):
        file = self.root / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(text, encoding="utf-8", newline="\n")

    def close(self):
        self.folder.cleanup()


class RepoTest(unittest.TestCase):
    def repo(self, files):
        repo = FakeRepo(files)
        self.addCleanup(repo.close)
        return repo.root

    def assertOneProblem(self, problems, *parts):
        self.assertEqual(len(problems), 1, problems)
        for part in parts:
            self.assertIn(part, problems[0])


class Budgets(RepoTest):
    def test_files_at_their_budget_pass(self):
        root = self.repo({
            "CLAUDE.md": "x" * 8 * 1024,
            ".claude/rules/docs.md": "x" * 4 * 1024,
            ".claude/rules/caracal.md": "x" * 4 * 1024,
            ".claude/cheatsheets/numbers.md": "x" * 4 * 1024,
            ".claude/skills/drive/SKILL.md": "x" * 4 * 1024,
            "src/html/CLAUDE.md": "x" * 4 * 1024,
            "README.md": "x" * 20 * 1024,
            "docs/architecture/base.md": "x" * 20 * 1024,
            "docs/research/PLAN.md": "x" * 20 * 1024,
            "docs/DESIGN.md": "x" * 20 * 1024,
            "docs/design/syntax.md": "x" * 20 * 1024,
            "docs/BUILDLOG.md": "x" * 30 * 1024,
            "docs/buildlog/phase-01.md": "x" * 30 * 1024,
            "docs/roadmap/phase-1.md": "x" * 30 * 1024,
        })
        self.assertEqual(docs_check.check_budgets(root), [])

    def test_each_kind_of_file_one_byte_over_is_named(self):
        cases = {
            "CLAUDE.md": 8,
            ".claude/rules/docs.md": 4,
            ".claude/rules/caracal.md": 4,
            ".claude/cheatsheets/numbers.md": 4,
            ".claude/skills/drive/SKILL.md": 4,
            "src/html/CLAUDE.md": 4,
            "README.md": 20,
            "docs/architecture/base.md": 20,
            "docs/research/PLAN.md": 20,
            "docs/DESIGN.md": 20,
            "docs/design/syntax.md": 20,
            "docs/BUILDLOG.md": 30,
            "docs/buildlog/phase-01.md": 30,
            "docs/roadmap/phase-1.md": 30,
        }
        for path, kilobytes in cases.items():
            with self.subTest(path=path):
                root = self.repo({path: "x" * (kilobytes * 1024 + 1)})
                self.assertOneProblem(docs_check.check_budgets(root), path, f"{kilobytes} KB")


class RuleLines(RepoTest):
    def test_a_wall_of_prose_in_a_rule_file_is_named_with_its_line(self):
        root = self.repo({".claude/rules/docs.md": "# Docs\n\n" + "word " * 81 + "\n"})
        self.assertOneProblem(docs_check.check_rule_lines(root), ".claude/rules/docs.md:3")

    def test_table_rows_and_code_blocks_may_be_long(self):
        long = "x" * 500
        root = self.repo({"CLAUDE.md": f"| {long} |\n```\n{long}\n```\n" + "short line\n"})
        self.assertEqual(docs_check.check_rule_lines(root), [])

    def test_a_cheat_sheet_is_read_as_rules(self):
        root = self.repo({".claude/cheatsheets/numbers.md": "# Numbers\n\n" + "word " * 81 + "\n"})
        self.assertOneProblem(docs_check.check_rule_lines(root), ".claude/cheatsheets/numbers.md:3")

    def test_only_files_claude_reads_as_rules_are_checked(self):
        root = self.repo({"docs/architecture/base.md": "word " * 100 + "\n"})
        self.assertEqual(docs_check.check_rule_lines(root), [])


class RoadmapSteps(RepoTest):
    def test_a_long_step_is_named_with_its_line(self):
        root = self.repo({"ROADMAP.md": "# Roadmap\n\n- [ ] " + "x" * 121 + "\n- [x] short\n"})
        self.assertOneProblem(docs_check.check_roadmap_steps(root), "ROADMAP.md:3", "121")

    def test_a_step_of_120_characters_passes(self):
        root = self.repo({"ROADMAP.md": "- [ ] " + "x" * 120 + "\n"})
        self.assertEqual(docs_check.check_roadmap_steps(root), [])

    def test_code_and_link_targets_do_not_count(self):
        step = "x" * 100 + " `" + "a" * 50 + "` [plan](" + "docs/" * 20 + ")"
        root = self.repo({"ROADMAP.md": "- [ ] " + step + "\n"})
        self.assertEqual(docs_check.check_roadmap_steps(root), [])

    def test_substeps_are_steps_too(self):
        root = self.repo({"ROADMAP.md": "- [ ] Step\n  - [ ] 1. " + "x" * 120 + "\n"})
        self.assertOneProblem(docs_check.check_roadmap_steps(root), "ROADMAP.md:2")

    def test_other_lines_are_not_steps(self):
        root = self.repo({"ROADMAP.md": "Milestone: " + "x" * 200 + "\n- plain bullet " + "x" * 200 + "\n"})
        self.assertEqual(docs_check.check_roadmap_steps(root), [])


class CheatSheets(RepoTest):
    def test_each_sheet_linked_from_the_index_passes(self):
        root = self.repo({".claude/rules/caracal.md": "| Numbers | [numbers](../cheatsheets/numbers.md) |\n",
                          ".claude/cheatsheets/numbers.md": "# Numbers\n"})
        self.assertEqual(docs_check.check_cheat_sheets(root), [])

    def test_a_sheet_the_index_does_not_link_is_named(self):
        root = self.repo({".claude/rules/caracal.md": "| Numbers | [numbers](../cheatsheets/numbers.md) |\n",
                          ".claude/cheatsheets/numbers.md": "# Numbers\n",
                          ".claude/cheatsheets/lists.md": "# Lists\n"})
        self.assertOneProblem(docs_check.check_cheat_sheets(root), ".claude/rules/caracal.md",
                              ".claude/cheatsheets/lists.md")


# Small stand-ins for the compiler's own lists, written as those are.
TAKEN_NAME_SOURCES = {
    "src/lex/keywords.cpp": """
    Keyword{.text = "if", .kind = TokenKind::ifKeyword},
    Keyword{.text = "by", .kind = TokenKind::byKeyword},
""",
    "src/check/context.cpp": """
    reportHelp({.text = "take out", .fix = {}});
        {.text = "len", .kind = BindingKind::length},
        {.text = "\\U000003C0", .kind = BindingKind::pi},
    words.push_back(
        {.text = "List", .kind = BindingKind::box, .id = 1});
""",
    "src/check/maths.cpp": """
    MathsName{.text = "round", .function = MathsFunction::round},
""",
    "src/program/types.h": """
    constexpr std::string_view numberNames[] = {"i8", "f64"};
    if (type == Type::boolean) {
        return "bool";
    }
""",
}

KEYWORDS_LINE = "**Keywords:** `if by`, all reserved.\n"
BUILT_IN_LINE = "**Built in:** `len \u03c0 List round i8 f64 bool`, never a name.\n"


class TakenNames(RepoTest):
    def problems(self, sheet, **changed):
        sources = {**TAKEN_NAME_SOURCES, **changed.get("sources", {})}
        return docs_check.check_taken_names(self.repo({**sources, ".claude/cheatsheets/syntax.md": sheet}))

    def test_the_compilers_names_all_on_the_sheet_pass(self):
        self.assertEqual(self.problems(KEYWORDS_LINE + "\n" + BUILT_IN_LINE), [])

    def test_a_keyword_the_sheet_leaves_out_is_named(self):
        self.assertOneProblem(self.problems("**Keywords:** `if`\n" + BUILT_IN_LINE),
                              ".claude/cheatsheets/syntax.md", "Keywords", "leaves out `by`")

    def test_each_built_in_name_the_sheet_leaves_out_is_named(self):
        problems = self.problems(KEYWORDS_LINE + "**Built in:** `len`\n")
        self.assertEqual([problem.split("leaves out ")[1].split(",")[0] for problem in problems],
                         ["`\u03c0`", "`List`", "`round`", "`i8`", "`f64`", "`bool`"])

    def test_a_name_the_compiler_no_longer_takes_is_named(self):
        self.assertOneProblem(self.problems("**Keywords:** `if by until`\n" + BUILT_IN_LINE), "`until`", "no longer")

    def test_a_sheet_without_the_line_is_told(self):
        self.assertOneProblem(self.problems(BUILT_IN_LINE), ".claude/cheatsheets/syntax.md", "no line", "Keywords")

    # A list written another way would be read as empty, and the check would pass on nothing.
    def test_a_source_giving_no_names_is_told(self):
        problems = self.problems(KEYWORDS_LINE + "**Built in:** `len \u03c0 List i8 f64 bool`\n",
                                 sources={"src/check/maths.cpp": "constexpr int maths = 0;\n"})
        self.assertOneProblem(problems, "src/check/maths.cpp", "no names found")

    def test_a_repo_without_the_compiler_passes(self):
        self.assertEqual(docs_check.check_taken_names(self.repo({"README.md": "# A\n"})), [])


class LessonLinks(RepoTest):
    def test_each_lesson_ending_on_a_link_to_the_next_passes(self):
        root = self.repo({"docs/learn/01-a.md": "# A\n\nText.\n\n**Next:** [B](02-b.md)\n",
                          "docs/learn/02-b.md": "# B\n\nThe last lesson needs no link.\n"})
        self.assertEqual(docs_check.check_lesson_links(root), [])

    def test_a_lesson_not_ending_on_the_next_ones_link_is_named(self):
        root = self.repo({"docs/learn/01-a.md": "# A\n\n**Next:** [B](02-b.md)\n\nMore text.\n",
                          "docs/learn/02-b.md": "# B\n\n**Next:** [C](03-c.md)\n",
                          "docs/learn/03-c.md": "# C\n"})
        self.assertOneProblem(docs_check.check_lesson_links(root), "docs/learn/01-a.md", "02-b.md")

    def test_a_lesson_the_readme_does_not_link_is_named(self):
        root = self.repo({"README.md": "1. [A](docs/learn/01-a.md)\n",
                          "docs/learn/01-a.md": "# A\n", "docs/learn/02-b.md": "# B\n"})
        self.assertOneProblem(docs_check.check_readme_lessons(root), "README.md", "docs/learn/02-b.md")

    def test_a_readme_linking_every_lesson_passes(self):
        root = self.repo({"README.md": "1. [A](docs/learn/01-a.md)\n", "docs/learn/01-a.md": "# A\n"})
        self.assertEqual(docs_check.check_readme_lessons(root), [])

    def test_a_link_to_the_wrong_lesson_is_named(self):
        root = self.repo({"docs/learn/01-a.md": "# A\n\n**Next:** [C](03-c.md)\n",
                          "docs/learn/02-b.md": "# B\n\n**Next:** [C](03-c.md)\n",
                          "docs/learn/03-c.md": "# C\n"})
        self.assertOneProblem(docs_check.check_lesson_links(root), "docs/learn/01-a.md", "02-b.md")


class Paths(RepoTest):
    def test_paths_that_exist_pass(self):
        root = self.repo({
            "CLAUDE.md": "See `tools/check.py`, `src/base/`, `base/utf8.h`, `base/utf8` and `utf8.cpp`.\n",
            "tools/check.py": "",
            "src/base/utf8.h": "",
            "src/base/utf8.cpp": "",
        })
        self.assertEqual(docs_check.check_paths(root), [])

    def test_a_missing_path_is_named_with_its_doc(self):
        root = self.repo({"docs/architecture/a.md": "Covers: `src/a/`\n\nRead `tools/gone.py`.\n"})
        problems = docs_check.check_paths(root)
        self.assertEqual(len(problems), 2, problems)
        self.assertIn("docs/architecture/a.md:3: `tools/gone.py`", problems[1])

    def test_a_missing_bare_file_name_is_named(self):
        root = self.repo({"README.md": "Run `gone.ps1`.\n"})
        self.assertOneProblem(docs_check.check_paths(root), "README.md:1", "`gone.ps1`")

    # Placeholders, wildcards, commands, flags, Windows paths, links, build outputs and other names are not paths.
    def test_things_that_are_not_repo_paths_are_skipped(self):
        spans = ["docs/<name>.md", "*.md", "-Build", "tests.exe utf8", r"E:\Code", "https://a.org/b",
                 "build/release/tests.exe", "tests.exe", "test_times.txt", ".gitattributes", "std::u32string",
                 "~/.caracal-private.txt", "//", "/", "..<"]
        root = self.repo({"CLAUDE.md": " ".join(f"`{span}`" for span in spans) + "\n"})
        self.assertEqual(docs_check.check_paths(root), [])

    # The hooks write their page themselves, git-ignored: no doc of ours, and named by docs before it exists.
    def test_the_hooks_page_is_no_doc_but_may_be_named(self):
        root = self.repo({
            "CLAUDE.md": "The counts are in `hook-log/counts.md`.\n",
            "hook-log/counts.md": "Ran `src/gone.cpp`.\n",
        })
        self.assertEqual(docs_check.check_paths(root), [])
        (root / "hook-log" / "counts.md").unlink()
        self.assertEqual(docs_check.check_paths(root), [])

    def test_plans_history_and_research_may_name_what_does_not_exist_yet(self):
        root = self.repo({
            "ROADMAP.md": "- [ ] `src/html/tokenizer.cpp`\n",
            "docs/BUILDLOG.md": "`src/old.cpp` was dropped.\n",
            "docs/research/PLAN.md": "`src/js/` later.\n",
        })
        self.assertEqual(docs_check.check_paths(root), [])

    def test_code_blocks_are_skipped(self):
        root = self.repo({"CLAUDE.md": "```\n`src/example.cpp`\n```\n"})
        self.assertEqual(docs_check.check_paths(root), [])

    # The layout table is the plan for src/: its folders may be named before they exist, but not files in them.
    def test_a_planned_folder_of_the_layout_may_be_named(self):
        root = self.repo({
            "docs/LAYOUT.md": "| 9 | `platform/` | Window |\n",
            "CLAUDE.md": "OS headers only in `platform/`, as in `platform/window.h`.\n",
        })
        self.assertOneProblem(docs_check.check_paths(root), "CLAUDE.md:1", "`platform/window.h`")


    # The folders the check itself reads may be named before they exist (Caracal has no code yet), not files in them.
    def test_the_checks_own_folders_may_be_named_before_they_exist(self):
        root = self.repo({"CLAUDE.md": "`src/`, `tests/`, `tools/`, `docs/buildlog/` and `src/gone.cpp`\n"})
        self.assertOneProblem(docs_check.check_paths(root), "CLAUDE.md:1", "`src/gone.cpp`")


class Index(RepoTest):
    def test_every_doc_listed_passes(self):
        root = self.repo({
            "docs/INDEX.md": "| [architecture/base.md](architecture/base.md) | Base |\n| [BUILDLOG.md](BUILDLOG.md) | Log |\n",
            "docs/architecture/base.md": "",
            "docs/BUILDLOG.md": "",
        })
        self.assertEqual(docs_check.check_index(root), [])

    def test_a_doc_missing_from_the_index_is_named(self):
        root = self.repo({"docs/INDEX.md": "# Docs index\n", "docs/architecture/base.md": ""})
        self.assertOneProblem(docs_check.check_index(root), "docs/architecture/base.md", "docs/INDEX.md")

    # Only a link lists a doc: its name in prose or code, or a link to another doc of the same name, does not.
    def test_a_doc_named_but_not_linked_is_missing(self):
        root = self.repo({
            "docs/INDEX.md": "`architecture/base.md`, architecture/base.md, [b](research/base.md)\n",
            "docs/architecture/base.md": "",
            "docs/research/base.md": "",
        })
        self.assertOneProblem(docs_check.check_index(root), "docs/architecture/base.md")


class Coverage(RepoTest):
    def test_code_under_a_covers_prefix_passes(self):
        root = self.repo({
            "docs/architecture/base.md": "# Base\n\nCovers: `src/base/`, `tests/`, `tools/check.py`\n",
            "src/base/utf8.cpp": "",
            "tests/test.h": "",
            "tools/check.py": "",
        })
        self.assertEqual(docs_check.check_coverage(root), [])

    def test_code_no_covers_line_claims_is_named(self):
        root = self.repo({
            "docs/architecture/base.md": "Covers: `src/base/`\n",
            "src/base/utf8.cpp": "",
            "src/html/tokenizer.cpp": "",
            "tools/check.py": "",
        })
        problems = docs_check.check_coverage(root)
        self.assertEqual(len(problems), 2, problems)
        self.assertIn("src/html/tokenizer.cpp", problems[0])
        self.assertIn("tools/check.py", problems[1])

    # Each prefix with the doc claiming it, which the hooks' docs reminder names.
    def test_covering_docs(self):
        root = self.repo({
            "docs/architecture/base.md": "Covers: `src/base/`\n",
            "docs/architecture/hooks.md": "# Hooks\n\nCovers: `tools/hooks/`, `.claude/settings.json`\n",
        })
        self.assertEqual(docs_check.covering_docs(root), {"src/base/": "docs/architecture/base.md",
                                                          "tools/hooks/": "docs/architecture/hooks.md",
                                                          ".claude/settings.json": "docs/architecture/hooks.md"})

    def test_only_the_covers_line_claims(self):
        root = self.repo({"docs/architecture/base.md": "Covers: `src/base/`\n\nSee `src/html/`.\n",
                          "src/html/tokenizer.cpp": ""})
        self.assertOneProblem(docs_check.check_coverage(root), "src/html/tokenizer.cpp")


LAYOUT = """# Source layout

| Layer | Folder | Holds |
|---|---|---|
| 0 | `base/` | Strings |
| 1 | `core/` | Settings |
| 1 | `unicode/` | Character data |
| 2 | `text/` | Fonts |
| 9 | `platform/` | Window |
| 11 | `app/` | main |
"""


class LayeredTest(RepoTest):
    def layered_repo(self, files):
        return self.repo({"docs/LAYOUT.md": LAYOUT, **files})


class Layers(LayeredTest):
    def test_includes_from_lower_layers_and_the_own_folder_pass(self):
        root = self.layered_repo({
            "src/text/font.cpp": '#include "text/font.h"\n#include "core/settings.h"\n#include "base/utf8.h"\n',
            "src/core/settings.h": "#include <vector>\n",
            "src/app/main.cpp": '#include "text/font.h"\n',
        })
        self.assertEqual(docs_check.check_layers(root), [])

    def test_an_include_from_a_higher_layer_is_named_with_its_line(self):
        root = self.layered_repo({"src/base/utf8.cpp": '#include "base/utf8.h"\n#include "core/settings.h"\n'})
        self.assertOneProblem(docs_check.check_layers(root), "src/base/utf8.cpp:2", "`core/settings.h`")

    def test_an_include_from_another_folder_of_the_same_layer_is_named(self):
        root = self.layered_repo({"src/core/settings.cpp": '#include "unicode/data.h"\n'})
        self.assertOneProblem(docs_check.check_layers(root), "src/core/settings.cpp:1", "`unicode/data.h`")

    def test_includes_must_name_their_folder_from_the_src_root(self):
        root = self.layered_repo({"src/core/settings.cpp": '#include "settings.h"\n#include "../base/utf8.h"\n'})
        problems = docs_check.check_layers(root)
        self.assertEqual(len(problems), 2, problems)
        self.assertIn("src/core/settings.cpp:1", problems[0])
        self.assertIn("src/core/settings.cpp:2", problems[1])
        self.assertIn("never ../", problems[1])

    def test_folders_missing_from_the_layout_are_named(self):
        root = self.layered_repo({"src/mystery/a.cpp": "", "src/core/b.cpp": '#include "nowhere/x.h"\n'})
        problems = docs_check.check_layers(root)
        self.assertEqual(len(problems), 2, problems)
        self.assertIn("src/core/b.cpp:1", problems[0])
        self.assertIn("src/mystery", problems[1])

    def test_commented_out_includes_are_not_includes(self):
        root = self.layered_repo({"src/base/utf8.cpp": '// #include "core/settings.h"\n'})
        self.assertEqual(docs_check.check_layers(root), [])


class OsClock(LayeredTest):
    # Only the clock interface's own files (base/clock.h and .cpp) may read the OS's clock; a file of the same name
    # elsewhere may not.
    def test_only_the_clock_interfaces_files_may_read_the_os_clock(self):
        root = self.layered_repo({
            "src/base/clock.h": "std::chrono::system_clock::time_point now() const;\n",
            "src/base/clock.cpp": "return std::chrono::system_clock::now();\n",
            "src/core/clock.cpp": "return std::chrono::system_clock::now();\n",
            "src/platform/command_pipe.cpp": "const ULONGLONG deadline = GetTickCount64();\n",
        })
        problems = docs_check.check_os_clock(root)
        self.assertEqual([problem.split(":")[0] for problem in problems],
                         ["src/core/clock.cpp", "src/platform/command_pipe.cpp"])

    # A window's beat is read by the program while it runs, never by the compiler; the rest of the runtime is held.
    def test_the_window_programs_carry_may_read_the_os_clock(self):
        root = self.layered_repo({
            "src/runtime/desktop_window.h": '{"kernel32.dll", "QueryPerformanceCounter"},\n',
            "src/runtime/desktop_window.cpp": "QueryPerformanceCounter(&ticks);\n",
            "src/runtime/power.cpp": "QueryPerformanceCounter(&ticks);\n",
        })
        problems = docs_check.check_os_clock(root)
        self.assertEqual([problem.split(":")[0] for problem in problems],
                         ["src/runtime/desktop_window.cpp", "src/runtime/power.cpp"])

    def test_each_way_of_reading_the_os_clock_elsewhere_is_named_with_its_line(self):
        root = self.layered_repo({"src/text/font.cpp": (
            "int a = 1;\n"
            "auto b = std::chrono::steady_clock::now();\n"
            "auto c = std::chrono::system_clock::now();\n"
            "auto d = std::chrono::high_resolution_clock::now();\n"
            "auto e = std::time(nullptr);\n"
            "auto f = time(NULL);\n"
            "auto g = GetTickCount64();\n"
            "QueryPerformanceCounter(&h);\n"
            "GetSystemTimeAsFileTime(&i);\n"
            "auto j = clock();\n")})
        problems = docs_check.check_os_clock(root)
        self.assertEqual([problem.split(":")[1] for problem in problems], [str(line) for line in range(2, 11)])
        self.assertIn("rule 9", problems[0])

    def test_comments_and_names_that_only_contain_clock_words_pass(self):
        root = self.layered_repo({"src/core/settings.cpp": (
            "// Read through core::Clock, never steady_clock.\n"
            "int timeout(int ticks);\n"
            "int stopClock();\n"
            "double runtime(int x);\n"
            "double r = runtime();\n"
            "int c = timer.clock();\n"
            "int d = page->time(0);\n"
            "const Clock& clock = fake;\n")})
        self.assertEqual(docs_check.check_os_clock(root), [])


# An error operand is made only by `Operand::broken`, which takes a receipt (docs/research/ERROR_RECEIPTS.md).
class ErrorOperands(LayeredTest):
    MAKER = ("struct Operand {\n"
             "    static Operand broken(diagnostics::Reported receipt, base::Span span) {\n"
             "        Operand operand = {.kind = OperandKind::error, .span = span};\n")

    def test_the_maker_alone_passes(self):
        root = self.layered_repo({"src/check/checker.h": self.MAKER, "src/check/body.cpp": (
            "if (value.kind == OperandKind::error || x.kind != OperandKind::error) {\n"
            "case OperandKind::error:\n"
            "std::ranges::contains(values, OperandKind::error, &Operand::kind);\n"
            "return Operand::broken(*receipt, span);\n")})
        self.assertEqual(docs_check.check_error_values(root), [])

    def test_any_other_making_is_named_with_its_line(self):
        root = self.layered_repo({"src/check/checker.h": self.MAKER, "src/check/body.cpp": (
            "int a = 1;\n"
            "return {.kind = OperandKind::error, .span = span};\n"
            "result.kind = OperandKind::error;\n"
            ".kind = known ? OperandKind::type : OperandKind::error,\n"
            "Operand value = {.kind=OperandKind::error};\n")})
        problems = docs_check.check_error_values(root)
        self.assertEqual([problem.split(":")[1] for problem in problems], ["2", "3", "4", "5"], problems)
        self.assertIn("Operand::broken", problems[0])

    # A second maker would be a way round the receipt.
    def test_making_elsewhere_in_the_makers_file_is_named(self):
        root = self.layered_repo({"src/check/checker.h": self.MAKER + "Operand first = {.kind = OperandKind::error};\n"})
        self.assertEqual(len(docs_check.check_error_values(root)), 1)

    # A comment may name it.
    def test_comments_pass(self):
        root = self.layered_repo({"src/check/checker.h": self.MAKER + "// kind = OperandKind::error is made here\n"})
        self.assertEqual(docs_check.check_error_values(root), [])

    # The whole check refuses it too, so a commit can't bring one in.
    def test_the_whole_check_refuses_it(self):
        root = self.layered_repo({"src/check/checker.h": self.MAKER, "src/check/body.cpp": (
            "result.kind = OperandKind::error;\n")})
        self.assertTrue(any("without a receipt" in problem for problem in docs_check.all_problems(root)))


# A type left unknown after a message is made only by `BrokenTypes::make`, from a cause. A type is a whole value,
# so any spelling of it is a making but a comparison and a `case`.
class ErrorTypes(LayeredTest):
    MAKER = ("program::Type BrokenTypes::make(ErrorCause cause) {\n"
             "    if (const auto* receipt = std::get_if<diagnostics::Reported>(&cause)) {\n"
             "        return program::Type::error;\n"
             "    }\n"
             "    return program::Type::unknown;\n")

    def test_the_maker_alone_passes(self):
        root = self.layered_repo({"src/check/broken_types.cpp": self.MAKER, "src/check/body.cpp": (
            "if (type == Type::error || other != program::Type::unknown) {\n"
            "case Type::error:\n"
            "case program::Type::unknown:\n"
            "// Type::error stands for a type written wrong\n")})
        self.assertEqual(docs_check.check_error_values(root), [])

    def test_any_other_making_is_named_with_its_line(self):
        root = self.layered_repo({"src/check/broken_types.cpp": self.MAKER, "src/check/body.cpp": (
            "int a = 1;\n"
            "return Type::error;\n"
            "types.push_back(program::Type::unknown);\n"
            "const Type type = broken ? Type::error : Type::i64;\n"
            "info.parameterTypes[field] = Type::unknown;\n")})
        problems = docs_check.check_error_values(root)
        self.assertEqual([problem.split(":")[1] for problem in problems], ["2", "3", "4", "5"], problems)
        self.assertIn("BrokenTypes::make", problems[0])

    # Each kind once in its maker; a second there is a way round it.
    def test_a_second_making_in_the_makers_file_is_named(self):
        root = self.layered_repo({"src/check/broken_types.cpp": self.MAKER + "Type spare = Type::error;\n"})
        self.assertEqual(len(docs_check.check_error_values(root)), 1)


# A broken name is made only by `Binding::broken`, which takes a receipt, as an error operand is.
class ErrorBindings(LayeredTest):
    MAKER = ("struct Binding {\n"
             "    static Binding broken(diagnostics::Reported receipt, base::Position definedAt) {\n"
             "        return {.kind = BindingKind::broken, .definedAt = definedAt, .reported = receipt};\n")

    def test_the_maker_alone_passes(self):
        root = self.layered_repo({"src/check/scopes.h": self.MAKER, "src/check/body.cpp": (
            "} else if (binding.kind != BindingKind::broken) {\n"
            "case BindingKind::broken:\n"
            "context.scopes.define(name, Binding::broken(receipt, span.start));\n")})
        self.assertEqual(docs_check.check_error_values(root), [])

    def test_any_other_making_is_named_with_its_line(self):
        root = self.layered_repo({"src/check/scopes.h": self.MAKER, "src/check/body.cpp": (
            "int a = 1;\n"
            "context.scopes.define(name, {.kind = BindingKind::broken, .definedAt = span.start});\n"
            ".kind = type == Type::nothing ? BindingKind::broken : BindingKind::type,\n")})
        problems = docs_check.check_error_values(root)
        self.assertEqual([problem.split(":")[1] for problem in problems], ["2", "3"], problems)
        self.assertIn("Binding::broken", problems[0])


TWELVE = "one two three four five six seven eight nine ten eleven twelve"


class Repeats(RepoTest):
    def test_twelve_words_in_two_docs_are_named_with_both_docs(self):
        root = self.repo({"README.md": f"Intro. {TWELVE}.\n", "docs/architecture/a.md": f"{TWELVE} and more\n"})
        self.assertOneProblem(docs_check.check_repeats(root), "README.md", "docs/architecture/a.md", TWELVE)

    def test_eleven_shared_words_pass(self):
        eleven = TWELVE.rsplit(" ", 1)[0]
        root = self.repo({"README.md": f"{eleven} x\n", "docs/architecture/a.md": f"{eleven} y\n"})
        self.assertEqual(docs_check.check_repeats(root), [])

    def test_case_punctuation_and_line_breaks_do_not_hide_a_repeat(self):
        shouted = TWELVE.upper().replace(" ", ", ", 3).replace("SEVEN ", "SEVEN\n")
        root = self.repo({"README.md": f"{TWELVE}\n", "docs/architecture/a.md": f"{shouted}\n"})
        self.assertEqual(len(docs_check.check_repeats(root)), 1)

    def test_a_pair_of_docs_is_named_once(self):
        thirteen = f"{TWELVE} thirteen fourteen"
        root = self.repo({"README.md": f"{thirteen}\n", "docs/architecture/a.md": f"{thirteen}\n"})
        self.assertEqual(len(docs_check.check_repeats(root)), 1)

    def test_each_pair_sharing_a_run_is_named(self):
        root = self.repo({"README.md": TWELVE, "docs/architecture/a.md": TWELVE, "docs/architecture/b.md": TWELVE})
        self.assertEqual(len(docs_check.check_repeats(root)), 2)

    def test_a_repeat_within_one_doc_passes(self):
        root = self.repo({"README.md": f"{TWELVE}\n\n{TWELVE}\n"})
        self.assertEqual(docs_check.check_repeats(root), [])

    def test_plans_history_research_and_code_blocks_may_repeat(self):
        root = self.repo({
            "docs/architecture/a.md": f"{TWELVE}\n```\nsome code {TWELVE}\n```\n",
            "ROADMAP.md": TWELVE,
            "docs/BUILDLOG.md": TWELVE,
            "docs/research/PLAN.md": TWELVE,
            "README.md": f"```\n{TWELVE}\n```\n",
        })
        self.assertEqual(docs_check.check_repeats(root), [])


class Report(RepoTest):
    def test_dates_in_current_docs_are_warned_of(self):
        root = self.repo({"README.md": "Built 2026-11-25.\nFixed on Nov 25.\n"})
        warnings = docs_check.docs_warnings(root)
        self.assertEqual(len(warnings), 2, warnings)
        self.assertIn("README.md:1", warnings[0])
        self.assertIn("README.md:2", warnings[1])

    # Caracal's decisions carry who made them and when (.claude/rules/docs.md): not history.
    def test_dates_on_the_users_decisions_are_not_warned_of(self):
        root = self.repo({"CLAUDE.md": "8. **Rule** (the user's rule, Dec 1 2026): x.\nThe user's choice, Dec 1 2026.\n"
                                       "(the user's choice, Nov 25, 2026)\nBuilt on Dec 1 2026.\n"})
        warnings = docs_check.docs_warnings(root)
        self.assertEqual(len(warnings), 1, warnings)
        self.assertIn("CLAUDE.md:4", warnings[0])

    def test_measurements_are_warned_of(self):
        root = self.repo({"README.md": "A frame takes 16 ms.\n"})
        self.assertEqual(len(docs_check.docs_warnings(root)), 1)

    def test_dates_in_code_in_code_blocks_or_in_history_are_not(self):
        root = self.repo({
            "README.md": "Run `--since 2026-11-25`.\n```\nNov 25\n```\n",
            "docs/BUILDLOG.md": "## Nov 25\n",
        })
        self.assertEqual(docs_check.docs_warnings(root), [])

    def test_names_the_code_has_pass(self):
        root = self.repo({
            "src/base/utf8.h": "class Utf8Decoder {\n    void decode();\n};\nint REPEATED_RUN_WORDS = 12;\n",
            "README.md": "`Utf8Decoder`, `Utf8Decoder::decode`, `decode()`, `RUN_WORDS`, `utf8`, `quit`, `make`\n",
        })
        self.assertEqual(docs_check.docs_warnings(root), [])

    # A span with spaces is code or a command (Caracal's `square(x: f64) := x^2`), not one name.
    def test_spans_with_spaces_are_not_names(self):
        root = self.repo({"README.md": "`square(x: f64) := x^2` and `f(x: Numeric) := 2 * x`\n"})
        self.assertEqual(docs_check.docs_warnings(root), [])

    def test_hex_numbers_are_not_names(self):
        root = self.repo({"README.md": "After `E0` the next byte is `A0`-`BF`; after `ED` it is `80`-`9F`.\n"})
        self.assertEqual(docs_check.docs_warnings(root), [])

    # The docs check's own tests hold made-up names as data; they are not code.
    def test_names_only_in_the_docs_checks_tests_are_missing(self):
        root = self.repo({"tools/test_docs_check.py": "OldDecoder = 1\n", "README.md": "`OldDecoder`\n"})
        self.assertEqual(len(docs_check.docs_warnings(root)), 1)

    def test_a_name_of_several_missing_parts_is_warned_of_once(self):
        root = self.repo({"README.md": "`CommandRegistry::execute`\n"})
        self.assertEqual(len(docs_check.docs_warnings(root)), 1)

    def test_a_name_the_code_no_longer_has_is_warned_of_once(self):
        root = self.repo({
            "src/base/utf8.h": "class Utf8Decoder {};\n",
            "README.md": "`OldDecoder` and `OldDecoder` and `Utf8Decoder::gone`\n",
        })
        warnings = docs_check.docs_warnings(root)
        self.assertEqual(len(warnings), 2, warnings)
        self.assertIn("`OldDecoder`", warnings[0])
        self.assertIn("`Utf8Decoder::gone`", warnings[1])

    def test_the_report_prints_warnings_and_never_fails(self):
        root = self.repo({"README.md": "Built 2026-11-25.\n", "CLAUDE.md": "x\n" * 5000})
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            code = docs_check.main(["--report"], root)
        self.assertEqual(code, 0)
        self.assertIn("README.md:1", output.getvalue())
        self.assertIn("1 docs warnings", output.getvalue())

    def test_the_check_fails_on_problems_and_ignores_warnings(self):
        root = self.repo({"README.md": "Built 2026-11-25.\n", "CLAUDE.md": "x\n" * 5000})
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            code = docs_check.main([], root)
        self.assertEqual(code, 1)
        self.assertIn("CLAUDE.md", output.getvalue())
        self.assertNotIn("2026-11-25", output.getvalue())


# The forms tools/move_syntax.py moved, refused wherever it looks.
class OldForms(RepoTest):
    def test_an_old_form_is_named_with_its_file_and_line(self):
        root = self.repo({
            "docs/design/loops.md": "# Loops\n\n```\nx := 1\nwhile x < 3:\n    x += 1\n```\n",
            "examples/ball.car": "stop(b: mut Ball) := b.speed = 0\n",
            "tests/ball_test.cpp": 'const char* text = "if x > 0:\\n    print(x)\\n";\n',
        })
        problems = docs_check.check_old_forms(root)
        self.assertEqual(len(problems), 3, problems)
        found = "\n".join(problems)
        self.assertIn("docs/design/loops.md:5: an old form: while x < 3:", found)
        self.assertIn("examples/ball.car:1: an old form: stop(b: mut Ball)", found)
        self.assertIn("tests/ball_test.cpp:1: an old form:", found)

    def test_new_forms_prose_marked_lines_and_research_pass(self):
        root = self.repo({
            "docs/design/loops.md": "`x: mut T` was the old one.\n\n```\nwhile x < 3 do\n    f(mut x)\n```\n",
            "examples/ball.car": "stop(b: mut Ball) := b.speed = 0  # old form\n",
            "docs/research/LOOPS.md": "```\nwhile x < 3:\n```\n",
        })
        self.assertEqual(docs_check.check_old_forms(root), [])

    def test_the_whole_check_refuses_one(self):
        root = self.repo({"examples/ball.car": "stop(b: mut Ball) := b.speed = 0\n"})
        self.assertTrue(any("an old form" in problem for problem in docs_check.all_problems(root)))


class WholeRun(RepoTest):
    def test_a_clean_repo_has_no_problems(self):
        root = self.repo({"CLAUDE.md": "# Rules\n\nShort.\n", "ROADMAP.md": "- [ ] A step\n"})
        self.assertEqual(docs_check.all_problems(root), [])

    def test_problems_from_every_check_are_gathered(self):
        root = self.repo({"CLAUDE.md": "short line\n" * 900, "ROADMAP.md": "- [ ] " + "x" * 200 + "\n"})
        self.assertEqual(len(docs_check.all_problems(root)), 2)


# A mistake at 3 asks the user for a fix (MISTAKES.md); one still undecided is shown every session until answered. An
# answer holds for the count it was given at: each case after it asks again (the user's rule, Dec 17 2026).
class UndecidedMistakes(RepoTest):
    MISTAKES = ("# Mistakes\n\n- A rule naming the user approved, outside the table.\n\n"
                "| Mistake | Count | Last | What prevents it |\n"
                "|---|---|---|---|\n"
                "| Proposed only | 3 | Dec 9 2026 | At 3, proposed: a hook |\n"
                "| Approved | 3 | Dec 8 2026 | At 3 the user approved: a tool |\n"
                "| Declined | 4 | Dec 8 2026 | At 4 the user declined: rare enough |\n"
                "| Below the mark | 2 | Dec 8 2026 | Read first |\n"
                "| Far past it | 12 | Dec 9 2026 | Nothing yet |\n"
                "| Grown past its fix | 5 | Dec 9 2026 | At 3 the user approved: a hook; what's left is rare |\n"
                "| Answered twice | 10 | Dec 9 2026 | at 3 the user approved: a tool; at 10 the user declined: enough |\n"
                "| Answered after | 4 | Dec 9 2026 | a hook (the user approved at 4, Dec 9 2026) |\n"
                "| Chose | 5 | Dec 9 2026 | At 5 the user chose a test |\n")

    def test_lines_with_cases_since_the_users_last_answer_are_found(self):
        root = self.repo({"docs/MISTAKES.md": self.MISTAKES})
        found = docs_check.undecided_mistakes(root)
        self.assertEqual(len(found), 3, found)
        self.assertIn("docs/MISTAKES.md:7", found[0])
        self.assertIn("Proposed only", found[0])
        self.assertIn("docs/MISTAKES.md:11", found[1])
        self.assertIn("count 12", found[1])
        self.assertIn("docs/MISTAKES.md:12", found[2])
        self.assertIn("count 5, last answered at 3", found[2])

    def test_no_mistakes_file_finds_none(self):
        self.assertEqual(docs_check.undecided_mistakes(self.repo({"README.md": "x\n"})), [])

    def test_the_report_names_them(self):
        root = self.repo({"docs/MISTAKES.md": self.MISTAKES})
        with contextlib.redirect_stdout(io.StringIO()) as output:
            docs_check.main(["--report"], root)
        self.assertIn("Proposed only", output.getvalue())


class MistakeFixNames(RepoTest):
    ROADMAP = ("# Roadmap\n\n"
               "- [x] A mistake at 3: a hook against it (hooks.md): `named-fix`\n"
               "- [x] A mistake at count: one in the fixed file: `fixed-fix`\n"
               "    - [x] A mistake at 4: a substep's fix: `lost-fix`\n"
               "- [ ] A mistake at 5: not built yet: `planned-fix`\n"
               "- [x] Lists grow: `growing-lists`\n")
    MISTAKES = "| Mistake | Count | Last | What |\n|---|---|---|---|\n| One | 3 | Dec 9 2026 | at 3 the user approved (`named-fix`) |\n"
    FIXED = "| Mistake | Count | Last | What |\n|---|---|---|---|\n| Two | 4 | Dec 9 2026 | a hook (`fixed-fix`) |\n"

    # A ticked mistake fix whose branch no row of either file names: its answer may never have been written in.
    def test_a_fix_no_row_names_is_a_problem(self):
        root = self.repo({"ROADMAP.md": self.ROADMAP, "docs/MISTAKES.md": self.MISTAKES,
                          "docs/MISTAKES_FIXED.md": self.FIXED})
        self.assertOneProblem(docs_check.check_mistake_fix_names(root), "ROADMAP.md:5", "`lost-fix`")

    # Finished steps leave ROADMAP.md for their phase's file, where most ticked fixes stand.
    def test_a_fix_among_the_finished_steps_is_read_too(self):
        root = self.repo({"ROADMAP.md": "# Roadmap\n", "docs/MISTAKES.md": self.MISTAKES,
                          "docs/MISTAKES_FIXED.md": self.FIXED, "docs/roadmap/phase-1.md": self.ROADMAP,
                          "docs/roadmap/phase-4-part-2.md": "- [x] A mistake at 6: another: `second-lost`\n"})
        problems = docs_check.check_mistake_fix_names(root)
        self.assertEqual(len(problems), 2, problems)
        self.assertIn("docs/roadmap/phase-1.md:5", problems[0])
        self.assertIn("`lost-fix`", problems[0])
        self.assertIn("docs/roadmap/phase-4-part-2.md:1", problems[1])

    def test_named_fixes_pass(self):
        roadmap = self.ROADMAP.replace("    - [x] A mistake at 4: a substep's fix: `lost-fix`\n", "")
        root = self.repo({"ROADMAP.md": roadmap, "docs/MISTAKES.md": self.MISTAKES, "docs/MISTAKES_FIXED.md": self.FIXED})
        self.assertEqual(docs_check.check_mistake_fix_names(root), [])

    def test_it_runs_with_the_other_checks(self):
        root = self.repo({"ROADMAP.md": self.ROADMAP, "docs/MISTAKES.md": self.MISTAKES,
                          "docs/MISTAKES_FIXED.md": self.FIXED})
        self.assertTrue(any("`lost-fix`" in problem for problem in docs_check.all_problems(root)))


if __name__ == "__main__":
    # The report on stdout: PowerShell 5.1 wraps a program's stderr in error records, which clutter the suite's log.
    unittest.main(testRunner=unittest.TextTestRunner(stream=sys.stdout))
