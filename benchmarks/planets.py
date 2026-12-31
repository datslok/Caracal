"""The solar system of examples/planets.car in plain Python, for tools/benchmark.py: planets.py <years>."""

import sys
from dataclasses import dataclass, field
from math import pi, sqrt

G = 4 * pi**2


@dataclass(slots=True)
class Vec2:
    x: float
    y: float

    def length(self):
        return sqrt(self.x**2 + self.y**2)

    def __add__(self, other):
        return Vec2(self.x + other.x, self.y + other.y)

    def __sub__(self, other):
        return Vec2(self.x - other.x, self.y - other.y)

    def __mul__(self, k):
        return Vec2(self.x * k, self.y * k)


@dataclass(slots=True)
class Body:
    mass: float
    position: Vec2
    velocity: Vec2
    laps: list = field(default_factory=list)

    def move(self, dt, time):
        before = self.position.y
        self.position += self.velocity * dt
        if before < 0 <= self.position.y:
            self.laps.append(time)


def pull(a, b, dt):
    gap = b.position - a.position
    push = gap * (G * dt / gap.length() ** 3)
    a.velocity += push * b.mass
    b.velocity -= push * a.mass


@dataclass(slots=True)
class System:
    bodies: list
    time: float = 0.0

    def step(self, dt):
        n = len(self.bodies)
        for i in range(n):
            for j in range(i + 1, n):
                pull(self.bodies[i], self.bodies[j], dt)
        self.time += dt
        for body in self.bodies:
            body.move(dt, self.time)


def planet(mass, distance):
    return Body(mass, Vec2(distance, 0.0), Vec2(0.0, sqrt(G * (1 + mass) / distance)))


# The barycenter at rest in (0, 0), as in the example.
def put_barycenter_at_rest(bodies):
    mass = 0.0
    center = Vec2(0.0, 0.0)
    momentum = Vec2(0.0, 0.0)
    for body in bodies:
        mass += body.mass
        center += body.position * body.mass
        momentum += body.velocity * body.mass
    for body in bodies:
        body.position -= center * (1 / mass)
        body.velocity -= momentum * (1 / mass)


def main():
    system = System([Body(1.0, Vec2(0.0, 0.0), Vec2(0.0, 0.0)), planet(1.7e-7, 0.387), planet(2.4e-6, 0.723),
                     planet(3.0e-6, 1.0), planet(3.2e-7, 1.524), planet(9.5e-4, 5.203)])
    put_barycenter_at_rest(system.bodies)
    years = int(sys.argv[1])
    while system.time < years:
        system.step(0.0005)
    print(sum(body.position.x + body.position.y for body in system.bodies), len(system.bodies[1].laps))


if __name__ == "__main__":
    main()
