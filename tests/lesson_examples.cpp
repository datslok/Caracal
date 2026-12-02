#include "lesson_examples.h"

#include <charconv>
#include <format>

namespace {

// A fenced block as written: its language, the notes after it, its text with each line's end kept.
struct Block {
    int line = 0;
    std::string language = "";
    std::vector<std::string> notes = {};
    std::string text = "";
    // Only blank lines between this block and the one before.
    bool followsDirectly = false;
};

std::vector<std::string> words(std::string_view text) {
    std::vector<std::string> found;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t start = text.find_first_not_of(' ', at);
        if (start == std::string_view::npos) {
            break;
        }
        const std::size_t end = std::min(text.find(' ', start), text.size());
        found.emplace_back(text.substr(start, end - start));
        at = end;
    }
    return found;
}

bool isBlank(std::string_view line) {
    return line.find_first_not_of(' ') == std::string_view::npos;
}

// Every fenced block, in order. A fence is a line starting with three backticks; the block ends at a line of just
// three backticks.
std::vector<Block> blocksIn(std::string_view markdown, std::vector<std::string>& problems) {
    std::vector<Block> blocks;
    std::optional<Block> open;
    bool onlyBlankSinceLast = false;
    int lineNumber = 0;
    std::size_t at = 0;
    while (at < markdown.size()) {
        const std::size_t end = std::min(markdown.find('\n', at), markdown.size());
        const std::string_view line = markdown.substr(at, end - at);
        at = end + 1;
        ++lineNumber;
        if (open) {
            if (line == "```") {
                blocks.push_back(std::move(*open));
                open.reset();
                onlyBlankSinceLast = true;
            } else {
                open->text += std::string(line) + "\n";
            }
        } else if (line.starts_with("```")) {
            std::vector<std::string> info = words(line.substr(3));
            open = Block{.line = lineNumber, .followsDirectly = onlyBlankSinceLast};
            if (!info.empty()) {
                open->language = info.front();
                open->notes.assign(info.begin() + 1, info.end());
            }
        } else if (!isBlank(line)) {
            onlyBlankSinceLast = false;
        }
    }
    if (open) {
        problems.push_back(std::format("line {}: the block is never closed", open->line));
    }
    return blocks;
}

// Applies the car block's notes to its example; a note it doesn't know is a problem, not ignored.
void applyNotes(const Block& block, LessonExample& example, bool& exitGiven, std::vector<std::string>& problems) {
    for (const std::string& note : block.notes) {
        if (note.starts_with("file=") && note.ends_with(".car") && note.size() > 9) {
            example.fileName = note.substr(5);
            continue;
        }
        if (note.starts_with("exit=")) {
            const std::string_view digits = std::string_view(note).substr(5);
            const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), example.exitCode);
            if (error == std::errc() && end == digits.data() + digits.size()) {
                exitGiven = true;
                continue;
            }
        }
        problems.push_back(
            std::format("line {}: `{}` isn't a note a car block takes (file=name.car, exit=N)", block.line, note));
    }
}

} // namespace

LessonExamples lessonExamples(std::string_view markdown) {
    LessonExamples result;
    const std::vector<Block> blocks = blocksIn(markdown, result.problems);
    bool exitGiven = false;
    for (std::size_t index = 0; index < blocks.size(); ++index) {
        const Block& block = blocks[index];
        if (block.language == "car") {
            result.examples.push_back({.line = block.line, .program = block.text});
            exitGiven = false;
            applyNotes(block, result.examples.back(), exitGiven, result.problems);
            continue;
        }
        if (block.language != "output" && block.language != "error") {
            continue;
        }
        const bool afterItsProgram = index > 0 && block.followsDirectly &&
                                     (blocks[index - 1].language == "car" ||
                                      (block.language == "error" && blocks[index - 1].language == "output" &&
                                       index > 1 && blocks[index - 2].language == "car"));
        if (!afterItsProgram) {
            result.problems.push_back(
                std::format("line {}: an {} block must come right after its car block", block.line, block.language));
            continue;
        }
        LessonExample& example = result.examples.back();
        if (block.language == "output") {
            example.output = block.text;
        } else {
            example.errors = block.text;
            if (!exitGiven) {
                example.exitCode = 1;
            }
        }
    }
    return result;
}
