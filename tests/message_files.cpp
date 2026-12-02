#include "message_files.h"

#include <format>

namespace {

const std::string_view commentStart = "# message at ";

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

std::string commentFor(const PlacedMessage& message, std::string_view indentation) {
    return std::format("{}{}{}: {}: {} ({})\n", indentation, commentStart, message.column, message.kind, message.text,
                       message.length);
}

} // namespace

std::string withoutMessageComments(std::string_view fileText) {
    std::string code;
    for (std::string_view line : linesOf(fileText)) {
        if (messageCommentBody(line).empty()) {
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
