"""The two slits of examples/interference.car in plain Python, with its own complex numbers, for tools/benchmark.py:
interference.py <steps>. interference_numpy.py borrows its start and its reports."""

import sys
from math import cos, pi, sin, sqrt

WIDTH = 256
HEIGHT = 241
BARRIER = 84
SCREEN = 180
HALF_GAP = 14
RADIUS = 4
DT = 0.4


def density(z):
    return z.real**2 + z.imag**2


# Mode 1 opens the upper slit, 2 the lower, 3 both.
def is_open(x, y, mode):
    d = y - 120
    upper = mode != 2 and -RADIUS <= d + HALF_GAP <= RADIUS
    lower = mode != 1 and -RADIUS <= d - HALF_GAP <= RADIUS
    return x != BARRIER or upper or lower


def packet(x, y):
    dx = x - 42
    if not -40 < dx < 40:
        return 0j
    a = 1 + cos(pi * dx / 40)
    b = 1 + cos(pi * (y - 120) / 120)
    phase = 0.70 * dx
    return complex(cos(phase), sin(phase)) * (a * b)


# One step in time along a line, down it once and back up.
def solve_line(line, opened, duration):
    diagonal = complex(1, duration)
    coupling = complex(0, duration / 2)
    gains, values = [], []
    gain = value = 0j
    for z, open_here in zip(line, opened):
        weight = 1 / (diagonal - coupling * gain) * open_here
        gain = coupling * weight
        value = (z + coupling * value) * weight
        gains.append(gain)
        values.append(value)

    solved = 0j
    for j in range(len(line) - 1, -1, -1):
        solved = values[j] + gains[j] * solved
        line[j] = solved * 2 - line[j]


def along_rows(wave, opened, duration):
    for row, open_row in zip(wave, opened):
        solve_line(row, open_row, duration)


def along_columns(wave, opened, duration):
    for x in range(WIDTH):
        column = [row[x] for row in wave]
        solve_line(column, [row[x] for row in opened], duration)
        for row, z in zip(wave, column):
            row[x] = z


def advance(wave, opened, duration):
    along_rows(wave, opened, duration / 2)
    along_columns(wave, opened, duration)
    along_rows(wave, opened, duration / 2)


def fill(mode):
    wave = [[packet(x, y) for x in range(WIDTH)] for y in range(HEIGHT)]
    opened = [[1.0 if is_open(x, y, mode) else 0.0 for x in range(WIDTH)] for y in range(HEIGHT)]
    scale = 1 / sqrt(sum(density(z) for row in wave for z in row))
    return [[z * scale for z in row] for row in wave], opened


def report(wave, mode, step):
    total = sum(density(z) for row in wave for z in row)
    passed = sum(density(z) for row in wave for z in row[BARRIER + 1:])
    print(1, mode, step, total, passed)


# `prepare` makes the lists into what `advance` works on. Gives back what the screen saw.
def experiment(mode, steps, advance, prepare):
    start, opened = fill(mode)
    wave, opened = prepare(start), prepare(opened)
    seen = [0.0] * HEIGHT

    report(wave, mode, 0)
    for _ in range(steps):
        advance(wave, opened, DT)
        for y in range(HEIGHT):
            seen[y] += DT * density(wave[y][SCREEN])
    report(wave, mode, steps)

    if mode == 3:
        for _ in range(steps):
            advance(wave, opened, -DT)
        residual = sum(density(z - w) for row, first in zip(wave, start) for z, w in zip(row, first))
        print(2, 1 if sqrt(residual) < 1e-9 else 0)
    return seen


def run(advance, prepare):
    for mode in 1, 2, 3:
        seen = experiment(mode, int(sys.argv[1]), advance, prepare)
        print(float(sum(y * at_y for y, at_y in enumerate(seen))))


if __name__ == "__main__":
    run(advance, prepare=lambda rows: [row.copy() for row in rows])
