"""The thrown ball of examples/projectile.car in plain Python, for tools/benchmark.py:
projectile.py <steps a second>."""

import sys
from math import cos, pi, sin


# In a function, as Python's variables are quicker there.
def main():
    steps_a_second = int(sys.argv[1])
    g = 9.81
    dt = 1 / steps_a_second
    speed = 20.0
    angle = 45 * pi / 180

    x, y = 0.0, 0.0
    vx, vy = speed * cos(angle), speed * sin(angle)

    step = 0
    quarter = steps_a_second // 4
    while y >= 0:
        if step % quarter == 0:
            print(f"{step * dt:.2f} {x:.2f} {y:.2f}")
        vy -= g * dt
        x += vx * dt
        y += vy * dt
        step += 1
    print(step, x, y)


if __name__ == "__main__":
    main()
