#include "codegen/options.h"

namespace codegen {

void visit(Options& options, base::SettingsVisitor& visitor) {
    visitor.field("optimize", "How hard LLVM optimises the program: 0 compiles fastest, 3 tries hardest",
                  options.optimize, {.min = 0, .max = 3});
    visitor.field("checkLoopsAhead",
                  "Asks before a loop whether every index in it fits, and runs it without checks if so",
                  options.checkLoopsAhead);
    visitor.field("largestLoopCopied", "The largest loop copied for that, in LLVM's instructions",
                  options.largestLoopCopied, {.min = 0, .max = 1'000'000});
    visitor.choice("processor", "The oldest processors the program runs on: x86-64-v2 has every PC since about 2008",
                   options.processor, processorNames);
    visitor.field("stackMegabytes",
                  "The program's stack in MB, the same on every system; memory is used only as it fills",
                  options.stackMegabytes, {.min = 1, .max = 1024});
}

} // namespace codegen
