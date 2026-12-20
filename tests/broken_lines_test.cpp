#include "test.h"

#include "compile_helpers.h"
#include "process_helpers.h"

#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <vector>

namespace {

// The program with a character no line can hold at the end of one line, before its comment; empty for a line with no
// code.
std::string withLineBroken(const std::string& text, std::size_t start, std::size_t end) {
    const std::string_view line = std::string_view(text).substr(start, end - start);
    const std::size_t comment = line.find('#');
    const std::size_t codeEnd = line.substr(0, comment).find_last_not_of(' ');
    if (codeEnd == std::string_view::npos) {
        return {};
    }
    std::string broken = text;
    broken.insert(start + codeEnd + 1, " $");
    return broken;
}

} // namespace

// One mistake, one message: whatever the rest of the program wanted from the line, that it is missing is not told too
// (docs/MISTAKES_FIXED.md).
TEST(aBrokenLineOfAnExampleGivesOneMessage) {
    std::size_t tried = 0;
    for (const std::filesystem::path& path : sortedFiles(repoFolder() / "examples", ".car")) {
        const std::string text = bytesOf(path);
        std::size_t lineNumber = 0;
        for (std::size_t start = 0; start < text.size();) {
            const std::size_t end = std::min(text.find('\n', start), text.size());
            ++lineNumber;
            const std::string broken = withLineBroken(text, start, end);
            start = end + 1;
            if (broken.empty()) {
                continue;
            }
            ++tried;
            const auto front = runFrontEnd(broken);
            const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
            if (messages.size() != 1) {
                std::string all;
                for (const diagnostics::Diagnostic& message : messages) {
                    all += std::format("\n    {}", message.message);
                }
                test::recordFailure("examples/" + path.filename().string(), static_cast<int>(lineNumber),
                                    std::format("broken, it gives {} messages, not one:{}", messages.size(), all));
            }
        }
    }
    CHECK(tried > 300);
}
