#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Message tests (docs/architecture/testing.md): a .car file holds its expected messages as comments, each on the
// line above the line it is about: `# message at 7: unknown-name: `prnt` isn't defined (4)`, the column, the
// message's stable name, its text and the length it underlines. These turn a file into its code and back.

struct PlacedMessage {
    std::uint32_t line = 1;
    std::uint32_t column = 1;
    std::string kind;
    std::string text;
    std::uint32_t length = 0;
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
