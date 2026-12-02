#include "test.h"

#include "base/position.h"
#include "diagnostics/collector.h"
#include "diagnostics/kind.h"

#include <string>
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
