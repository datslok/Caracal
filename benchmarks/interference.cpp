// The two slits of examples/interference.car in C++, for tools/benchmark.py, built with -DSIZE=<steps>.

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <numbers>
#include <utility>
#include <vector>

constexpr int width = 256;
constexpr int height = 241;
constexpr int barrier = 84;
constexpr int screen = 180;
constexpr int halfGap = 14;
constexpr int radius = 4;
constexpr double dt = 0.4;

// Our own, as the example's: with std::complex the program took half as long again.
struct Complex {
    double re;
    double im;

    double density() const {
        return re * re + im * im;
    }

    Complex inverse() const {
        const double scale = 1 / density();
        return {.re = re * scale, .im = -im * scale};
    }
};

Complex operator+(Complex a, Complex b) {
    return {.re = a.re + b.re, .im = a.im + b.im};
}

Complex operator-(Complex a, Complex b) {
    return {.re = a.re - b.re, .im = a.im - b.im};
}

Complex operator*(Complex a, Complex b) {
    return {.re = a.re * b.re - a.im * b.im, .im = a.re * b.im + a.im * b.re};
}

Complex operator*(Complex a, double s) {
    return {.re = a.re * s, .im = a.im * s};
}

using Wave = std::vector<std::vector<Complex>>;

// Mode 1 opens the upper slit, 2 the lower, 3 both.
bool isOpen(int x, int y, int mode) {
    const int d = y - 120;
    const bool upper = mode != 2 && -radius <= d + halfGap && d + halfGap <= radius;
    const bool lower = mode != 1 && -radius <= d - halfGap && d - halfGap <= radius;
    return x != barrier || upper || lower;
}

Complex packet(int x, int y) {
    const int dx = x - 42;
    if (dx <= -40 || 40 <= dx) {
        return {.re = 0, .im = 0};
    }
    const double a = 1 + std::cos(std::numbers::pi * dx / 40);
    const double b = 1 + std::cos(std::numbers::pi * (y - 120) / 120);
    const double phase = 0.70 * dx;
    return Complex{.re = std::cos(phase), .im = std::sin(phase)} * (a * b);
}

// One step in time along a line, down it once and back up. The lists are made afresh for each line, as in the example.
void solveLine(std::vector<Complex>& line, const std::vector<double>& open, double duration) {
    const Complex diagonal{.re = 1, .im = duration};
    const Complex coupling{.re = 0, .im = duration / 2};
    std::vector<Complex> gains;
    std::vector<Complex> values;
    Complex gain{.re = 0, .im = 0};
    Complex value{.re = 0, .im = 0};
    for (std::size_t j = 0; j < line.size(); ++j) {
        const Complex weight = (diagonal - coupling * gain).inverse() * open[j];
        gain = coupling * weight;
        value = (line[j] + coupling * value) * weight;
        gains.push_back(gain);
        values.push_back(value);
    }

    Complex solved{.re = 0, .im = 0};
    for (std::size_t j = line.size(); j-- > 0;) {
        solved = values[j] + gains[j] * solved;
        line[j] = solved * 2 - line[j];
    }
}

struct Tank {
    Wave wave;
    std::vector<std::vector<double>> open;

    void alongRows(double duration) {
        for (int y = 0; y < height; ++y) {
            solveLine(wave[y], open[y], duration);
        }
    }

    void alongColumns(double duration) {
        for (int x = 0; x < width; ++x) {
            std::vector<Complex> column;
            std::vector<double> columnOpen;
            for (int y = 0; y < height; ++y) {
                column.push_back(wave[y][x]);
                columnOpen.push_back(open[y][x]);
            }
            solveLine(column, columnOpen, duration);
            for (int y = 0; y < height; ++y) {
                wave[y][x] = column[y];
            }
        }
    }

    void advance(double duration) {
        alongRows(duration / 2);
        alongColumns(duration);
        alongRows(duration / 2);
    }

    void report(int mode, int step) const {
        double total = 0.0;
        double passed = 0.0;
        for (const std::vector<Complex>& row : wave) {
            for (int x = 0; x < width; ++x) {
                total += row[x].density();
                if (x > barrier) {
                    passed += row[x].density();
                }
            }
        }
        std::printf("1 %d %d %.17g %.17g\n", mode, step, total, passed);
    }
};

Tank fill(int mode) {
    Tank tank;
    double total = 0.0;
    for (int y = 0; y < height; ++y) {
        std::vector<Complex> row;
        std::vector<double> open;
        for (int x = 0; x < width; ++x) {
            row.push_back(packet(x, y));
            open.push_back(isOpen(x, y, mode) ? 1.0 : 0.0);
            total += row.back().density();
        }
        tank.wave.push_back(std::move(row));
        tank.open.push_back(std::move(open));
    }
    const double scale = 1 / std::sqrt(total);
    for (std::vector<Complex>& row : tank.wave) {
        for (Complex& z : row) {
            z = z * scale;
        }
    }
    return tank;
}

double errorAfterRunningBack(const Wave& wave, const Wave& start) {
    double residual = 0.0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            residual += (wave[y][x] - start[y][x]).density();
        }
    }
    return std::sqrt(residual);
}

// Gives back what the screen saw: the density there, added up over time.
std::vector<double> experiment(int mode) {
    Tank tank = fill(mode);
    const Wave start = tank.wave;
    std::vector<double> seen(height, 0.0);

    tank.report(mode, 0);
    for (int step = 1; step <= SIZE; ++step) {
        tank.advance(dt);
        for (int y = 0; y < height; ++y) {
            seen[y] += dt * tank.wave[y][screen].density();
        }
    }
    tank.report(mode, SIZE);

    if (mode == 3) {
        for (int step = 1; step <= SIZE; ++step) {
            tank.advance(-dt);
        }
        std::printf("2 %d\n", errorAfterRunningBack(tank.wave, start) < 1e-9 ? 1 : 0);
    }
    return seen;
}

int main() {
    for (int mode = 1; mode <= 3; ++mode) {
        const std::vector<double> seen = experiment(mode);
        double total = 0.0;
        for (int y = 0; y < height; ++y) {
            total += y * seen[y];
        }
        std::printf("%.17g\n", total);
    }
}
