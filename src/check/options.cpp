#include "check/options.h"

namespace check {

void visit(Options& options, base::SettingsVisitor& visitor) {
    visitor.field("maxCallNotes", "How many calls an error inside a copy names; 0 names every one",
                  options.maxCallNotes, {.min = 0, .max = 1000000});
}

} // namespace check
