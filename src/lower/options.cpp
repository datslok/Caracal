#include "lower/options.h"

namespace lower {

void visit(Options& options, base::SettingsVisitor& visitor) {
    visitor.field("stackOverflowRoomKilobytes", "Stack in KB kept back for printing a stack overflow's error",
                  options.stackOverflowRoomKilobytes, {.min = 8, .max = 1024});
}

} // namespace lower
