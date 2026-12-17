#include "step_record.h"

namespace test {

void recordStep(std::string_view) {}

std::string recordedStep(const std::filesystem::path&) {
    return "";
}

} // namespace test
