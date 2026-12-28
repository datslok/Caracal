// Two areas of examples/integrate.car in C++, for tools/benchmark.py, built with -DSIZE=<strips> and
// -DPART=<circle or sine>.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <numbers>

template <class Curve>
double integrate(Curve f, double a, double b) {
    const double width = (b - a) / SIZE;
    double total = 0.0;
    for (std::int64_t i = 0; i < SIZE; ++i) {
        total += f(a + (static_cast<double>(i) + 0.5) * width);
    }
    return total * width;
}

double circle() {
    return 2 * integrate([](double x) { return std::sqrt(1 - x * x); }, -1, 1);
}

double sine() {
    return integrate([](double x) { return std::sin(x); }, 0, std::numbers::pi);
}

int main() {
    std::printf("%.17g\n", PART());
}
