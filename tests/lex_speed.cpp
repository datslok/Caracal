// How fast the lexer is (docs/architecture/lexer.md): not a test, run by hand on a release build,
// build/release/lex_speed.exe. It lexes a generated file of everyday Caracal several times and prints the best run.

#include "base/interner.h"
#include "diagnostics/collector.h"
#include "lex/tokenized_file.h"
#include "source/source_files.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <iostream>
#include <string>

namespace {

constexpr int blocks = 100'000;
constexpr int runs = 5;

// A few lines of the code the lexer meets most: names, numbers, operators, a block, a comment, Greek and a power.
std::string generatedFile() {
    std::string text;
    for (int block = 0; block < blocks; ++block) {
        text += std::format("velocity{0} := velocity{0} + gravity * dt  # one step\n", block);
        text += std::format("if \U000003B8{0} \U00002264 0.5e-3 and count{0} != 0x1F:\n", block);
        text += std::format("    total{0} = f(a, [b, c], {{d}})^2 + x\U000000B2 / 3.25\n", block);
    }
    return text;
}

} // namespace

int main() {
    const std::string text = generatedFile();
    double bestSeconds = 1e9;
    std::size_t tokens = 0;
    for (int run = 0; run < runs; ++run) {
        source::SourceFiles files;
        base::Interner names;
        diagnostics::Collector collector;
        const source::FileId file = *files.add("speed.car", text, collector);
        const auto start = std::chrono::steady_clock::now();
        const lex::TokenizedFile lexed = lex::tokenize(files, file, names, collector);
        const std::chrono::duration<double> taken = std::chrono::steady_clock::now() - start;
        bestSeconds = std::min(bestSeconds, taken.count());
        tokens = lexed.tokens.size();
        if (!collector.empty()) {
            std::cerr << "the generated file gave messages\n";
            return 1;
        }
    }
    const double megabytes = static_cast<double>(text.size()) / 1e6;
    std::cout << std::format("{:.1f} MB, {} tokens: best of {} runs {:.1f} ms, {:.0f} MB/s, {:.1f} ns a token\n",
                             megabytes, tokens, runs, bestSeconds * 1e3, megabytes / bestSeconds,
                             bestSeconds * 1e9 / static_cast<double>(tokens));
    return 0;
}
