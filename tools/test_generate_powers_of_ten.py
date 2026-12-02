"""Tests of tools/generate_powers_of_ten.py, the table for printing decimals.

Run from the repo root: python -I tools/test_generate_powers_of_ten.py (docs/architecture/runtime.md)
"""

import sys
import unittest
from fractions import Fraction
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import generate_powers_of_ten as generator  # noqa: E402


class ScaledPowerTest(unittest.TestCase):
    def test_one_is_two_to_the_125_and_one_more(self):
        self.assertEqual(generator.scaled_power(0), 2**125 + 1)

    def test_each_entry_is_just_above_its_power(self):
        for exponent in (-292, -17, -1, 1, 22, 23, 324):
            g = generator.scaled_power(exponent)
            power = Fraction(10) ** exponent
            r = generator.floor_log2(power) - 125
            self.assertLessEqual((g - 1) * Fraction(2) ** r, power, exponent)
            self.assertLess(power, g * Fraction(2) ** r, exponent)


class LogarithmTest(unittest.TestCase):
    def test_floors_are_exact(self):
        self.assertEqual(generator.floor_log10(Fraction(1000)), 3)
        self.assertEqual(generator.floor_log10(Fraction(999)), 2)
        self.assertEqual(generator.floor_log10(Fraction(1, 1000)), -3)
        self.assertEqual(generator.floor_log10(Fraction(1, 1001)), -4)
        self.assertEqual(generator.floor_log2(Fraction(1, 3)), -2)

    def test_the_constants_hold_over_every_exponent(self):
        generator.check_log_constants(generator.log_constants())

    def test_a_wrong_constant_is_refused(self):
        constants = generator.log_constants()
        constants["log10Of2"] -= constants["log10Of2"] // 1000
        with self.assertRaises(AssertionError):
            generator.check_log_constants(constants)


class HeaderTest(unittest.TestCase):
    def test_the_table_covers_every_power_the_method_meets(self):
        text = generator.header()
        self.assertIn("// 10^-292\n", text)
        self.assertIn("// 10^324\n", text)
        self.assertIn("{0x4000000000000000, 0x0000000000000001}, // 10^0\n", text)
        self.assertEqual(text.count(" // 10^"), 617)


if __name__ == "__main__":
    unittest.main()
