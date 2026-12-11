#pragma once

#include "check/scopes.h"
#include "diagnostics/collector.h"
#include "program/types.h"

#include <optional>

namespace check {

/*
 * A type that couldn't be worked out holds why (docs/research/ERROR_RECEIPTS.md): the error type after a message,
 * the unknown type where it waits for a call. Made only here, from the cause; the docs check refuses any other making.
 * A receipt is empty, so any proves a message was told: the first one kept stands for every error type.
 */
class BrokenTypes {
public:
    program::Type make(ErrorCause cause);
    // The cause it was made from; a compiler bug for any other type.
    ErrorCause causeOf(program::Type type) const;

private:
    std::optional<diagnostics::Reported> receipt;
};

bool isBroken(program::Type type);

} // namespace check
