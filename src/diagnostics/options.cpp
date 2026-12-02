#include "diagnostics/options.h"

namespace diagnostics {

void visit(Options& options, base::SettingsVisitor& visitor) {
    visitor.choice("messageFormat", "How messages are written: human for people, short for editors, json for tools",
                   options.format, messageFormatNames);
    visitor.choice("color", "Colour in messages: auto colours only a terminal, and NO_COLOR turns it off",
                   options.color, colorNames);
    visitor.field("maxErrors", "How many errors a run shows before it stops showing them; 0 shows every one",
                  options.maxErrors, {.min = 0, .max = 1000000});
}

} // namespace diagnostics
