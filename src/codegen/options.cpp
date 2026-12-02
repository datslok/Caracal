#include "codegen/options.h"

namespace codegen {

void visit(Options& options, base::SettingsVisitor& visitor) {
    visitor.field("optimize", "How hard LLVM optimises the program: 0 compiles fastest, 3 tries hardest",
                  options.optimize, {.min = 0, .max = 3});
    visitor.choice("processor", "The oldest processors the program runs on: x86-64-v2 has every PC since about 2008",
                   options.processor, processorNames);
}

} // namespace codegen
