#include "check/broken_types.h"

#include <stdexcept>
#include <variant>

namespace check {

program::Type BrokenTypes::make(ErrorCause cause) {
    if (const auto* told = std::get_if<diagnostics::Reported>(&cause)) {
        receipt = receipt.value_or(*told);
        return program::Type::error;
    }
    return program::Type::unknown;
}

ErrorCause BrokenTypes::causeOf(program::Type type) const {
    if (type == program::Type::error) {
        return receipt.value();
    }
    if (type == program::Type::unknown) {
        return Unknown();
    }
    throw std::logic_error("a cause asked of a type that isn't broken");
}

bool isBroken(program::Type type) {
    return type == program::Type::error || type == program::Type::unknown;
}

} // namespace check
