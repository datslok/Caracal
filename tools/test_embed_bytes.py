"""Tests of tools/embed_bytes.py, which puts the runtime's bitcode into the compiler.

Run from the repo root: python -I tools/test_embed_bytes.py (docs/architecture/runtime.md)
"""

import re
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from embed_bytes import cpp_source  # noqa: E402


class EmbedBytesTest(unittest.TestCase):
    def test_every_byte_appears_in_order(self):
        text = cpp_source(bytes([0, 66, 255]), "runtime/bitcode.h", "bitcode")
        self.assertIn("    0, 66, 255,\n", text)
        self.assertIn('#include "runtime/bitcode.h"', text)
        self.assertIn("std::span<const unsigned char> bitcode()", text)

    def test_every_byte_reads_back_from_a_long_input(self):
        data = bytes((index * 37) % 256 for index in range(1000))
        text = cpp_source(data, "h.h", "f")
        array = text[text.index("embedded[] = {") : text.index("};")]
        numbers = re.findall(r"\b\d+\b", array.split("{", 1)[1])
        self.assertEqual([int(number) for number in numbers], list(data))


if __name__ == "__main__":
    unittest.main()
