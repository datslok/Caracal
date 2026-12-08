#include "diagnostics/print.h"

#include "diagnostics/json.h"
#include "diagnostics/kind.h"
#include "unicode/screen_width.h"
#include "unicode/utf8.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <map>
#include <set>
#include <span>

namespace diagnostics {

namespace {

// The lexer counts a tab as 4 spaces (docs/architecture/lexer.md), so a line is shown with it as 4.
constexpr std::size_t tabWidth = 4;

// How many places text takes on screen: a tab 4, each character as Unicode's widths say (none for a combining mark,
// two for Chinese or an emoji), a broken byte one, as the lexer reports it.
std::size_t screenWidth(std::string_view text) {
    std::size_t width = 0;
    for (std::size_t at = 0; at < text.size();) {
        const unicode::DecodedCharacter character = unicode::decodeUtf8(text, at);
        if (character.codePoint == U'\t') {
            width += tabWidth;
        } else {
            width += character.valid ? static_cast<std::size_t>(unicode::screenWidth(character.codePoint)) : 1;
        }
        at += character.length;
    }
    return width;
}

std::string shown(std::string_view line) {
    std::string text;
    for (const char c : line) {
        if (c == '\t') {
            text.append(tabWidth, ' ');
        } else {
            text += c;
        }
    }
    return text;
}

std::string_view severityName(Severity severity) {
    return severity == Severity::error ? "error" : "warning";
}

// ANSI's colour codes, as Rust paints its messages (from memory): bold red errors, bold yellow warnings, a bold blue
// gutter, a bold cyan `help`, bold green fixes and notes, the message bold.
enum class Ink { error, warning, gutter, help, fix, note, bold };

struct Paint {
    bool on = false;

    std::string operator()(std::string_view text, Ink ink) const {
        if (!on || text.empty()) {
            return std::string(text);
        }
        static constexpr std::string_view codes[] = {"1;31", "1;33", "1;34", "1;36", "1;32", "1;32", "1"};
        return std::format("\x1b[{}m{}\x1b[0m", codes[static_cast<int>(ink)], text);
    }

    std::string severity(Severity severity) const {
        return (*this)(severityName(severity), severity == Severity::error ? Ink::error : Ink::warning);
    }
};

Ink inkOf(Severity severity) {
    return severity == Severity::error ? Ink::error : Ink::warning;
}

// The column of line numbers left of `|`, as wide as the largest number shown.
struct Gutter {
    std::size_t width = 1;
    Paint paint;

    std::string bar() const {
        return paint(std::string(width + 1, ' ') + "|", Ink::gutter) + "\n";
    }

    std::string numbered(std::uint32_t line, std::string_view text) const {
        return paint(std::format("{:>{}} |", line, width), Ink::gutter) + " " + shown(text) + "\n";
    }

    std::string marks(std::size_t indent, std::string_view marks, Ink ink) const {
        return paint(std::string(width + 1, ' ') + "|", Ink::gutter) + " " + std::string(indent, ' ') +
               paint(marks, ink) + "\n";
    }
};

// Where a span ends: the place just after it, or, for one ending at a line's end, on that line.
Place endOf(const Places& places, base::Span span) {
    return places.place({.value = span.start.value + span.length});
}

std::uint32_t lastLineOf(const Places& places, base::Span span) {
    const Place start = places.place(span.start);
    const Place end = endOf(places, span);
    return end.line > start.line && end.byteInLine == 0 ? end.line - 1 : end.line;
}

Gutter gutterFor(const Diagnostic& message, const Places& places, Paint paint) {
    std::uint32_t largest = lastLineOf(places, *message.span);
    for (const Note& note : message.notes) {
        if (note.span) {
            largest = std::max(largest, lastLineOf(places, *note.span));
        }
    }
    for (const Help& help : message.help) {
        if (help.fix) {
            for (const Edit& edit : help.fix->edits) {
                largest = std::max(largest, places.place(edit.span.start).line);
            }
        }
    }
    return {.width = std::to_string(largest).size(), .paint = paint};
}

// The lines a span covers, each underlined over its part; nothing to underline gets one mark where it is.
std::string snippet(const Places& places, base::Span span, const Gutter& gutter, Ink ink) {
    const Place start = places.place(span.start);
    const Place end = endOf(places, span);
    const std::uint32_t lastLine = lastLineOf(places, span);
    std::string text;
    for (std::uint32_t line = start.line; line <= lastLine; ++line) {
        const std::string_view lineText = line == start.line ? start.lineText : places.line(span.start, line);
        const std::size_t from = line == start.line ? start.byteInLine : 0;
        const std::size_t to =
            line == end.line ? std::min<std::size_t>(end.byteInLine, lineText.size()) : lineText.size();
        const std::size_t width = to > from ? screenWidth(lineText.substr(from, to - from)) : 0;
        text += gutter.numbered(line, lineText);
        text +=
            gutter.marks(screenWidth(lineText.substr(0, from)), std::string(std::max<std::size_t>(width, 1), '^'), ink);
    }
    return text;
}

// One line with its edits made, each marked where it lands: `~` under new text, `+` under an insertion.
std::string fixedLine(std::uint32_t line, std::string_view lineText, std::vector<std::pair<Place, const Edit*>> edits,
                      const Gutter& gutter) {
    std::ranges::sort(edits, {}, [](const auto& edit) { return edit.first.byteInLine; });
    std::string fixed;
    std::string marks;
    std::size_t cursor = 0;
    for (const auto& [place, edit] : edits) {
        fixed += lineText.substr(cursor, place.byteInLine - cursor);
        marks.resize(screenWidth(fixed), ' ');
        fixed += edit->text;
        marks.append(screenWidth(edit->text), edit->span.length == 0 ? '+' : '~');
        cursor = std::min<std::size_t>(place.byteInLine + edit->span.length, lineText.size());
    }
    fixed += lineText.substr(cursor);
    // Marks stop at the last edit, so no paint follows the line's end.
    marks.erase(marks.find_last_not_of(' ') + 1);
    const std::size_t indent = marks.find_first_not_of(' ');
    return gutter.numbered(line, fixed) + gutter.marks(indent == std::string::npos ? 0 : indent,
                                                       marks.substr(std::min(indent, marks.size())), Ink::fix);
}

std::string fixLines(const Places& places, const Fix& fix, const Gutter& gutter) {
    std::map<std::uint32_t, std::vector<std::pair<Place, const Edit*>>> byLine;
    for (const Edit& edit : fix.edits) {
        const Place place = places.place(edit.span.start);
        byLine[place.line].emplace_back(place, &edit);
    }
    std::string text = gutter.bar();
    for (const auto& [line, edits] : byLine) {
        text += fixedLine(line, edits.front().first.lineText, edits, gutter);
    }
    return text;
}

std::string helpLine(const Help& help, Paint paint) {
    return paint("help", Ink::help) + ": " + help.text + "\n";
}

// ` --> file:line:column`, then a bar: where a span is, before its lines.
std::string placeLines(const Places& places, base::Span span, const Gutter& gutter) {
    const Place start = places.place(span.start);
    return gutter.paint(std::string(gutter.width, ' ') + "-->", Ink::gutter) +
           std::format(" {}:{}:{}\n", start.fileName, start.line, start.column) + gutter.bar();
}

// Its words, then its place shown as a message's own (docs/design/errors.md).
std::string noteLines(const Note& note, const Places& places, const Gutter& gutter) {
    std::string text = gutter.paint("note", Ink::note) + ": " + note.text + "\n";
    if (note.span) {
        text += placeLines(places, *note.span, gutter) + snippet(places, *note.span, gutter, Ink::note);
    }
    return text;
}

// `newLesson` is the lesson to name under the message, or empty.
std::string humanMessage(const Diagnostic& message, std::string_view newLesson, const Places& places, Paint paint) {
    const Severity severity = diagnostics::severity(message.kind);
    std::string text = paint.severity(severity) + paint(": " + message.message, Ink::bold) + "\n";
    if (!message.span) {
        // No line of code shown, so no gutter: a note's words alone.
        for (const Note& note : message.notes) {
            text += paint("note", Ink::note) + ": " + note.text + "\n";
        }
        for (const Help& help : message.help) {
            text += helpLine(help, paint);
        }
        return text;
    }
    const Gutter gutter = gutterFor(message, places, paint);
    text += placeLines(places, *message.span, gutter);
    text += snippet(places, *message.span, gutter, inkOf(severity));
    for (const Note& note : message.notes) {
        text += noteLines(note, places, gutter);
    }
    if (!message.help.empty() || !newLesson.empty()) {
        text += gutter.bar();
    }
    for (const Help& help : message.help) {
        text += helpLine(help, paint);
        if (help.fix) {
            text += fixLines(places, *help.fix, gutter);
        }
    }
    if (!newLesson.empty()) {
        text += paint("lesson", Ink::help) + std::format(": caracal learn {}\n", newLesson);
    }
    return text;
}

std::string oneLineMessage(const Diagnostic& message, const Places& places, Paint paint) {
    const std::string severity = paint.severity(diagnostics::severity(message.kind));
    if (!message.span) {
        return std::format("{}: {}\n", severity, message.message);
    }
    const Place start = places.place(message.span->start);
    std::string text =
        std::format("{}:{}:{}: {}: {}\n", start.fileName, start.line, start.column, severity, message.message);
    for (const Note& note : message.notes) {
        if (!note.span) {
            text += std::format("{}: {}\n", paint("note", Ink::note), note.text);
            continue;
        }
        const Place at = places.place(note.span->start);
        text += std::format("{}:{}:{}: {}: {}\n", at.fileName, at.line, at.column, paint("note", Ink::note), note.text);
    }
    return text;
}

std::string counted(std::size_t count, std::string_view what) {
    return std::format("{} {}{}", count, what, count == 1 ? "" : "s");
}

std::string summary(std::size_t errors, std::size_t warnings) {
    if (errors > 0 && warnings > 0) {
        return std::format("found {} and {}\n", counted(errors, "error"), counted(warnings, "warning"));
    }
    return std::format("found {}\n", errors > 0 ? counted(errors, "error") : counted(warnings, "warning"));
}

bool isError(const Diagnostic& message) {
    return severity(message.kind) == Severity::error;
}

// How many messages are shown: past the limit's last error, nothing more, warnings included, as the first errors are
// the ones to fix. All are shown when the errors fit.
std::size_t shownCount(const std::vector<Diagnostic>& sorted, std::size_t errors, std::size_t limit) {
    if (errors <= limit) {
        return sorted.size();
    }
    std::size_t errorsSeen = 0;
    for (std::size_t index = 0; index < sorted.size(); ++index) {
        errorsSeen += isError(sorted[index]) ? 1 : 0;
        if (errorsSeen == limit) {
            return index + 1;
        }
    }
    return sorted.size();
}

std::string tooMany(std::size_t limit, Paint paint) {
    return paint.severity(Severity::error) +
           std::format(": too many errors ({}); fix these and run again, or raise --set maxErrors\n", limit);
}

} // namespace

std::string printMessages(const std::vector<Diagnostic>& sorted, const Places& places, const Options& options,
                          bool colored) {
    const Paint paint = {.on = colored};
    const auto errors = static_cast<std::size_t>(std::ranges::count_if(sorted, isError));
    const std::size_t limit = options.maxErrors == 0 ? errors : static_cast<std::size_t>(options.maxErrors);
    const std::span<const Diagnostic> shown(sorted.data(), shownCount(sorted, errors, limit));
    const std::size_t errorsShown = std::min(errors, limit);
    std::string text;
    switch (options.format) {
    case MessageFormat::json:
        // A summary even for a clean run, so a tool always gets a last line to read.
        for (const Diagnostic& message : shown) {
            text += jsonMessage(message, places) + "\n";
        }
        return text + jsonSummary(errors, sorted.size() - errors, errorsShown) + "\n";
    case MessageFormat::oneLine:
        for (const Diagnostic& message : shown) {
            text += oneLineMessage(message, places, paint);
        }
        return errors > limit ? text + tooMany(limit, paint) : text;
    case MessageFormat::human:
        break;
    }
    if (sorted.empty()) {
        return text;
    }
    // Each lesson once a run, under the first message it teaches about.
    std::set<std::string_view> named;
    for (const Diagnostic& message : shown) {
        const std::string_view lesson = diagnostics::lesson(message.kind);
        text += humanMessage(message, named.insert(lesson).second ? lesson : "", places, paint) + "\n";
    }
    if (errors > limit) {
        text += tooMany(limit, paint) + "\n";
    }
    return text + summary(errors, sorted.size() - errors);
}

} // namespace diagnostics
