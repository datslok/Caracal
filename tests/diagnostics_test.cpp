#include "test.h"

#include "base/position.h"
#include "diagnostics/collector.h"
#include "diagnostics/kind.h"

#include <string>
#include <type_traits>
#include <vector>

namespace {

diagnostics::Diagnostic at(std::uint32_t position, std::string message) {
    return {.kind = diagnostics::Kind::cannotReadFile,
            .span = base::Span{.start = {.value = position}, .length = 1},
            .message = std::move(message)};
}

std::vector<std::string> messagesOf(const std::vector<diagnostics::Diagnostic>& sorted) {
    std::vector<std::string> messages;
    for (const diagnostics::Diagnostic& diagnostic : sorted) {
        messages.push_back(diagnostic.message);
    }
    return messages;
}

} // namespace

// Agents match on these names (docs/design/errors.md), so they never change once shipped.
TEST(eachKindHasAStableName) {
    CHECK_EQUAL(diagnostics::stableName(diagnostics::Kind::cannotReadFile), "cannot-read-file");
    CHECK_EQUAL(diagnostics::stableName(diagnostics::Kind::sourceTooLarge), "source-too-large");
}

TEST(eachKindHasASeverity) {
    CHECK(diagnostics::severity(diagnostics::Kind::cannotReadFile) == diagnostics::Severity::error);
}

TEST(aNewCollectorHoldsNothing) {
    diagnostics::Collector collector;
    CHECK(collector.empty());
    CHECK_EQUAL(collector.errorCount(), 0);
    CHECK(collector.sorted().empty());
}

TEST(theCollectorCountsErrors) {
    diagnostics::Collector collector;
    collector.report(at(5, "a"));
    collector.report(at(2, "b"));
    CHECK(!collector.empty());
    CHECK_EQUAL(collector.errorCount(), 2);
}

// A receipt proves an error was told (docs/research/ERROR_RECEIPTS.md): only the collector makes one.
static_assert(!std::is_default_constructible_v<diagnostics::Reported>);

TEST(onlyTellingAnErrorGivesAReceipt) {
    diagnostics::Collector collector;
    CHECK(collector.report(at(1, "an error")).has_value());
    diagnostics::Diagnostic warning = at(2, "a warning");
    warning.kind = diagnostics::Kind::negativeSquareRoot;
    CHECK(!collector.report(warning).has_value());
}

// A message held for later (a copy's, told once every copy is checked) gives its receipt at once, as a promise.
TEST(aHeldErrorIsToldWhenKept) {
    diagnostics::Collector collector;
    const diagnostics::Held held = collector.hold();
    CHECK_EQUAL(collector.unkept(), 1);
    collector.keep(held.promise, at(3, "told later"));
    CHECK_EQUAL(collector.unkept(), 0);
    CHECK_EQUAL(collector.errorCount(), 1);
    CHECK_EQUAL(messagesOf(collector.sorted()), (std::vector<std::string>{"told later"}));
}

// Dropping a held error needs another error's receipt, so a dropped one is still covered by a message.
TEST(aHeldErrorIsDroppedOnlyForAnotherReceipt) {
    diagnostics::Collector collector;
    const diagnostics::Reported cover = *collector.report(at(1, "the first"));
    const diagnostics::Held held = collector.hold();
    collector.drop(held.promise, cover);
    CHECK_EQUAL(collector.unkept(), 0);
    CHECK_EQUAL(messagesOf(collector.sorted()), (std::vector<std::string>{"the first"}));
}

// Sorted by position, so the order never depends on which phase found what first (rule 9).
TEST(messagesComeOutInSourceOrder) {
    diagnostics::Collector collector;
    collector.report(at(30, "third"));
    collector.report(at(10, "first"));
    collector.report(at(20, "second"));
    CHECK_EQUAL(messagesOf(collector.sorted()), (std::vector<std::string>{"first", "second", "third"}));
}

// Two messages at one place keep the order they were reported in: a stable sort.
TEST(messagesAtOnePlaceKeepTheirOrder) {
    diagnostics::Collector collector;
    for (const char* message : {"m1",  "m2",  "m3",  "m4",  "m5",  "m6",  "m7",  "m8",  "m9",  "m10",
                                "m11", "m12", "m13", "m14", "m15", "m16", "m17", "m18", "m19", "m20"}) {
        collector.report(at(7, message));
    }
    collector.report(at(3, "before"));
    const std::vector<std::string> messages = messagesOf(collector.sorted());
    REQUIRE_EQUAL(messages.size(), 21);
    CHECK_EQUAL(messages[0], "before");
    CHECK_EQUAL(messages[1], "m1");
    CHECK_EQUAL(messages[10], "m10");
    CHECK_EQUAL(messages[20], "m20");
}

// A message about no place in the source (a file that can't be read) comes before any that has one.
TEST(messagesWithoutAPlaceComeFirst) {
    diagnostics::Collector collector;
    collector.report(at(0, "at the start"));
    collector.report({.kind = diagnostics::Kind::cannotReadFile, .span = std::nullopt, .message = "nowhere"});
    CHECK_EQUAL(messagesOf(collector.sorted()), (std::vector<std::string>{"nowhere", "at the start"}));
}
