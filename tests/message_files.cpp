#include "message_files.h"

#include <format>

namespace {

const std::string_view commentStart = "# message at ";
const std::string_view helpStart = "# help: ";
const std::string_view noteStart = "# note";
const std::string_view fixStart = "# fix ";

// The file's lines, each with its line ending; text after the last line ending is a last line without one.
std::vector<std::string_view> linesOf(std::string_view text) {
    std::vector<std::string_view> lines;
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        const std::size_t length = end == std::string_view::npos ? text.size() : end + 1;
        lines.push_back(text.substr(0, length));
        text.remove_prefix(length);
    }
    return lines;
}

std::string_view indentationOf(std::string_view line) {
    return line.substr(0, line.find_first_not_of(' '));
}

// The part of a message comment after `# message at `; empty when the line isn't one.
std::string_view messageCommentBody(std::string_view line) {
    line.remove_prefix(indentationOf(line).size());
    if (!line.starts_with(commentStart)) {
        return {};
    }
    line.remove_prefix(commentStart.size());
    return line;
}

// Whether a line is one of the note, help or fix lines written under a message.
bool isUnderMessageComment(std::string_view line) {
    line.remove_prefix(indentationOf(line).size());
    return line.starts_with(std::string(noteStart) + ": ") || line.starts_with(std::string(noteStart) + " at ") ||
           line.starts_with(helpStart) || line.starts_with(fixStart);
}

// In double quotes, with `"`, `\` and line ends escaped, so any edit's text reads back on one line.
std::string quoted(std::string_view text) {
    std::string result = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') {
            result += '\\';
            result += c;
        } else if (c == '\n') {
            result += "\\n";
        } else {
            result += c;
        }
    }
    return result + "\"";
}

// An edit on its message's line gives only the column: a line number would count the code without the comments,
// which a reader of the file doesn't see.
std::string fixLine(const PlacedFix& fix, std::uint32_t messageLine) {
    std::string line = std::format("{}{}: ", fixStart, fix.sureness);
    for (std::size_t index = 0; index < fix.edits.size(); ++index) {
        const PlacedEdit& edit = fix.edits[index];
        const std::string place =
            edit.line == messageLine ? std::format("{}", edit.column) : std::format("{}:{}", edit.line, edit.column);
        line += std::format("{}{} ({}) {}", index == 0 ? "" : ", ", place, edit.length, quoted(edit.text));
    }
    return line;
}

// `# note at 2:7: made by the call (13)`, the line left out as for a fix's edit; `# note: …` about no place.
std::string noteLine(const PlacedNote& note, std::uint32_t messageLine) {
    if (!note.place) {
        return std::format("{}: {}\n", noteStart, note.text);
    }
    const PlacedSpan& place = *note.place;
    const std::string at =
        place.line == messageLine ? std::format("{}", place.column) : std::format("{}:{}", place.line, place.column);
    return std::format("{} at {}: {} ({})\n", noteStart, at, note.text, place.length);
}

std::string commentFor(const PlacedMessage& message, std::string_view indentation) {
    std::string comment = std::format("{}{}{}: {}: {} ({})\n", indentation, commentStart, message.column, message.kind,
                                      message.text, message.length);
    for (const PlacedNote& note : message.notes) {
        comment += indentation;
        comment += noteLine(note, message.line);
    }
    for (const PlacedHelp& help : message.help) {
        comment += std::format("{}{}{}\n", indentation, helpStart, help.text);
        if (help.fix) {
            comment += std::format("{}{}\n", indentation, fixLine(*help.fix, message.line));
        }
    }
    return comment;
}

} // namespace

std::string withoutMessageComments(std::string_view fileText) {
    std::string code;
    // Note, help and fix lines are the test's only right under a message, so a comment of the test's own that happens
    // to start `# help:` stays.
    bool underMessage = false;
    for (std::string_view line : linesOf(fileText)) {
        if (!messageCommentBody(line).empty()) {
            underMessage = true;
        } else if (!(underMessage && isUnderMessageComment(line))) {
            underMessage = false;
            code += line;
        }
    }
    return code;
}

std::string withMessageComments(std::string_view code, const std::vector<PlacedMessage>& messages) {
    const std::vector<std::string_view> lines = linesOf(code);
    std::vector<std::string> commentsAbove(lines.size() + 1);
    for (const PlacedMessage& message : messages) {
        const std::size_t index = std::min<std::size_t>(message.line - 1, lines.size());
        const std::string_view indentation = index < lines.size() ? indentationOf(lines[index]) : "";
        commentsAbove[index] += commentFor(message, indentation);
    }
    std::string file;
    for (std::size_t index = 0; index < lines.size(); ++index) {
        file += commentsAbove[index];
        file += lines[index];
    }
    file += commentsAbove[lines.size()];
    return file;
}

std::vector<std::string> messageKindsIn(std::string_view fileText) {
    std::vector<std::string> kinds;
    for (std::string_view line : linesOf(fileText)) {
        std::string_view body = messageCommentBody(line);
        const std::size_t kindStart = body.find(": ");
        if (kindStart == std::string_view::npos) {
            continue;
        }
        body.remove_prefix(kindStart + 2);
        kinds.emplace_back(body.substr(0, body.find(':')));
    }
    return kinds;
}
