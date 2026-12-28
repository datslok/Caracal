"""The drum of examples/membrane.car in numpy, whole grids at once, for tools/benchmark.py:
membrane_numpy.py <the finest grid>."""

import sys

import numpy as np


# One way of vibrating over the whole grid: sines across times sines down.
def height(across, down, amplitude, at, t):
    k, l = across * np.pi, down * np.pi
    return amplitude * np.outer(np.sin(l * at), np.sin(k * at)) * np.cos(np.sqrt(k**2 + l**2) * t)


def exact(n, t):
    at = np.arange(n + 1) / n
    return height(1, 1, 1.0, at, t) + height(3, 2, 0.35, at, t)


def drum(n):
    u = np.zeros((n + 1, n + 1))
    u[1:-1, 1:-1] = exact(n, 0.0)[1:-1, 1:-1]
    return u


# One step in time: each point of `old` becomes the next one, from `u` and its four neighbours there.
def advance(old, u, factor):
    here = u[1:-1, 1:-1]
    neighbours = u[1:-1, :-2] + u[1:-1, 2:] + u[:-2, 1:-1] + u[2:, 1:-1]
    old[1:-1, 1:-1] = 2 * here - old[1:-1, 1:-1] + factor * (neighbours - 4 * here)


def error(u):
    n = len(u) - 1
    return np.sqrt(((u - exact(n, 1.0))[1:-1, 1:-1] ** 2).sum()) / n


def solve(n):
    u = drum(n)
    old = u.copy()
    for step in range(1, 2 * n + 1):
        advance(old, u, 0.125 if step == 1 else 0.25)
        old, u = u, old
    return error(u)


def main():
    previous = solve(16)
    size = 32
    while size <= int(sys.argv[1]):
        now = solve(size)
        print(size, float(now), float(previous / now))
        previous = now
        size *= 2


if __name__ == "__main__":
    main()
