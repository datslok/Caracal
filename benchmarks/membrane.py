"""The drum of examples/membrane.car in plain Python, for tools/benchmark.py: membrane.py <the finest grid>."""

import sys
from dataclasses import dataclass
from math import cos, pi, sin, sqrt


@dataclass(slots=True)
class Mode:
    across: int
    down: int
    amplitude: float

    def height(self, x, y, t):
        k, l = self.across * pi, self.down * pi
        return self.amplitude * sin(k * x) * sin(l * y) * cos(sqrt(k**2 + l**2) * t)


def exact(x, y, t):
    return Mode(1, 1, 1.0).height(x, y, t) + Mode(3, 2, 0.35).height(x, y, t)


def drum(n):
    return [[exact(i / n, j / n, 0.0) if 0 < i < n and 0 < j < n else 0.0 for i in range(n + 1)]
            for j in range(n + 1)]


# One step in time: each point of `old` becomes the next one, from `u` and its four neighbours there.
def advance(old, u, factor):
    for j in range(1, len(u) - 1):
        above, here, below = u[j - 1], u[j], u[j + 1]
        following = old[j]
        for i in range(1, len(here) - 1):
            neighbours = here[i - 1] + here[i + 1] + above[i] + below[i]
            following[i] = 2 * here[i] - following[i] + factor * (neighbours - 4 * here[i])


def error(u):
    n = len(u) - 1
    total = 0.0
    for j in range(1, n):
        for i in range(1, n):
            total += (u[j][i] - exact(i / n, j / n, 1.0)) ** 2
    return sqrt(total) / n


def solve(n):
    u = drum(n)
    old = [row.copy() for row in u]
    for step in range(1, 2 * n + 1):
        advance(old, u, 0.125 if step == 1 else 0.25)
        old, u = u, old
    return error(u)


def main():
    previous = solve(16)
    size = 32
    while size <= int(sys.argv[1]):
        now = solve(size)
        print(size, now, previous / now)
        previous = now
        size *= 2


if __name__ == "__main__":
    main()
