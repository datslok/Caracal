"""The bouncing ball of examples/bounce.car in plain Python, for tools/benchmark.py: bounce.py <balls>."""

import sys


# In a function, as Python's variables are quicker there.
def main():
    kept = 0.8
    total = 0.0
    for ball in range(1, int(sys.argv[1]) + 1):
        heights = [10.0 + ball * 1e-6]
        while heights[-1] * kept**2 >= 0.01:
            heights.append(heights[-1] * kept**2)
        path = -heights[0]
        for h in heights:
            path += 2 * h
        total += path
    print(total)


if __name__ == "__main__":
    main()
