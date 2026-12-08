#include "driver/learn.h"

#include <algorithm>
#include <format>

namespace driver {

namespace {

// The narrowest terminal in common use.
constexpr std::size_t lineWidth = 80;

// Characters, not bytes: those that go on from the one before aren't counted.
std::size_t charactersIn(std::string_view text) {
    return static_cast<std::size_t>(
        std::ranges::count_if(text, [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

// The first line, taken off the text.
std::string_view takeLine(std::string_view& text) {
    const std::size_t end = std::min(text.find('\n'), text.size());
    const std::string_view line = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    return line;
}

// `**` taken out, except inside backticks, where it is code.
std::string withoutBold(std::string_view line) {
    std::string text;
    bool code = false;
    for (std::size_t at = 0; at < line.size(); ++at) {
        code = code != (line[at] == '`');
        if (!code && line.substr(at).starts_with("**")) {
            ++at;
            continue;
        }
        text += line[at];
    }
    return text;
}

// A paragraph or a list's line, broken between words; a list's goes on under its words.
std::string wrapped(std::string_view line) {
    const std::string indent(line.starts_with("- ") ? 2 : 0, ' ');
    std::string text;
    std::size_t width = 0;
    while (!line.empty()) {
        const std::size_t end = std::min(line.find(' '), line.size());
        const std::string_view word = line.substr(0, end);
        line.remove_prefix(std::min(end + 1, line.size()));
        const std::size_t wordWidth = charactersIn(word);
        if (width > 0 && width + 1 + wordWidth > lineWidth) {
            text += "\n" + indent;
            width = indent.size();
        } else if (width > 0) {
            text += ' ';
            ++width;
        }
        text += word;
        width += wordWidth;
    }
    return text + "\n";
}

// `**Next:** [Loops](05-loops.md)` as the command showing it.
std::string nextLesson(std::string_view line) {
    const std::size_t start = line.find("](") + std::string_view("](05-").size();
    return std::format("Next: caracal learn {}\n", line.substr(start, line.rfind(".md)") - start));
}

std::string heading(std::string_view title, char underline) {
    return std::format("{}\n{}\n", title, std::string(charactersIn(title), underline));
}

std::string_view titleOf(const Lesson& lesson) {
    std::string_view text = lesson.markdown;
    return takeLine(text).substr(std::string_view("# ").size());
}

std::string_view blockLabel(std::string_view fence) {
    return fence == "```output" ? "It prints:\n\n" : fence == "```error" ? "Caracal says:\n\n" : "";
}

} // namespace

const Lesson* lessonNamed(std::string_view name) {
    const auto found = std::ranges::find(lessons(), name, &Lesson::name);
    return found == lessons().end() ? nullptr : &*found;
}

std::string lessonList() {
    std::size_t longest = 0;
    for (const Lesson& lesson : lessons()) {
        longest = std::max(longest, lesson.name.size());
    }
    std::string text = "Learn Caracal, one short page at a time:\n\n";
    for (const Lesson& lesson : lessons()) {
        text += std::format("  caracal learn {:<{}}  {}\n", lesson.name, longest, titleOf(lesson));
    }
    return text;
}

std::string terminalText(std::string_view markdown) {
    std::string text;
    bool code = false;
    while (!markdown.empty()) {
        const std::string_view line = takeLine(markdown);
        if (line.starts_with("```")) {
            text += code ? "" : blockLabel(line);
            code = !code;
        } else if (line.empty()) {
            text += "\n";
        } else if (code) {
            text += std::format("    {}\n", line);
        } else if (line.starts_with("# ")) {
            text += heading(line.substr(2), '=');
        } else if (line.starts_with("## ")) {
            text += heading(line.substr(3), '-');
        } else if (line.starts_with("**Next:**")) {
            text += nextLesson(line);
        } else {
            text += wrapped(withoutBold(line));
        }
    }
    return text;
}

} // namespace driver
