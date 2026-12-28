#include "lower/options.h"

namespace lower {

void visit(Options& options, base::SettingsVisitor& visitor) {
    visitor.field("stackOverflowRoomKilobytes", "Stack in KB kept back for printing a stack overflow's error",
                  options.stackOverflowRoomKilobytes, {.min = 8, .max = 1024});
    visitor.field("largestValueBytes", "Tuples and structs of more bytes are passed by address",
                  options.largestValueBytes, {.min = 0, .max = 1 << 20});
    visitor.field("largestValueNumbers", "Tuples and structs of more numbers are passed by address",
                  options.largestValueNumbers, {.min = 0, .max = 1 << 20});
    visitor.field("checkedHeap", "Checks the heap and reports leaks; on for run and test, off for build",
                  options.checkedHeap);
    visitor.field("leakStacks", "With checkedHeap, the leak report shows the calls that made each leaked block",
                  options.leakStacks);
    visitor.field("freeLists", "Frees each list after its last use; off only to try the leak report",
                  options.freeLists);
    visitor.field("showWindows", "Shows the windows a program opens; off, they are drawn in but never seen",
                  options.showWindows);
    visitor.field("windowFrames", "Frames after which a program's windows close by themselves; 0 for never",
                  options.windowFrames, {.min = 0, .max = 1 << 30});
}

} // namespace lower
