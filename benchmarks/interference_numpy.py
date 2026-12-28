"""The two slits of examples/interference.car in numpy, every line at once, for tools/benchmark.py:
interference_numpy.py <steps>."""

import sys
from pathlib import Path

import numpy as np

# python -I leaves the script's folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import interference  # noqa: E402


# One step in time down the first axis, every line beside it at once: each point needs the one before, so the loop
# along a line stays.
def solve_lines(lines, opened, duration):
    diagonal = complex(1, duration)
    coupling = complex(0, duration / 2)
    gains, values = np.empty_like(lines), np.empty_like(lines)
    gain = value = np.zeros(lines.shape[1], dtype=complex)
    for j in range(len(lines)):
        weight = opened[j] / (diagonal - coupling * gain)
        gain = coupling * weight
        value = (lines[j] + coupling * value) * weight
        gains[j] = gain
        values[j] = value

    solved = np.zeros(lines.shape[1], dtype=complex)
    for j in range(len(lines) - 1, -1, -1):
        solved = values[j] + gains[j] * solved
        lines[j] = solved * 2 - lines[j]


def advance(wave, opened, duration):
    solve_lines(wave.T, opened.T, duration / 2)
    solve_lines(wave, opened, duration)
    solve_lines(wave.T, opened.T, duration / 2)


if __name__ == "__main__":
    interference.run(advance, prepare=np.array)
