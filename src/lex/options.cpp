#include "lex/options.h"

#include <format>

namespace lex {

void visit(Options& options, base::SettingsVisitor& visitor) {
    visitor.field("wholeNumberBits",
                  "Bits a written whole number, or a step in working one out, may take while compiling",
                  options.wholeNumberBits, {.min = fewestWholeNumberBits, .max = mostWholeNumberBits});
}

std::string tooLargeToWorkOut(std::string_view text, const Options& options) {
    return std::format("`{}` is too large to work out while compiling; the limit is {} bits", text,
                       options.wholeNumberBits);
}

// Twice the limit, while the setting allows it.
std::vector<diagnostics::Help> largerLimitHelp(const Options& options) {
    if (options.wholeNumberBits * 2 > mostWholeNumberBits) {
        return {};
    }
    return {{.text = std::format("a larger limit: `--set wholeNumberBits={}`", options.wholeNumberBits * 2)}};
}

} // namespace lex
