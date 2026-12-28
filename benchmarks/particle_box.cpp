// The ideal gas of examples/ideal_gas.car in C++, for tools/benchmark.py: particle_box <steps>.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <vector>

struct Vec2 {
    double x;
    double y;
};

struct Particle {
    Vec2 position;
    Vec2 velocity;
};

// A particle past a wall is mirrored back in, its speed turned round. Gives back the momentum the wall received.
double bounce(double& position, double& speed, double length) {
    if (0 <= position && position <= length) {
        return 0.0;
    }
    const double received = position < 0 ? -2 * speed : 2 * speed;
    position = position < 0 ? -position : 2 * length - position;
    speed = -speed;
    return received;
}

struct Gas {
    Vec2 size;
    std::vector<Particle> particles;
    double time = 0.0;
    double received = 0.0;

    void step(double dt) {
        for (Particle& p : particles) {
            p.position.x += p.velocity.x * dt;
            p.position.y += p.velocity.y * dt;
            received += bounce(p.position.x, p.velocity.x, size.x);
            received += bounce(p.position.y, p.velocity.y, size.y);
        }
        time += dt;
    }

    double pressure() const {
        return received / (time * 2 * (size.x + size.y));
    }

    double temperature() const {
        double energy = 0.0;
        for (const Particle& p : particles) {
            energy += (p.velocity.x * p.velocity.x + p.velocity.y * p.velocity.y) / 2;
        }
        return energy / static_cast<double>(particles.size());
    }
};

double sumOfPlaces(const Gas& gas) {
    double places = 0.0;
    for (const Particle& p : gas.particles) {
        places += p.position.x + p.position.y;
    }
    return places;
}

double decimals(double x) {
    return x - std::floor(x);
}

Gas fill(int count, Vec2 size, double speed) {
    Gas gas{.size = size, .particles = {}};
    for (int i = 1; i <= count; ++i) {
        const Vec2 position{.x = size.x * decimals(i * std::sqrt(2.0)), .y = size.y * decimals(i * std::sqrt(3.0))};
        const double angle = 2 * std::numbers::pi * decimals(i * std::sqrt(5.0));
        const double v = speed * (0.5 + decimals(i * std::sqrt(7.0)));
        gas.particles.push_back(
            {.position = position, .velocity = {.x = v * std::cos(angle), .y = v * std::sin(angle)}});
    }
    return gas;
}

int main(int count, char** arguments) {
    if (count != 2) {
        std::puts("particle_box <steps>");
        return 1;
    }
    const int steps = std::atoi(arguments[1]);
    Gas gas = fill(1000, {.x = 2, .y = 1}, 1.0);
    for (int i = 0; i < steps; ++i) {
        gas.step(0.01);
    }
    std::printf("%.17g %.17g %.17g\n", gas.pressure(), gas.temperature(), sumOfPlaces(gas));
}
