import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import embed_lessons


class EmbedLessons(unittest.TestCase):
    def test_a_line_keeps_every_byte(self):
        self.assertEqual(embed_lessons.cpp_string("θ1 \"a\\b\"?\n".encode()), '"\\316\\2701 \\042a\\134b\\042\\077\\012"')

    def test_a_lesson_is_named_without_its_number(self):
        self.assertEqual(embed_lessons.lesson_name("docs/learn/01-first-program.md"), "first-program")
        with self.assertRaises(ValueError):
            embed_lessons.lesson_name("docs/learn/loops.md")

    def test_lessons_keep_their_order(self):
        source = embed_lessons.cpp_source([("b", b"# B\n"), ("a", b"# A\n")])
        self.assertLess(source.index('.name = "b"'), source.index('.name = "a"'))


if __name__ == "__main__":
    unittest.main()
