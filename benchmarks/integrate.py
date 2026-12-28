"""Two areas of examples/integrate.car in plain Python, for tools/benchmark.py:
integrate.py <strips> <circle or sine>."""

import sys
from math import pi, sin, sqrt


def integrate(f, a, b, strips):
    width = (b - a) / strips
    total = 0.0
    for i in range(strips):
        total += f(a + (i + 0.5) * width)
    return total * width


def circle(strips):
    return 2 * integrate(lambda x: sqrt(1 - x * x), -1, 1, strips)


def sine(strips):
    return integrate(sin, 0, pi, strips)


if __name__ == "__main__":
    print({"circle": circle, "sine": sine}[sys.argv[2]](int(sys.argv[1])))
