"""Tests of tools/move_syntax.py: python -I -B tools/test_move_syntax.py"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import move_syntax  # noqa: E402

HEADERS = {"headers"}
PARAMETERS = {"parameters"}
BOTH = {"headers", "parameters"}


def car(text, parts=HEADERS):
    return move_syntax.move_text(text, "car", parts)[0]


class HeaderTest(unittest.TestCase):
    def test_if_and_elif_end_with_then(self):
        self.assertEqual(car("if speed > 10:\n    brake()\nelif speed > 5:\n    coast()\n"),
                         "if speed > 10 then\n    brake()\nelif speed > 5 then\n    coast()\n")

    def test_loops_end_with_do(self):
        self.assertEqual(car("for p in mut ps:\n    p.age += dt\nwhile y >= 0:\n    step()\n"),
                         "for p in mut ps do\n    p.age += dt\nwhile y >= 0 do\n    step()\n")

    def test_else_except_and_test_end_bare(self):
        self.assertEqual(car("else:\n    x = 1\nexcept FileNotFound:\n    x = 2\ntest \"a ball falls\":\n    f()\n"),
                         "else\n    x = 1\nexcept FileNotFound\n    x = 2\ntest \"a ball falls\"\n    f()\n")

    def test_try_opening_a_block_becomes_attempt(self):
        self.assertEqual(car("try:\n    s := try load(\"a\")\n"), "attempt\n    s := try load(\"a\")\n")

    def test_a_body_on_the_line_stays_on_it(self):
        self.assertEqual(car("if n < 2: return n\nelse: return 0\nfor p in ps: p.age += dt\n"),
                         "if n < 2 then return n\nelse return 0\nfor p in ps do p.age += dt\n")

    def test_a_body_defining_a_name_keeps_its_colon(self):
        self.assertEqual(car("if hot: fans := 2\nif hot: x: f64 = 2\n"),
                         "if hot then fans := 2\nif hot then x: f64 = 2\n")

    def test_a_comment_after_the_colon_stays(self):
        self.assertEqual(car("if hot:  # too warm: cool it\n"), "if hot then  # too warm: cool it\n")

    def test_a_colon_in_a_string_or_brackets_is_not_the_header_s(self):
        self.assertEqual(car("if name == \"a:b\":\n"), "if name == \"a:b\" then\n")
        self.assertEqual(car("for p in pick(f(x: 1)):\n"), "for p in pick(f(x: 1)) do\n")

    def test_a_header_over_two_lines(self):
        self.assertEqual(car("if speed > 10 and\n        ready:\n    brake()\n"),
                         "if speed > 10 and\n        ready then\n    brake()\n")
        self.assertEqual(car("while (a +\n        b) > 0:\n    step()\n"), "while (a +\n        b) > 0 do\n    step()\n")

    def test_the_new_form_is_left_alone(self):
        text = "if hot then\n    f()\nelse\n    g()\nfans := if hot then 2 else 0\nfor p in ps do p.age += dt\n"
        self.assertEqual(car(text), text)

    def test_a_value_choice_is_not_a_header(self):
        text = "sign(x) :=\n    if x > 0 then 1\n    else if x == 0 then 0\n    else -1\n"
        self.assertEqual(car(text), text)

    def test_a_line_marked_old_form_is_kept(self):
        text = "if hot:  # old form\n    f()\n"
        self.assertEqual(car(text), text)

    def test_a_body_after_except_or_test_is_a_problem(self):
        text, problems = move_syntax.move_text("except FileNotFound: return 0\n", "car", HEADERS)
        self.assertEqual(text, "except FileNotFound: return 0\n")
        self.assertEqual([line for line, _ in problems], [1])

    def test_a_keyword_s_spelling_inside_other_text_is_no_header(self):
        text = "test: f64 = 2.0\ntest.car:2:1: error\nelse.x: 1\nformat: x\n"
        self.assertEqual(car(text), text)

    def test_the_indent_is_kept(self):
        self.assertEqual(car("f() :=\n    for i in 0 ..< 3:\n        if i > 1:\n            print(i)\n"),
                         "f() :=\n    for i in 0 ..< 3 do\n        if i > 1 then\n            print(i)\n")

    def test_crlf_lines_keep_their_ending(self):
        self.assertEqual(car("if a:\r\n    f()\r\n"), "if a then\r\n    f()\r\n")


class ParameterTest(unittest.TestCase):
    def test_mut_and_keep_go_before_the_name(self):
        self.assertEqual(car("bump(p: mut Point, mesh: keep Mesh) :=\n", PARAMETERS),
                         "bump(mut p: Point, keep mesh: Mesh) :=\n")

    def test_a_word_alone_after_the_colon(self):
        self.assertEqual(car("hit(self: mut, dt) :=\nfall(ball: mut, dt) := ball.y -= dt\n", PARAMETERS),
                         "hit(mut self, dt) :=\nfall(mut ball, dt) := ball.y -= dt\n")

    def test_a_default_stays(self):
        self.assertEqual(car("f(x: mut = 3, xs: keep List[f64] = []) :=\n", PARAMETERS),
                         "f(mut x = 3, keep xs: List[f64] = []) :=\n")

    # `f: keep List[f64] -> i64`: `f` keeps its list. `keep f: …` would keep `f` itself.
    def test_a_function_type_s_keep_stays(self):
        text = "apply(f: keep List[f64] -> i64, n: i64) :=\npair(f: keep List[(f64, f64)] -> i64) -> i64 :=\n"
        moved, problems = move_syntax.move_text(text, "car", PARAMETERS)
        self.assertEqual((moved, problems), (text, []))

    # `step: mut List[f64] -> nothing`: `step` may change its list (function-values.md, Dec 17 2026).
    def test_a_function_type_s_mut_stays(self):
        text = "run(step: mut List[f64] -> nothing, mut ps: List[f64]) :=\n"
        moved, problems = move_syntax.move_text(text, "car", PARAMETERS)
        self.assertEqual((moved, problems), (text, []))
        self.assertEqual(move_syntax.old_forms(text, "car"), [])

    def test_an_arrow_after_the_parameter_is_not_its_type_s(self):
        self.assertEqual(car("size(xs: keep List[f64]) -> i64 :=\nuse(xs: keep List[f64], f: f64 -> f64) :=\n",
                             PARAMETERS),
                         "size(keep xs: List[f64]) -> i64 :=\nuse(keep xs: List[f64], f: f64 -> f64) :=\n")

    def test_a_loop_s_mut_and_a_field_s_type_stay(self):
        text = "for p in mut ps do\n    p.age += dt\nNode := struct\n    parent: weak Node\n"
        self.assertEqual(car(text, PARAMETERS), text)

    def test_a_word_left_after_the_colon_is_a_problem(self):
        text, problems = move_syntax.move_text("f(x: keep mut f64) :=\n", "car", PARAMETERS)
        self.assertEqual(text, "f(keep x: mut f64) :=\n")
        self.assertEqual([line for line, _ in problems], [1])

    def test_headers_alone_leave_parameters(self):
        self.assertEqual(car("for p in ps:\n    hit(p: mut) := 1\n"), "for p in ps do\n    hit(p: mut) := 1\n")

    def test_parameters_alone_leave_headers(self):
        self.assertEqual(car("if hot:\n", PARAMETERS), "if hot:\n")


class FileKindTest(unittest.TestCase):
    def test_markdown_moves_caracal_blocks_only(self):
        text = ("Write `if x:` in prose.\n\n```\nif x:\n    f()\n```\n\n```car\nfor p in ps:\n```\n\n"
                "```output\nif x:\n```\n\n```cpp\nif (a) {\n```\n")
        moved = move_syntax.move_text(text, "md", HEADERS)[0]
        self.assertEqual(moved, ("Write `if x:` in prose.\n\n```\nif x then\n    f()\n```\n\n```car\nfor p in ps do\n```\n\n"
                                 "```output\nif x:\n```\n\n```cpp\nif (a) {\n```\n"))

    # A lesson's block may say its file's name or exit code after the language.
    def test_markdown_fences_with_words_after_the_language(self):
        text = "```car file=fib.car\nif x:\n```\n\n```output\nif x:\n```\n\n```car exit=101\nwhile y:\n```\n"
        self.assertEqual(move_syntax.move_text(text, "md", HEADERS)[0],
                         "```car file=fib.car\nif x then\n```\n\n```output\nif x:\n```\n\n```car exit=101\nwhile y do\n```\n")

    def test_markdown_blocks_in_a_list_keep_their_indent(self):
        text = "- a rule:\n\n  ```\n  if x:\n      f()\n  ```\n"
        self.assertEqual(move_syntax.move_text(text, "md", HEADERS)[0],
                         "- a rule:\n\n  ```\n  if x then\n      f()\n  ```\n")

    def test_cpp_raw_strings(self):
        text = 'auto a = run(R"(if x:\n    f()\n)");\nif (ready) {\n'
        self.assertEqual(move_syntax.move_text(text, "cpp", HEADERS)[0],
                         'auto a = run(R"(if x then\n    f()\n)");\nif (ready) {\n')

    def test_cpp_raw_strings_with_a_delimiter(self):
        text = 'auto a = R"car(while a:\n    f(")")\n)car";\n'
        self.assertEqual(move_syntax.move_text(text, "cpp", HEADERS)[0],
                         'auto a = R"car(while a do\n    f(")")\n)car";\n')

    def test_cpp_plain_strings_by_their_escaped_lines(self):
        text = 'run("if 1 < 2:\\n    dt := 1\\nelse:\\n    dt := 2\\n");\n'
        self.assertEqual(move_syntax.move_text(text, "cpp", HEADERS)[0],
                         'run("if 1 < 2 then\\n    dt := 1\\nelse\\n    dt := 2\\n");\n')

    def test_cpp_code_itself_is_left_alone(self):
        text = "switch (kind) {\ncase Kind::a:\n    if (x) {\n    }\n}\npublic:\n"
        self.assertEqual(move_syntax.move_text(text, "cpp", BOTH)[0], text)

    def test_problems_count_lines_of_the_file(self):
        text = 'a();\nb(R"(\nexcept E: return 0\n)");\n'
        self.assertEqual([line for line, _ in move_syntax.move_text(text, "cpp", HEADERS)[1]], [3])


class OldFormsTest(unittest.TestCase):
    def test_old_forms_are_found_with_their_lines(self):
        text = "x := 1\nif x > 0:\n    f(p: mut Point) := 1\nif x > 0 then\n"
        self.assertEqual([line for line, _ in move_syntax.old_forms(text, "car")], [2, 3])

    def test_markdown_prose_and_marked_lines_are_not_old_forms(self):
        text = "The old `if x:` is an error.\n\n```\nif x:  # old form\n```\n"
        self.assertEqual(move_syntax.old_forms(text, "md"), [])


if __name__ == "__main__":
    unittest.main()
