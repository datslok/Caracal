// The drum of examples/membrane.car in C++, for tools/benchmark.py, built with -DSIZE=<the finest grid>.

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <numbers>
#include <utility>
#include <vector>

using Grid = std::vector<std::vector<double>>;

struct Mode {
    int across;
    int down;
    double amplitude;

    double height(double x, double y, double t) const {
        const double k = across * std::numbers::pi;
        const double l = down * std::numbers::pi;
        return amplitude * std::sin(k * x) * std::sin(l * y) * std::cos(std::sqrt(k * k + l * l) * t);
    }
};

double exact(double x, double y, double t) {
    return Mode{.across = 1, .down = 1, .amplitude = 1.0}.height(x, y, t) +
           Mode{.across = 3, .down = 2, .amplitude = 0.35}.height(x, y, t);
}

double share(int i, int n) {
    return static_cast<double>(i) / n;
}

Grid drum(int n) {
    Grid u;
    for (int j = 0; j <= n; ++j) {
        std::vector<double> row;
        for (int i = 0; i <= n; ++i) {
            const bool inside = 0 < i && i < n && 0 < j && j < n;
            row.push_back(inside ? exact(share(i, n), share(j, n), 0.0) : 0.0);
        }
        u.push_back(std::move(row));
    }
    return u;
}

// One step in time: each point of `old` becomes the next one, from `u` and its four neighbours there.
void advance(Grid& old, const Grid& u, double factor) {
    for (std::size_t j = 1; j < u.size() - 1; ++j) {
        const std::vector<double>& above = u[j - 1];
        const std::vector<double>& here = u[j];
        const std::vector<double>& below = u[j + 1];
        std::vector<double>& next = old[j];
        for (std::size_t i = 1; i < here.size() - 1; ++i) {
            const double neighbours = here[i - 1] + here[i + 1] + above[i] + below[i];
            next[i] = 2 * here[i] - next[i] + factor * (neighbours - 4 * here[i]);
        }
    }
}

double error(const Grid& u) {
    const int n = static_cast<int>(u.size()) - 1;
    double total = 0.0;
    for (int j = 1; j < n; ++j) {
        for (int i = 1; i < n; ++i) {
            const double off = u[j][i] - exact(share(i, n), share(j, n), 1.0);
            total += off * off;
        }
    }
    return std::sqrt(total) / n;
}

double solve(int n) {
    Grid u = drum(n);
    Grid old = u;
    for (int step = 1; step <= 2 * n; ++step) {
        advance(old, u, step == 1 ? 0.125 : 0.25);
        std::swap(old, u);
    }
    return error(u);
}

int main() {
    double previous = solve(16);
    for (int size = 32; size <= SIZE; size *= 2) {
        const double now = solve(size);
        std::printf("%d %.17g %.17g\n", size, now, previous / now);
        previous = now;
    }
}
