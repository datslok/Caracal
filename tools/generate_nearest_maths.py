"""Powers, sines and cosines with the decimal nearest to each, worked out exactly, for tests/nearest_maths_test.cpp
(docs/architecture/runtime.md, "Tests").

Nothing here comes from a maths library: a power is Python's own decimal arithmetic at 80 digits, a sine a sum of whole
numbers, and each is rounded once. Of the numbers drawn, those whose answer lies closest to the middle between two
decimals are kept, as only there can a nearly right method round wrongly.

Usage: generate_nearest_maths.py <output header>
"""

import decimal
import random
import sys
from collections.abc import Callable
from dataclasses import dataclass
from fractions import Fraction
from pathlib import Path

SEED = 20261228

# How many numbers each kind draws, and how many it keeps.
DRAWN = 1500
KEPT = 150

EXACT = decimal.Context(prec=80, Emin=decimal.MIN_EMIN, Emax=decimal.MAX_EMAX)

# A power closer than this to a decimal, or to the middle between two, is exactly it: the closest others are far
# further, about 2^-120 of the number (docs/research/POWERS.md).
SAME = Fraction(1, 10**60)

# Bits after the point of a sine's sum, beyond those the angle itself needs.
SINE_BITS = 260


@dataclass(frozen=True)
class Format:
    """A decimal type: its digits in bits, and the exponents of its smallest number and just past its largest."""

    name: str
    digits: int
    lowest: int
    highest: int


F64 = Format("double", 53, -1074, 1024)
F32 = Format("float", 24, -149, 128)


def floor_log2(value: Fraction) -> int:
    result = value.numerator.bit_length() - value.denominator.bit_length()
    return result - 1 if two_to(result) > value else result


def two_to(exponent: int) -> Fraction:
    return Fraction(2**exponent) if exponent >= 0 else Fraction(1, 2**-exponent)


def step_at(value: Fraction, format: Format) -> Fraction:
    """The gap between neighbouring decimals at a positive value."""
    return two_to(max(floor_log2(value) - format.digits + 1, format.lowest))


def nearest(value: Fraction, format: Format) -> float:
    """The decimal nearest to an exact value, the even one of two as near, as IEEE 754 rounds."""
    if value == 0:
        return 0.0
    size = abs(value)
    # Python's round takes the even one of two as near.
    rounded = round(size / step_at(size, format)) * step_at(size, format)
    result = float("inf") if rounded >= two_to(format.highest) else float(rounded)
    return -result if value < 0 else result


def from_middle(value: Fraction, format: Format) -> Fraction:
    """How far a value lies from the middle between its two neighbours, as a share of the gap."""
    size = abs(value)
    if size == 0 or size >= two_to(format.highest):
        return Fraction(1, 2)
    return abs(size / step_at(size, format) % 1 - Fraction(1, 2))


def power(x: float, y: float, format: Format) -> Fraction | None:
    """x^y for a finite x other than 0, to 80 digits, or exactly where it is a decimal or a middle; none past any
    decimal's size, where the answer is plainly infinity or 0."""
    logarithm = EXACT.multiply(EXACT.ln(decimal.Decimal(abs(x))), decimal.Decimal(y))
    if abs(logarithm) > 1000:
        return None
    raised = Fraction(EXACT.power(decimal.Decimal(abs(x)), decimal.Decimal(y)))
    half_step = two_to(floor_log2(raised) - format.digits)
    candidate = round(raised / half_step) * half_step
    if abs(candidate - raised) < raised * SAME:
        raised = candidate
    return -raised if x < 0 and y % 2 == 1 else raised


def nearest_power(x: float, y: float, format: Format) -> float:
    raised = power(x, y, format)
    if raised is not None:
        return nearest(raised, format)
    size = float("inf") if (abs(x) > 1) == (y > 0) else 0.0
    return -size if x < 0 and y % 2 == 1 else size


def pi_bits(bits: int) -> int:
    """floor-ish of pi 2^bits, a few units off, by Machin's formula: 16 arctan(1/5) - 4 arctan(1/239)."""

    def arctan_of_one_over(n: int) -> int:
        total = term = (1 << bits) // n
        k, sign = 3, -1
        while term:
            term //= n * n
            total += sign * (term // k)
            k, sign = k + 2, -sign
        return total

    return 16 * arctan_of_one_over(5) - 4 * arctan_of_one_over(239)


# Enough of pi for the largest decimal.
PI_BITS = F64.highest + SINE_BITS + 80
PI = pi_bits(PI_BITS)


def wave(x: float, cosine: bool) -> Fraction:
    """sin(x) or cos(x) for a finite x other than 0, to about 2^-200 of itself."""
    angle = Fraction(x)
    if abs(angle) < Fraction(1, 2**40):
        # The sums' first terms; the next is under 2^-200 of the whole.
        square = angle * angle
        if cosine:
            return 1 - square / 2 + square**2 / 24 - square**3 / 720
        return angle * (1 - square / 6 + square**2 / 120 - square**3 / 5040)
    # The angle less a whole number of quarter turns, as a whole number of 2^-PI_BITS.
    scaled = round(angle * (1 << PI_BITS))
    quarter = PI // 2
    turns = (2 * scaled + quarter) // (2 * quarter)
    # From pi times the turns, not the rounded quarter, whose last bit the turns would multiply.
    rest = (scaled - PI * turns // 2) >> (PI_BITS - SINE_BITS)
    use_cosine = cosine != (turns % 2 == 1)
    total = term = 1 << SINE_BITS if use_cosine else rest
    k = 1 if use_cosine else 2
    while term:
        term = -((term * rest >> SINE_BITS) * rest >> SINE_BITS) // (k * (k + 1))
        total += term
        k += 2
        if term == -1:
            break
    quadrant = (turns + cosine) % 4
    return Fraction(-total if quadrant >= 2 else total, 1 << SINE_BITS)


# One kind of number: how to draw one, and whether to keep all, not only the hardest.
@dataclass(frozen=True)
class Kind:
    name: str
    draw: Callable[[random.Random], tuple[float, float]]
    keep_all: bool = False


def power_kinds(format: Format) -> list[Kind]:
    span = format.highest
    edge = format.digits

    def base(rng: random.Random) -> float:
        return nearest(Fraction(2 ** rng.uniform(0.1, span / 20)), format)

    def aimed(rng: random.Random, low: float, high: float) -> tuple[float, float]:
        """A power whose answer is near 2^low to 2^high."""
        x = base(rng)
        return x, rng.uniform(low, high) / float(EXACT.divide(EXACT.ln(decimal.Decimal(x)), EXACT.ln(2)))

    def exact(rng: random.Random) -> tuple[float, float]:
        """An answer that is exactly a decimal, or exactly the middle between two."""
        n = rng.randrange(2, 12)
        k = rng.randrange(2, int(2 ** ((edge + 1) / n)) + 1)
        root = rng.choice([1, 1, 2, 4])
        if n % 2 == 0 or (k**root).bit_length() > edge:
            root = 1
        return float(k**root) * (1 if root > 1 else rng.choice([-1, 0.5, 1])), n / root

    return [
        Kind("cubes", lambda rng: (rng.uniform(0, 10), 3.0)),
        Kind("fifth powers", lambda rng: (rng.uniform(-10, 10), 5.0)),
        Kind("whole powers", lambda rng: (2 ** rng.uniform(-3, 3), float(rng.randrange(3, 41)))),
        Kind("negative whole powers", lambda rng: (rng.uniform(-10, 10), -float(rng.randrange(2, 41)))),
        Kind("decimal powers", lambda rng: (rng.uniform(0.5, 100), rng.uniform(-3, 3))),
        Kind("halves", lambda rng: (rng.uniform(0, 100), rng.choice([1.5, 2.5, -1.5]))),
        Kind("powers of two", lambda rng: (2.0, rng.uniform(format.lowest, span))),
        Kind("powers of ten", lambda rng: (10.0, rng.uniform(format.lowest * 0.301, span * 0.301))),
        Kind("near one", lambda rng: (1 + rng.choice([-1, 1]) * 2.0 ** -rng.uniform(8, edge - 3),
                                      2.0 ** rng.uniform(4, edge - 10))),
        Kind("tiny answers", lambda rng: aimed(rng, format.lowest - 2, format.lowest + edge)),
        Kind("the largest answers", lambda rng: aimed(rng, span - 0.01, span + 0.001)),
        Kind("exact or in the middle", exact, keep_all=True),
        Kind("huge powers", lambda rng: (base(rng) ** rng.choice([-1, 1]),
                                         rng.choice([-1, 1]) * 2.0 ** rng.uniform(edge, span - 1)), keep_all=True),
    ]


def wave_kinds(format: Format) -> list[Kind]:
    return [
        Kind("everyday angles", lambda rng: (rng.uniform(-10, 10), 0.0)),
        Kind("large angles", lambda rng: (rng.uniform(-1e6, 1e6), 0.0)),
        Kind("angles of any size", lambda rng: (rng.choice([-1, 1]) * 2.0 ** rng.uniform(format.lowest, format.highest - 1),
                                                0.0)),
    ]


def rows_of(kind: Kind, format: Format, exact: Callable, answer: Callable, rng: random.Random) -> list[tuple]:
    """The kind's numbers with their answers, the hardest first; a number drawn twice stands once."""
    rows = {}
    for _ in range(KEPT if kind.keep_all else DRAWN):
        x, y = (nearest(Fraction(number), format) for number in kind.draw(rng))
        if x == 0:
            continue
        value = exact(x, y, format)
        rows[x, y] = (Fraction(1, 2) if value is None else from_middle(value, format), x, y, answer(x, y, value, format))
    return [row[1:] for row in sorted(rows.values())[:KEPT]]


def power_answer(x: float, y: float, value: Fraction | None, format: Format) -> float:
    return nearest_power(x, y, format) if value is None else nearest(value, format)


def tables(format: Format) -> dict[str, list[tuple]]:
    """Each table's rows of x, y and the answer; y is 0 for a sine."""
    rng = random.Random(SEED)
    result = {"power": [row for kind in power_kinds(format) for row in rows_of(kind, format, power, power_answer, rng)]}
    for name, cosine in (("sine", False), ("cosine", True)):
        def exact(x: float, _: float, __: Format, cosine: bool = cosine) -> Fraction:
            return wave(x, cosine)

        def answer(_: float, __: float, value: Fraction, ___: Format) -> float:
            return nearest(value, format)

        result[name] = [row for kind in wave_kinds(format) for row in rows_of(kind, format, exact, answer, rng)]
    return result


def written(number: float, format: Format) -> str:
    """A number in C++, exact: its bits as a whole number would hide what it is, so a hexadecimal decimal."""
    ending = "f" if format is F32 else ""
    if abs(number) == float("inf"):
        return f"{'-' if number < 0 else ''}__builtin_inf{ending}()"
    return number.hex() + ending


def header() -> str:
    lines = [
        "// Generated by tools/generate_nearest_maths.py; do not edit.",
        "#pragma once",
        "",
        "#include <array>",
        "",
        "// x, y and the decimal nearest to x^y; for a sine or cosine y is 0.",
        "template <typename Decimal>",
        "struct NearestAnswer {",
        "    Decimal x;",
        "    Decimal y;",
        "    Decimal answer;",
        "};",
    ]
    for format, ending in ((F64, ""), (F32, "F32")):
        for name, rows in tables(format).items():
            lines += ["", f"inline constexpr std::array<NearestAnswer<{format.name}>, {len(rows)}> {name}Answers{ending} = {{{{"]
            lines += [f"    {{{', '.join(written(number, format) for number in row)}}}," for row in rows]
            lines += ["}};"]
    return "\n".join(lines) + "\n"


def main(arguments: list[str]) -> int:
    if len(arguments) != 1:
        print(__doc__, file=sys.stderr)
        return 2
    output = Path(arguments[0])
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(header(), encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
