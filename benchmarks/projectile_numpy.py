"""The thrown ball of examples/projectile.car in numpy, for tools/benchmark.py: projectile_numpy.py <steps a second>.
Each step needs the one before, but only as a running sum, so a block of steps is done at once."""

import sys

import numpy as np

# The quickest of five sizes tried (docs/architecture/benchmark.md).
BLOCK = 30_000


# The place or speed after each of the block's steps, the start itself first.
def running(start, changes):
    sums = np.empty(len(changes) + 1)
    sums[0] = start
    sums[1:] = changes
    return np.cumsum(sums, out=sums)


def main():
    steps_a_second = int(sys.argv[1])
    g = 9.81
    dt = 1 / steps_a_second
    speed = 20.0
    angle = 45 * np.pi / 180

    x, y = 0.0, 0.0
    vx, vy = speed * np.cos(angle), speed * np.sin(angle)
    slowing = np.full(BLOCK, -g * dt)
    going = np.full(BLOCK, vx * dt)

    step = 0
    quarter = steps_a_second // 4
    while y >= 0:
        vys = running(vy, slowing)
        xs = running(x, going)
        ys = running(y, vys[1:] * dt)
        # The last one flown to: the first under the ground, or the block's end.
        last = int(np.argmax(ys < 0)) if ys[-1] < 0 else BLOCK
        for shown in range(-step % quarter, last, quarter):
            print(f"{(step + shown) * dt:.2f} {xs[shown]:.2f} {ys[shown]:.2f}")
        step += last
        x, y, vy = float(xs[last]), float(ys[last]), float(vys[last])
    print(step, x, y)


if __name__ == "__main__":
    main()
