#pragma once

#include "compile_helpers.h"
#include "test.h"

#include <cstdint>
#include <memory>
#include <string>

// Whether the function made for `comparison`, by `sign`, goes through the lists `source` makes one element at a time.
inline bool comparesOneByOne(const std::string& source, const std::string& comparison, const std::string& sign) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(source + "print(" + comparison + ")\n");
    CHECK_EQUAL(front->collector.errorCount(), 0U);
    for (std::uint32_t index = 0; index < front->program.functions.size(); ++index) {
        const program::Function& function = front->program.functions[program::FunctionId{.value = index}];
        for (std::uint32_t at = 0; function.written == sign && at < function.instructions.size(); ++at) {
            const program::InstructionId id{.value = at};
            if (function.instructions[id].op == program::Op::loopStart) {
                return true;
            }
        }
    }
    return false;
}
