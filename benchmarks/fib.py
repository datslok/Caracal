"""Fibonacci as examples/fib.car has it, in plain Python, for tools/benchmark.py: fib.py <which number>."""

import sys


def fib(n):
    if n < 2:
        return n
    return fib(n - 1) + fib(n - 2)


if __name__ == "__main__":
    print(fib(int(sys.argv[1])))
