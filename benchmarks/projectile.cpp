// The thrown ball of examples/projectile.car in C++, for tools/benchmark.py, built with -DSIZE=<steps a second>.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <numbers>

constexpr double g = 9.81;
constexpr double dt = 1.0 / SIZE;

int main() {
    const double speed = 20.0;
    const double angle = 45 * std::numbers::pi / 180;

    double x = 0.0;
    double y = 0.0;
    const double vx = speed * std::cos(angle);
    double vy = speed * std::sin(angle);

    std::int64_t step = 0;
    while (y >= 0) {
        if (step % (SIZE / 4) == 0) {
            std::printf("%.2f %.2f %.2f\n", static_cast<double>(step) * dt, x, y);
        }
        vy -= g * dt;
        x += vx * dt;
        y += vy * dt;
        ++step;
    }
    std::printf("%lld %.17g %.17g\n", static_cast<long long>(step), x, y);
}
