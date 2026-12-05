#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Message tests (docs/architecture/testing.md): a .car file holds its expected messages as comments, each on the
// line above the line it is about: `# message at 7: unknown-name: `prnt` isn't defined (4)`, the column, the
// message's stable name, its text and the length it underlines. Under it, each help line (`# help: …`) and its
// fix, if any (`# fix maybe: 7:11 (4) "fib"`: line, column, length in bytes, the new text quoted, edits split by
// commas). Notes come before the help: `# note at 2:7: made by the call (13)`, or `# note: …` for none. These turn
// a file into its code and back.

struct PlacedEdit {
    std::uint32_t line = 1;
    std::uint32_t column = 1;
    std::uint32_t length = 0;
    std::string text;
};

struct PlacedFix {
    std::string sureness;
    std::vector<PlacedEdit> edits = {};
};

struct PlacedHelp {
    std::string text;
    std::optional<PlacedFix> fix = std::nullopt;
};

struct PlacedSpan {
    std::uint32_t line = 1;
    std::uint32_t column = 1;
    std::uint32_t length = 0;
};

struct PlacedNote {
    std::string text;
    std::optional<PlacedSpan> place = std::nullopt;
};

struct PlacedMessage {
    std::uint32_t line = 1;
    std::uint32_t column = 1;
    std::string kind;
    std::string text;
    std::uint32_t length = 0;
    std::vector<PlacedNote> notes = {};
    std::vector<PlacedHelp> help = {};
};

// The file with every message comment taken out: the code the front end is run on.
std::string withoutMessageComments(std::string_view fileText);

// The code with each message's comment put on the line above its line, indented as that line, in the order given;
// messages past the last line go at the end. A file in step with the compiler is unchanged by
// withMessageComments(withoutMessageComments(file), its messages).
std::string withMessageComments(std::string_view code, const std::vector<PlacedMessage>& messages);

// The stable name of each message comment in a file (`unknown-name`), in order, for the check that every kind of
// message has a test.
std::vector<std::string> messageKindsIn(std::string_view fileText);
