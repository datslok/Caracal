// A type that couldn't be worked out holds why: made only from a message's receipt, which it gives back
// (docs/research/ERROR_RECEIPTS.md).

#include "test.h"

#include "check/broken_types.h"
#include "diagnostics/collector.h"

#include <stdexcept>
#include <tuple>
#include <variant>

namespace {

diagnostics::Reported toldOne(diagnostics::Collector& collector) {
    return collector
        .report({.kind = diagnostics::Kind::unknownName, .span = std::nullopt, .message = "`q` isn't defined"})
        .value();
}

} // namespace

TEST(aBrokenTypeMadeFromAReceiptGivesItBack) {
    diagnostics::Collector collector;
    check::BrokenTypes broken;
    const program::Type type = broken.make(toldOne(collector));
    CHECK(check::isBroken(type));
    CHECK(std::holds_alternative<diagnostics::Reported>(broken.causeOf(type)));
}

// `nothing`, what `print(1)` gives, is a type, not a broken one.
TEST(aBrokenTypeIsNoOtherType) {
    CHECK(!check::isBroken(program::Type::nothing));
    CHECK(!check::isBroken(program::Type::i64));
    check::BrokenTypes broken;
    bool threw = false;
    try {
        std::ignore = broken.causeOf(program::Type::nothing);
    } catch (const std::logic_error&) {
        threw = true;
    }
    CHECK(threw);
}
