// How fast the lexer and the parser are (docs/architecture/lexer.md, parser.md): not a test, run by hand on a
// release build, build/release/front_speed.exe. It lexes and parses a generated file of everyday Caracal several
// times and prints each one's best run.

#include "base/interner.h"
#include "diagnostics/collector.h"
#include "lex/tokenized_file.h"
#include "parse/parse.h"
#include "source/source_files.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <iostream>
#include <string>

namespace {

constexpr int blocks = 100'000;
constexpr int runs = 5;

// A few lines of the code the front end meets most: names, numbers, operators, calls, a block, a comment, Greek and
// a power.
std::string generatedFile() {
    std::string text;
    for (int block = 0; block < blocks; ++block) {
        text += std::format("velocity{0} := velocity{0} + gravity * dt  # one step\n", block);
        text += std::format("if \U000003B8{0} \U00002264 0.5e-3 and count{0} != 0x1F:\n", block);
        text += std::format("    total{0} = f(a, b + c, (d))^2 + x\U000000B2 / 3.25\n", block);
    }
    return text;
}

using Clock = std::chrono::steady_clock;

double secondsSince(Clock::time_point start) {
    return std::chrono::duration<double>(Clock::now() - start).count();
}

void printSpeed(const char* what, double megabytes, std::size_t tokens, double seconds) {
    std::cout << std::format("{}: best of {} runs {:.1f} ms, {:.0f} MB/s, {:.1f} ns a token\n", what, runs,
                             seconds * 1e3, megabytes / seconds, seconds * 1e9 / static_cast<double>(tokens));
}

} // namespace

int main() {
    const std::string text = generatedFile();
    double bestLexing = 1e9;
    double bestParsing = 1e9;
    std::size_t tokens = 0;
    std::size_t nodes = 0;
    for (int run = 0; run < runs; ++run) {
        source::SourceFiles files;
        base::Interner names;
        diagnostics::Collector collector;
        const source::FileId file = *files.add("speed.car", text, collector);
        const Clock::time_point lexStart = Clock::now();
        const lex::TokenizedFile lexed = lex::tokenize(files, file, names, collector);
        bestLexing = std::min(bestLexing, secondsSince(lexStart));
        const Clock::time_point parseStart = Clock::now();
        const parse::Tree tree = parse::parseFile(lexed, files, collector);
        bestParsing = std::min(bestParsing, secondsSince(parseStart));
        tokens = lexed.tokens.size();
        nodes = tree.size();
        if (!collector.empty()) {
            std::cerr << "the generated file gave messages\n";
            return 1;
        }
    }
    const double megabytes = static_cast<double>(text.size()) / 1e6;
    std::cout << std::format("{:.1f} MB, {} tokens, {} nodes\n", megabytes, tokens, nodes);
    printSpeed("lexing", megabytes, tokens, bestLexing);
    printSpeed("parsing", megabytes, tokens, bestParsing);
    return 0;
}
