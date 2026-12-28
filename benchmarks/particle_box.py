"""The ideal gas of examples/ideal_gas.car in plain Python, for tools/benchmark.py: particle_box.py <steps>."""

import sys
from dataclasses import dataclass, field
from math import cos, floor, pi, sin, sqrt


@dataclass(slots=True)
class Vec2:
    x: float
    y: float


@dataclass(slots=True)
class Particle:
    position: Vec2
    velocity: Vec2


# A particle past a wall is mirrored back in, its speed turned round. Python can't change a number it was given, so
# the new ones are given back, with the momentum the wall received.
def bounce(position, speed, length):
    if 0 <= position <= length:
        return position, speed, 0.0
    received = -2 * speed if position < 0 else 2 * speed
    position = -position if position < 0 else 2 * length - position
    return position, -speed, received


@dataclass(slots=True)
class Gas:
    size: Vec2
    particles: list = field(default_factory=list)
    time: float = 0.0
    received: float = 0.0

    def step(self, dt):
        for p in self.particles:
            position, velocity = p.position, p.velocity
            position.x += velocity.x * dt
            position.y += velocity.y * dt
            position.x, velocity.x, received = bounce(position.x, velocity.x, self.size.x)
            self.received += received
            position.y, velocity.y, received = bounce(position.y, velocity.y, self.size.y)
            self.received += received
        self.time += dt

    def pressure(self):
        return self.received / (self.time * 2 * (self.size.x + self.size.y))

    def temperature(self):
        return sum((p.velocity.x**2 + p.velocity.y**2) / 2 for p in self.particles) / len(self.particles)


def decimals(x):
    return x - floor(x)


def fill(count, size, speed):
    gas = Gas(size)
    for i in range(1, count + 1):
        position = Vec2(size.x * decimals(i * sqrt(2)), size.y * decimals(i * sqrt(3)))
        angle = 2 * pi * decimals(i * sqrt(5))
        v = speed * (0.5 + decimals(i * sqrt(7)))
        gas.particles.append(Particle(position, Vec2(v * cos(angle), v * sin(angle))))
    return gas


def main():
    gas = fill(1000, Vec2(2.0, 1.0), 1.0)
    for _ in range(int(sys.argv[1])):
        gas.step(0.01)
    print(gas.pressure(), gas.temperature(), sum(p.position.x + p.position.y for p in gas.particles))


if __name__ == "__main__":
    main()
