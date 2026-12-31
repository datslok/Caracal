"""The solar system of examples/planets.car in numpy, every pair at once, for tools/benchmark.py:
planets_numpy.py <years>. The quickest of five ways tried (docs/architecture/benchmark.md)."""

import sys

import numpy as np

G = 4 * np.pi**2


# A body's place and velocity are each one complex number, x + iy.
class System:
    def __init__(self, masses, positions, velocities):
        self.positions = positions
        self.velocities = velocities
        self.time = 0.0
        self.laps = [[] for _ in masses]
        first, second = np.triu_indices(len(masses), k=1)
        pairs = np.arange(len(first))
        # A row a pair: the second body's place less the first's.
        self.gaps = np.zeros((len(pairs), len(masses)), dtype=complex)
        self.gaps[pairs, second] = 1
        self.gaps[pairs, first] = -1
        # A row a body: each pair pulls its first to its second, and the second back.
        self.pulls = np.zeros((len(masses), len(pairs)), dtype=complex)
        self.pulls[first, pairs] = masses[second]
        self.pulls[second, pairs] = -masses[first]

    def step(self, dt):
        gaps = self.gaps @ self.positions
        lengths = np.abs(gaps)
        self.velocities += self.pulls @ (gaps * (G * dt / (lengths * lengths * lengths)))
        self.time += dt
        before = self.positions.imag < 0
        self.positions += self.velocities * dt
        crossed = before & (self.positions.imag >= 0)
        if crossed.any():
            for body in np.flatnonzero(crossed):
                self.laps[body].append(self.time)


def main():
    masses = np.array([1.0, 1.7e-7, 2.4e-6, 3.0e-6, 3.2e-7, 9.5e-4])
    distances = np.array([0.387, 0.723, 1.0, 1.524, 5.203])
    positions, velocities = np.zeros(6, dtype=complex), np.zeros(6, dtype=complex)
    positions[1:] = distances
    velocities[1:] = 1j * np.sqrt(G * (1 + masses[1:]) / distances)
    # The barycenter at rest in (0, 0), as in the example.
    positions -= (masses @ positions) / masses.sum()
    velocities -= (masses @ velocities) / masses.sum()
    system = System(masses, positions, velocities)
    years = int(sys.argv[1])
    while system.time < years:
        system.step(0.0005)
    places = system.positions.sum()
    print(float(places.real + places.imag), len(system.laps[1]))


if __name__ == "__main__":
    main()
