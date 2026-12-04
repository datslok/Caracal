#include "test.h"

#include "compile_helpers.h"

#include <string>
#include <vector>

// `const`: a number with a name, worked out while compiling (docs/design/syntax.md).

namespace {

// Each message's stable name, in the order of the source.
std::vector<std::string> messages(const std::string& text) {
    auto front = runFrontEnd(text, Through::check);
    std::vector<std::string> names;
    for (const diagnostics::Diagnostic& message : front->collector.sorted()) {
        names.emplace_back(diagnostics::stableName(message.kind));
    }
    return names;
}

using Messages = std::vector<std::string>;

} // namespace

// The broken line names `g`, not the word `const`, so its uses stay silent.
TEST(aBrokenConstsUsesStaySilent) {
    CHECK_EQUAL(messages("const g := 1 +\nprint(g)\n"), (Messages{"expected-expression"}));
}
