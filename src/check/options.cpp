#include "check/options.h"

namespace check {

void visit(Options& options, base::SettingsVisitor& visitor) {
    visitor.field("maxCallNotes", "How many calls an error inside a copy names; 0 names every one",
                  options.maxCallNotes, {.min = 0, .max = 1000000});
    visitor.field("maxCopyDepth", "How many copies of one function a chain of calls may hold, each asking for the next",
                  options.maxCopyDepth, {.min = 1, .max = 100000});
    // Past 16, a tuple doubling at each level would take too long to write out.
    visitor.field("maxTypeDepth",
                  "How deep a type in a message shows tuples inside tuples; deeper ones are written \U00002026",
                  options.maxTypeDepth, {.min = 1, .max = 16});
}

} // namespace check
