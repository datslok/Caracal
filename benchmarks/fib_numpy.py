"""Fibonacci as examples/fib.car has it, in numpy, for tools/benchmark.py: fib_numpy.py <which number>. The same calls,
all those equally deep at once."""

import sys

import numpy as np


def fib(n):
    calls = np.array([n])
    total = 0
    while len(calls) > 0:
        small = calls < 2
        total += int(calls[small].sum())
        larger = calls[~small]
        calls = np.concatenate([larger - 1, larger - 2])
    return total


if __name__ == "__main__":
    print(fib(int(sys.argv[1])))
