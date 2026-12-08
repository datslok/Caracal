#include "diagnostics/json.h"

#include "diagnostics/kind.h"
#include "unicode/utf8.h"

#include <format>

namespace diagnostics {

namespace {

// Lines and columns from 1, bytes from 0 in the file; each end just past the span, rustc's way.
std::string span(base::Span span, const Places& places) {
    const Place start = places.place(span.start);
    const Place end = places.place({.value = span.start.value + span.length});
    return std::format(R"({{"file":{},"line":{},"column":{},"endLine":{},"endColumn":{},"byteStart":{},"byteEnd":{}}})",
                       jsonQuoted(start.fileName), start.line, start.column, end.line, end.column, start.byteInFile,
                       end.byteInFile);
}

std::string fix(const Fix& fix, const Places& places) {
    std::string edits;
    for (const Edit& edit : fix.edits) {
        edits += std::format(R"({}{{"span":{},"text":{}}})", edits.empty() ? "" : ",", span(edit.span, places),
                             jsonQuoted(edit.text));
    }
    const std::string_view sureness = fix.sureness == Sureness::sure ? "sure" : "maybe";
    return std::format(R"({{"sureness":"{}","edits":[{}]}})", sureness, edits);
}

std::string help(const Help& help, const Places& places) {
    return std::format(R"({{"message":{},"fix":{}}})", jsonQuoted(help.text),
                       help.fix ? fix(*help.fix, places) : "null");
}

} // namespace

// A JSON string: quotes, backslashes and control characters escaped, other characters left as UTF-8, which JSON
// allows; a broken byte becomes U+FFFD, so the line always parses.
std::string jsonQuoted(std::string_view text) {
    std::string result = "\"";
    for (std::size_t at = 0; at < text.size();) {
        const unicode::DecodedCharacter character = unicode::decodeUtf8(text, at);
        const char32_t c = character.valid ? character.codePoint : U'\U0000FFFD';
        if (c == U'"' || c == U'\\') {
            result += '\\';
            result += static_cast<char>(c);
        } else if (c == U'\n') {
            result += "\\n";
        } else if (c == U'\t') {
            result += "\\t";
        } else if (c == U'\r') {
            result += "\\r";
        } else if (c < 0x20) {
            result += std::format("\\u{:04x}", static_cast<unsigned>(c));
        } else {
            unicode::appendUtf8(c, result);
        }
        at += character.length;
    }
    return result + "\"";
}

std::string jsonMessage(const Diagnostic& message, const Places& places) {
    std::string notes;
    for (const Note& note : message.notes) {
        notes += std::format(R"({}{{"message":{},"span":{}}})", notes.empty() ? "" : ",", jsonQuoted(note.text),
                             note.span ? span(*note.span, places) : "null");
    }
    std::string helps;
    for (const Help& each : message.help) {
        helps += (helps.empty() ? "" : ",") + help(each, places);
    }
    const std::string_view severityName = severity(message.kind) == Severity::error ? "error" : "warning";
    return std::format(
        R"({{"type":"message","kind":"{}","severity":"{}","message":{},"span":{},"notes":[{}],"help":[{}],"lesson":{}}})",
        stableName(message.kind), severityName, jsonQuoted(message.message),
        message.span ? span(*message.span, places) : "null", notes, helps,
        lesson(message.kind).empty() ? "null" : jsonQuoted(lesson(message.kind)));
}

std::string jsonSummary(std::size_t errors, std::size_t warnings, std::size_t errorsShown) {
    return std::format(R"({{"type":"summary","errors":{},"warnings":{},"errorsShown":{}}})", errors, warnings,
                       errorsShown);
}

} // namespace diagnostics
