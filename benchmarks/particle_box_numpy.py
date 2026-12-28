"""The ideal gas of examples/ideal_gas.car in numpy, whole arrays at once, for tools/benchmark.py:
particle_box_numpy.py <steps>. The quickest of four ways tried (docs/architecture/benchmark.md)."""

import sys

import numpy as np


class Gas:
    # One row a particle, a column for x and one for y.
    def __init__(self, size, positions, velocities):
        self.size = size
        self.positions = positions
        self.velocities = velocities
        self.time = 0.0
        self.received = 0.0

    # Those past a wall are mirrored back in, their speeds turned round.
    def step(self, dt):
        self.positions += self.velocities * dt
        low = self.positions < 0
        high = self.positions > self.size
        out = low | high
        self.received += 2 * np.abs(self.velocities[out]).sum()
        self.positions[low] = -self.positions[low]
        self.positions[high] = (2 * self.size - self.positions)[high]
        self.velocities[out] = -self.velocities[out]
        self.time += dt

    def pressure(self):
        return self.received / (self.time * 2 * self.size.sum())

    def temperature(self):
        return (self.velocities**2).sum() / 2 / len(self.velocities)


def decimals(x):
    return x - np.floor(x)


def fill(count, size, speed):
    i = np.arange(1, count + 1)
    positions = size * np.stack([decimals(i * np.sqrt(2)), decimals(i * np.sqrt(3))], axis=1)
    angles = 2 * np.pi * decimals(i * np.sqrt(5))
    v = speed * (0.5 + decimals(i * np.sqrt(7)))
    return Gas(size, positions, np.stack([v * np.cos(angles), v * np.sin(angles)], axis=1))


def main():
    gas = fill(1000, np.array([2.0, 1.0]), 1.0)
    for _ in range(int(sys.argv[1])):
        gas.step(0.01)
    print(float(gas.pressure()), float(gas.temperature()), float(gas.positions.sum()))


if __name__ == "__main__":
    main()
