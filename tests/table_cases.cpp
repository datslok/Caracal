#include "table_cases.h"

#include "compile_helpers.h"
#include "process_helpers.h"
#include "test.h"

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <span>

namespace {

std::string joined(const std::string& setup, std::span<const Case> cases) {
    std::string text = setup;
    for (const Case& one : cases) {
        text += one.code;
    }
    return text;
}

ProgramRun runCases(const std::filesystem::path& folder, const std::string& setup, std::span<const Case> cases,
                    int optimize) {
    std::ofstream(folder / "cases.car", std::ios::binary) << joined(setup, cases);
    return runCaracal(folder, std::format(L"run cases.car --set timeout=4 --set optimize={}", optimize));
}

// One case that fails by itself, found by halving, so a crash among thousands of lines names its line.
std::string oneFailing(std::span<const Case> cases, const std::function<bool(std::span<const Case>)>& fails) {
    while (cases.size() > 1) {
        const std::span<const Case> firstHalf = cases.first(cases.size() / 2);
        cases = fails(firstHalf) ? firstHalf : cases.subspan(cases.size() / 2);
    }
    return fails(cases) ? cases.front().code : "only all the lines together: ";
}

// A run's first error, past its warnings.
std::string firstError(const std::string& errors) {
    const std::size_t start = std::min(errors.find("error"), errors.size());
    return errors.substr(start, errors.find('\n', start) - start);
}

Lines linesOf(const std::string& text) {
    Lines lines;
    for (std::size_t start = 0; start < text.size();) {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

// The same, checked again without those refused while one is left that should be: a use after a move is told only in a
// file with no other mistake.
std::optional<std::vector<bool>> refusedInRounds(const std::string& setup, const std::vector<Case>& cases) {
    std::optional<std::vector<bool>> refused = refusedCases(setup, cases);
    while (refused && !refused->back()) {
        std::vector<Case> left;
        std::vector<std::size_t> places;
        bool oneIsMissing = false;
        for (std::size_t index = 0; index < cases.size(); ++index) {
            if (!(*refused)[index]) {
                left.push_back(cases[index]);
                places.push_back(index);
                oneIsMissing = oneIsMissing || !cases[index].answer;
            }
        }
        const std::optional<std::vector<bool>> more =
            oneIsMissing && left.size() < cases.size() ? refusedCases(setup, left) : std::vector<bool>{};
        if (!more) {
            return std::nullopt;
        }
        if (!std::ranges::contains(*more, true)) {
            break;
        }
        for (std::size_t index = 0; index < places.size(); ++index) {
            (*refused)[places[index]] = (*more)[index];
        }
        refused->back() = more->back();
    }
    return refused;
}

} // namespace

std::optional<std::vector<bool>> refusedCases(const std::string& setup, std::span<const Case> cases) try {
    std::vector<std::size_t> caseOfLine(static_cast<std::size_t>(std::ranges::count(setup, '\n')), cases.size());
    for (std::size_t index = 0; index < cases.size(); ++index) {
        caseOfLine.insert(caseOfLine.end(), static_cast<std::size_t>(std::ranges::count(cases[index].code, '\n')),
                          index);
    }
    // One more, for a mistake in the setup itself.
    std::vector<bool> refused(cases.size() + 1, false);
    // Every call named, not only the first and last few.
    const auto front = runFrontEnd(joined(setup, cases), Through::check, {}, {.maxCallNotes = 0});
    const auto caseAt = [&](base::Span span) { return caseOfLine[front->files.locate(span.start).line - 1]; };
    for (const diagnostics::Diagnostic& message : front->collector.sorted()) {
        if (diagnostics::severity(message.kind) != diagnostics::Severity::error) {
            continue;
        }
        bool isACases = false;
        if (caseAt(*message.span) == cases.size()) {
            for (const diagnostics::Note& note : message.notes) {
                if (note.span && caseAt(*note.span) < cases.size()) {
                    refused[caseAt(*note.span)] = true;
                    isACases = true;
                }
            }
        }
        if (!isACases) {
            refused[caseAt(*message.span)] = true;
        }
    }
    return refused;
} catch (const std::exception&) {
    return std::nullopt;
}

void checkEveryCase(const std::string& name, const std::string& setup, const std::vector<Case>& cases,
                    const std::vector<int>& levels) {
    const std::optional<std::vector<bool>> refused = refusedInRounds(setup, cases);
    if (!refused) {
        const auto crashes = [&](std::span<const Case> some) { return !refusedCases(setup, some); };
        CHECK_EQUAL("the checker crashes on: " + oneFailing(cases, crashes), "");
        return;
    }
    REQUIRE(!refused->back());
    Lines wrong;
    std::vector<Case> accepted;
    for (std::size_t index = 0; index < cases.size(); ++index) {
        const Case& one = cases[index];
        if ((*refused)[index] == one.answer.has_value()) {
            wrong.push_back(((*refused)[index] ? "refused: " : "not refused: ") + one.code);
        } else if (one.answer) {
            accepted.push_back(one);
        }
    }
    const std::filesystem::path folder = freshFolder(name);
    for (const int optimize : levels) {
        const ProgramRun run = runCases(folder, setup, accepted, optimize);
        if (run.exitCode != 0) {
            const auto fails = [&](std::span<const Case> some) {
                return runCases(folder, setup, some, optimize).exitCode != 0;
            };
            wrong.push_back(std::format("exit code {} at -O{}: {}{}", run.exitCode, optimize,
                                        oneFailing(accepted, fails), firstError(run.errors)));
            continue;
        }
        const Lines printed = linesOf(run.output);
        std::size_t next = 0;
        for (const Case& one : accepted) {
            std::string answer;
            for (std::size_t line = 0; line < linesOf(*one.answer).size(); ++line) {
                REQUIRE(next < printed.size());
                answer += (line == 0 ? "" : "\n") + printed[next++];
            }
            if (answer != *one.answer) {
                wrong.push_back(std::format("{} at -O{}, not {}: {}", answer, optimize, *one.answer, one.code));
            }
        }
        REQUIRE_EQUAL(next, printed.size());
    }
    const std::size_t count = wrong.size();
    wrong.resize(std::min<std::size_t>(count, 60));
    CHECK_EQUAL(wrong, Lines{});
    CHECK_EQUAL(count, 0);
}
