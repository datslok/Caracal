"""The bouncing ball of examples/bounce.car in numpy, many balls at once, for tools/benchmark.py:
bounce_numpy.py <balls>. The heights are kept by bounce, not by ball: every ball's first, then every ball's second."""

import sys

import numpy as np

# The quickest of five sizes tried (docs/architecture/benchmark.md).
BLOCK = 30_000


def main():
    kept = 0.8
    balls = int(sys.argv[1])
    total = 0.0
    for start in range(1, balls + 1, BLOCK):
        heights = [10.0 + np.arange(start, min(start + BLOCK, balls + 1)) * 1e-6]
        while len(heights[-1]) > 0:
            peaks = heights[-1] * kept**2
            heights.append(peaks if peaks.min() >= 0.01 else peaks[peaks >= 0.01])
        total -= heights[0].sum()
        for peaks in heights:
            total += 2 * peaks.sum()
    print(float(total))


if __name__ == "__main__":
    main()
