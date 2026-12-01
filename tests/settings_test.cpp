#include "test.h"

#include "base/settings.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// A settings tree of every kind of field, standing in for the compiler's own until its layers bring theirs.
namespace {

enum class Shape { Circle, Square, Star };

struct Codegen {
    int optimise = 2;
    bool debugInfo = true;
};

struct Sample {
    Codegen codegen;
    std::string name = "x";
    Shape shape = Shape::Circle;
    std::uint8_t small = 5;
};

void visit(Sample& sample, base::SettingsVisitor& visitor) {
    visitor.group("codegen", [&] {
        visitor.field("optimise", "How hard to optimise", sample.codegen.optimise, {.min = 0, .max = 3});
        visitor.field("debugInfo", "Keep the lines for the debugger", sample.codegen.debugInfo);
    });
    visitor.field("name", "A short name", sample.name, {.maxBytes = 4});
    visitor.choice("shape", "A shape", sample.shape, std::array{"circle", "square", "star"});
    visitor.field("small", "A count that fits a byte", sample.small, {.min = 0, .max = 1000});
}

std::vector<std::string> apply(Sample& sample, const std::vector<base::SettingAssignment>& assignments) {
    return base::applySettings([&](base::SettingsVisitor& visitor) { visit(sample, visitor); }, assignments);
}

} // namespace

TEST(aSettingIsSetByItsDottedName) {
    Sample sample;
    CHECK(apply(sample, {{.name = "codegen.optimise", .value = "3"}}).empty());
    CHECK_EQUAL(sample.codegen.optimise, 3);
}

TEST(eachKindOfFieldReadsItsValue) {
    Sample sample;
    std::vector<std::string> problems = apply(sample, {{.name = "codegen.debugInfo", .value = "false"},
                                                       {.name = "name", .value = "abc"},
                                                       {.name = "shape", .value = "star"},
                                                       {.name = "small", .value = "200"}});
    CHECK(problems.empty());
    CHECK_EQUAL(sample.codegen.debugInfo, false);
    CHECK_EQUAL(sample.name, std::string("abc"));
    CHECK(sample.shape == Shape::Star);
    CHECK_EQUAL(sample.small, 200);
}

TEST(aNameThatIsNoSettingIsAProblem) {
    Sample sample;
    std::vector<std::string> problems =
        apply(sample, {{.name = "codegen.nope", .value = "1"}, {.name = "codegen", .value = "1"}});
    REQUIRE_EQUAL(problems.size(), 2);
    CHECK_EQUAL(problems[0], std::string("unknown setting 'codegen.nope': caracal settings lists them"));
    CHECK_EQUAL(problems[1], std::string("unknown setting 'codegen': caracal settings lists them"));
}

TEST(aWholeNumberOutsideItsLimitsOrNotANumberIsAProblem) {
    Sample sample;
    for (const char* value : {"4", "-1", "2x", "", " 2", "1.5"}) {
        std::vector<std::string> problems = apply(sample, {{.name = "codegen.optimise", .value = value}});
        REQUIRE_EQUAL(problems.size(), 1);
        CHECK_EQUAL(problems[0],
                    "'codegen.optimise' takes a whole number from 0 to 3, not '" + std::string(value) + "'");
    }
    CHECK_EQUAL(sample.codegen.optimise, 2);
}

// A field's limits never reach past what its type holds: a byte takes at most 255, whatever the limits say.
TEST(aWholeNumberIsLimitedToItsTypeToo) {
    Sample sample;
    std::vector<std::string> problems = apply(sample, {{.name = "small", .value = "256"}});
    REQUIRE_EQUAL(problems.size(), 1);
    CHECK_EQUAL(problems[0], std::string("'small' takes a whole number from 0 to 255, not '256'"));
    CHECK_EQUAL(sample.small, 5);
}

TEST(trueOrFalseOnly) {
    Sample sample;
    std::vector<std::string> problems = apply(sample, {{.name = "codegen.debugInfo", .value = "yes"}});
    REQUIRE_EQUAL(problems.size(), 1);
    CHECK_EQUAL(problems[0], std::string("'codegen.debugInfo' takes true or false, not 'yes'"));
    CHECK_EQUAL(sample.codegen.debugInfo, true);
}

TEST(aChoiceTakesOnlyItsNames) {
    Sample sample;
    std::vector<std::string> problems = apply(sample, {{.name = "shape", .value = "Square"}});
    REQUIRE_EQUAL(problems.size(), 1);
    CHECK_EQUAL(problems[0], std::string("'shape' takes circle, square or star, not 'Square'"));
    CHECK(sample.shape == Shape::Circle);
}

TEST(textPastItsLimitIsAProblem) {
    Sample sample;
    std::vector<std::string> problems = apply(sample, {{.name = "name", .value = "abcde"}});
    REQUIRE_EQUAL(problems.size(), 1);
    CHECK_EQUAL(problems[0], std::string("'name' takes text of at most 4 bytes, not 'abcde'"));
    CHECK_EQUAL(sample.name, std::string("x"));
}

// Assignments apply in order, so the last of two for one setting wins, and problems come in the order given.
TEST(assignmentsApplyInOrder) {
    Sample sample;
    std::vector<std::string> problems = apply(sample, {{.name = "codegen.optimise", .value = "1"},
                                                       {.name = "b", .value = "1"},
                                                       {.name = "a", .value = "1"},
                                                       {.name = "codegen.optimise", .value = "0"}});
    REQUIRE_EQUAL(problems.size(), 2);
    CHECK(problems[0].contains("'b'"));
    CHECK(problems[1].contains("'a'"));
    CHECK_EQUAL(sample.codegen.optimise, 0);
}

TEST(theListingNamesEverySettingInOrder) {
    Sample sample;
    sample.shape = Shape::Square;
    std::vector<std::string> lines =
        base::listSettings([&](base::SettingsVisitor& visitor) { visit(sample, visitor); });
    REQUIRE_EQUAL(lines.size(), 5);
    CHECK_EQUAL(lines[0], std::string("codegen.optimise = 2  (0 to 3)  How hard to optimise"));
    CHECK_EQUAL(lines[1], std::string("codegen.debugInfo = true  (true or false)  Keep the lines for the debugger"));
    CHECK_EQUAL(lines[2], std::string("name = x  (text, at most 4 bytes)  A short name"));
    CHECK_EQUAL(lines[3], std::string("shape = square  (circle, square or star)  A shape"));
    CHECK_EQUAL(lines[4], std::string("small = 5  (0 to 255)  A count that fits a byte"));
}
