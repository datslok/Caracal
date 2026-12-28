"""Tests of tools/generate_nearest_maths.py, the exact answers the runtime's powers and sines are held against.

Run from the repo root: python -I tools/test_generate_nearest_maths.py (docs/architecture/runtime.md)
"""

import math
import random
import sys
import unittest
from fractions import Fraction
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import generate_nearest_maths as generator  # noqa: E402
from generate_nearest_maths import F32, F64  # noqa: E402


class NearestTest(unittest.TestCase):
    # Python's own division of whole numbers is rounded to the nearest f64, the tiniest too.
    def test_equals_pythons_division(self):
        rng = random.Random(1)
        for _ in range(2000):
            value = Fraction(rng.getrandbits(80) + 1, rng.getrandbits(80) + 1) * generator.two_to(rng.randrange(-1100, 900))
            self.assertEqual(generator.nearest(value, F64), value.numerator / value.denominator)

    def test_a_middle_goes_to_the_even_neighbour(self):
        self.assertEqual(generator.nearest(Fraction(2**24 + 1), F32), 2.0**24)
        self.assertEqual(generator.nearest(Fraction(2**24 + 3), F32), 2.0**24 + 4)
        self.assertEqual(generator.nearest(-Fraction(2**53 + 1), F64), -(2.0**53))

    def test_past_the_largest_is_infinity_and_below_the_smallest_zero(self):
        self.assertEqual(generator.nearest(Fraction(2**128 - 2**103), F32), math.inf)
        self.assertEqual(generator.nearest(Fraction(2**128 - 2**103 - 1), F32), float(2**128 - 2**104))
        self.assertEqual(generator.nearest(Fraction(1, 2**1075), F64), 0.0)
        self.assertEqual(generator.nearest(Fraction(3, 2**1076), F64), 2.0**-1074)


class PowerTest(unittest.TestCase):
    # A whole power is exact with fractions, so needs none of the 80 digits.
    def test_whole_powers_equal_exact_fractions(self):
        rng = random.Random(2)
        for _ in range(500):
            x, n = rng.uniform(-10, 10), rng.randrange(-30, 31)
            self.assertEqual(generator.nearest_power(x, float(n), F64), generator.nearest(Fraction(x) ** n, F64), (x, n))

    # Found Dec 28 2026: each of these came out wrong from LLVM 23.1.3's pow or powf (docs/research/POWERS.md).
    def test_known_answers(self):
        self.assertEqual(generator.nearest_power(6.796823049002196, 3.0, F64), 313.99149922307953)
        self.assertEqual(generator.nearest_power(2.5, 1e30, F64), math.inf)
        self.assertEqual(generator.nearest_power(2.5, -1e30, F64), 0.0)
        self.assertEqual(generator.nearest_power(72361.0, 1.5, F32), 19465108.0)
        self.assertEqual(math.copysign(1, generator.nearest_power(-0.5, 9007199254740991.0, F64)), -1)


class WaveTest(unittest.TestCase):
    def test_pi(self):
        self.assertEqual(float(Fraction(generator.PI, 1 << generator.PI_BITS)), math.pi)

    # sin² + cos² is 1, and the sine of twice an angle is 2 sin cos, whatever the angle's size.
    def test_the_identities_hold(self):
        for x in (1e-20, -0.3, 0.7, 2.5, -4.0, 6.2, 1e6, -1e22, 1.7e308 / 2):
            sine, cosine = generator.wave(x, False), generator.wave(x, True)
            self.assertLess(abs(sine**2 + cosine**2 - 1), Fraction(1, 2**190), x)
            self.assertLess(abs(generator.wave(2 * x, False) - 2 * sine * cosine), Fraction(1, 2**190), x)

    # From tables of the sine, so the signs and the quarter turns are right.
    def test_known_angles(self):
        for x, sine, cosine in ((1.0, 0.8414709848078965, 0.5403023058681398), (2.0, 0.9092974268256817, -0.4161468365471424),
                                (4.0, -0.7568024953079282, -0.6536436208636119), (6.0, -0.27941549819892586, 0.960170286650366),
                                (-1.0, -0.8414709848078965, 0.5403023058681398)):
            self.assertEqual(generator.nearest(generator.wave(x, False), F64), sine)
            self.assertEqual(generator.nearest(generator.wave(x, True), F64), cosine)


class KeptTest(unittest.TestCase):
    # The rows kept lie nearer to a middle than most: 150 of 1500 drawn, so within a tenth of the way or so.
    def test_the_hardest_are_kept(self):
        kind = generator.power_kinds(F64)[0]
        rows = generator.rows_of(kind, F64, generator.power, generator.power_answer, random.Random(3))
        self.assertEqual(len(rows), generator.KEPT)
        for x, y, _ in rows:
            self.assertLess(generator.from_middle(generator.power(x, y, F64), F64), Fraction(1, 10))


if __name__ == "__main__":
    unittest.main()
