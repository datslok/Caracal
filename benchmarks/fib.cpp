// Fibonacci as examples/fib.car has it, in C++, for tools/benchmark.py, built with -DSIZE=<which number>.

#include <cstdint>
#include <cstdio>

std::int64_t fib(std::int64_t n) {
    if (n < 2) {
        return n;
    }
    return fib(n - 1) + fib(n - 2);
}

int main() {
    std::printf("%lld\n", static_cast<long long>(fib(SIZE)));
}
