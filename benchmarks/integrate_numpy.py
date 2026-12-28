"""Two areas of examples/integrate.car in numpy, every strip at once, for tools/benchmark.py:
integrate_numpy.py <strips> <circle or sine>."""

import sys

import numpy as np


def integrate(f, a, b, strips):
    width = (b - a) / strips
    return f(a + (np.arange(strips) + 0.5) * width).sum() * width


def circle(strips):
    return 2 * integrate(lambda x: np.sqrt(1 - x * x), -1, 1, strips)


def sine(strips):
    return integrate(np.sin, 0, np.pi, strips)


if __name__ == "__main__":
    print(float({"circle": circle, "sine": sine}[sys.argv[2]](int(sys.argv[1]))))
