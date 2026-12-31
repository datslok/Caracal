// The solar system of examples/planets.car in C++, for tools/benchmark.py, built with -DSIZE=<years>.

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <numbers>
#include <vector>

constexpr double G = 4 * std::numbers::pi * std::numbers::pi;

struct Vec2 {
    double x;
    double y;

    double length() const {
        return std::sqrt(x * x + y * y);
    }
};

Vec2 operator+(Vec2 a, Vec2 b) {
    return {.x = a.x + b.x, .y = a.y + b.y};
}

Vec2 operator-(Vec2 a, Vec2 b) {
    return {.x = a.x - b.x, .y = a.y - b.y};
}

Vec2 operator*(Vec2 v, double k) {
    return {.x = v.x * k, .y = v.y * k};
}

struct Body {
    double mass;
    Vec2 position;
    Vec2 velocity;
    std::vector<double> laps = {};

    void move(double dt, double time) {
        const double before = position.y;
        position = position + velocity * dt;
        if (before < 0 && 0 <= position.y) {
            laps.push_back(time);
        }
    }
};

// The cube multiplied out, the quickest way in C++, where the example's ³ is the nearest number to the true cube.
void pull(Body& a, Body& b, double dt) {
    const Vec2 gap = b.position - a.position;
    const double r = gap.length();
    const Vec2 push = gap * (G * dt / (r * r * r));
    a.velocity = a.velocity + push * b.mass;
    b.velocity = b.velocity - push * a.mass;
}

struct System {
    std::vector<Body> bodies;
    double time = 0.0;

    void step(double dt) {
        const std::size_t n = bodies.size();
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = i + 1; j < n; ++j) {
                pull(bodies[i], bodies[j], dt);
            }
        }
        time += dt;
        for (Body& body : bodies) {
            body.move(dt, time);
        }
    }
};

Body planet(double mass, double distance) {
    return {.mass = mass,
            .position = {.x = distance, .y = 0},
            .velocity = {.x = 0, .y = std::sqrt(G * (1 + mass) / distance)}};
}

// The barycenter at rest in (0, 0), as in the example.
void putBarycenterAtRest(std::vector<Body>& bodies) {
    double mass = 0.0;
    Vec2 center{.x = 0, .y = 0};
    Vec2 momentum{.x = 0, .y = 0};
    for (const Body& body : bodies) {
        mass += body.mass;
        center = center + body.position * body.mass;
        momentum = momentum + body.velocity * body.mass;
    }
    for (Body& body : bodies) {
        body.position = body.position - center * (1 / mass);
        body.velocity = body.velocity - momentum * (1 / mass);
    }
}

int main() {
    System system{.bodies = {{.mass = 1, .position = {.x = 0, .y = 0}, .velocity = {.x = 0, .y = 0}},
                             planet(1.7e-7, 0.387),
                             planet(2.4e-6, 0.723),
                             planet(3.0e-6, 1.0),
                             planet(3.2e-7, 1.524),
                             planet(9.5e-4, 5.203)}};
    putBarycenterAtRest(system.bodies);
    while (system.time < SIZE) {
        system.step(0.0005);
    }
    double places = 0.0;
    for (const Body& body : system.bodies) {
        places += body.position.x + body.position.y;
    }
    std::printf("%.17g %zu\n", places, system.bodies[1].laps.size());
}
