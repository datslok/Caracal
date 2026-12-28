// The bouncing ball of examples/bounce.car in C++, for tools/benchmark.py, built with -DSIZE=<balls>.

#include <cstdio>
#include <vector>

constexpr double kept = 0.8;

int main() {
    double total = 0.0;
    for (int ball = 1; ball <= SIZE; ++ball) {
        std::vector<double> heights = {10.0 + ball * 1e-6};
        while (heights.back() * (kept * kept) >= 0.01) {
            heights.push_back(heights.back() * (kept * kept));
        }
        double path = -heights[0];
        for (double h : heights) {
            path += 2 * h;
        }
        total += path;
    }
    std::printf("%.17g\n", total);
}
