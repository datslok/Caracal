#include "test.h"

#include "driver/command_line.h"
#include "driver/run.h"
#include "driver/version.h"
#include "pipeline/settings.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace {

// An alias table standing in for caracal's own, which is empty until code generation brings -O.
constexpr std::array<driver::Alias, 1> sampleAliases = {
    driver::Alias{.flag = "-O2", .name = "codegen.optimise", .value = "2"}};

driver::CommandLine parse(std::vector<std::string_view> arguments) {
    return driver::parseCommandLine(arguments, sampleAliases);
}

} // namespace

TEST(noArgumentsAsksForHelp) {
    driver::CommandLine line = parse({});
    CHECK(line.command == driver::Command::Help);
    CHECK(line.problems.empty());
}

TEST(eachCommandIsRead) {
    CHECK(parse({"--version"}).command == driver::Command::Version);
    CHECK(parse({"--help"}).command == driver::Command::Help);
    CHECK(parse({"settings"}).command == driver::Command::Settings);
}

// The value is everything after the first =, so a value may hold one itself.
TEST(setTakesNameEqualsValue) {
    driver::CommandLine line = parse({"settings", "--set", "codegen.optimise=3", "--set", "a=b=c"});
    CHECK(line.problems.empty());
    REQUIRE_EQUAL(line.assignments.size(), 2);
    CHECK_EQUAL(line.assignments[0].name, std::string("codegen.optimise"));
    CHECK_EQUAL(line.assignments[0].value, std::string("3"));
    CHECK_EQUAL(line.assignments[1].name, std::string("a"));
    CHECK_EQUAL(line.assignments[1].value, std::string("b=c"));
}

TEST(setWithoutNameEqualsValueIsAProblem) {
    driver::CommandLine missing = parse({"--set"});
    REQUIRE_EQUAL(missing.problems.size(), 1);
    CHECK_EQUAL(missing.problems[0], std::string("--set needs name=value"));
    for (std::string_view word : {"optimise", "=3"}) {
        driver::CommandLine line = parse({"--set", word});
        REQUIRE_EQUAL(line.problems.size(), 1);
        CHECK_EQUAL(line.problems[0], "--set needs name=value, not '" + std::string(word) + "'");
    }
}

TEST(anAliasIsItsSet) {
    driver::CommandLine line = parse({"-O2"});
    CHECK(line.problems.empty());
    REQUIRE_EQUAL(line.assignments.size(), 1);
    CHECK_EQUAL(line.assignments[0].name, std::string("codegen.optimise"));
    CHECK_EQUAL(line.assignments[0].value, std::string("2"));
}

TEST(unknownOptionsAndCommandsAreProblems) {
    driver::CommandLine line = parse({"--nope", "build", "-O9"});
    REQUIRE_EQUAL(line.problems.size(), 3);
    CHECK_EQUAL(line.problems[0], std::string("unknown option '--nope': caracal --help lists them"));
    CHECK_EQUAL(line.problems[1], std::string("unknown command 'build': caracal --help lists them"));
    CHECK_EQUAL(line.problems[2], std::string("unknown option '-O9': caracal --help lists them"));
}

TEST(twoCommandsAreAProblem) {
    driver::CommandLine line = parse({"--version", "settings"});
    REQUIRE_EQUAL(line.problems.size(), 1);
    CHECK_EQUAL(line.problems[0], std::string("one command at a time: --version, then settings"));
}

TEST(helpListsTheCommandsAndEachAlias) {
    std::string help = driver::helpText(sampleAliases);
    for (std::string_view part : {"caracal --version", "caracal --help", "caracal settings", "--set name=value", "-O2",
                                  "--set codegen.optimise=2"}) {
        CHECK(help.contains(part));
    }
}

// The whole run, as main does it: the answer printed, problems on the error stream, the exit code.
TEST(aRunPrintsTheVersion) {
    driver::RunResult result = driver::runCaracal(std::vector<std::string_view>{"--version"});
    CHECK_EQUAL(result.exitCode, 0);
    CHECK_EQUAL(result.output, driver::versionText() + "\n");
    CHECK_EQUAL(result.errors, std::string(""));
}

TEST(aRunWithProblemsPrintsEachAndFails) {
    driver::RunResult result = driver::runCaracal(std::vector<std::string_view>{"--set", "x=1", "--nope"});
    CHECK_EQUAL(result.exitCode, 1);
    CHECK_EQUAL(result.output, std::string(""));
    const std::string option = "caracal: unknown option '--nope': caracal --help lists them\n";
    const std::string setting = "caracal: unknown setting 'x': caracal settings lists them\n";
    CHECK_EQUAL(result.errors, option + setting);
}

TEST(aRunListsTheSettings) {
    driver::RunResult result = driver::runCaracal(std::vector<std::string_view>{"settings"});
    CHECK_EQUAL(result.exitCode, 0);
    const std::string takes = "runName =   (text, at most 64 bytes)  ";
    const std::string about = "A name for this run, seen in the process list; Claude's runs are named claude\n";
    const std::string optimize =
        "optimize = 2  (0 to 3)  How hard LLVM optimises the program: 0 compiles fastest, 3 tries hardest\n";
    const std::string processor =
        std::string("processor = x86-64-v2  (x86-64-v2, x86-64-v3 or x86-64-v4)  ") +
        "The oldest processors the program runs on: x86-64-v2 has every PC since about 2008\n";
    const std::string format = std::string("messageFormat = human  (human, short or json)  ") +
                               "How messages are written: human for people, short for editors, json for tools\n";
    const std::string color = std::string("color = auto  (auto, always or never)  ") +
                              "Colour in messages: auto colours only a terminal, and NO_COLOR turns it off\n";
    const std::string maxErrors = std::string("maxErrors = 20  (0 to 1000000)  ") +
                                  "How many errors a run shows before it stops showing them; 0 shows every one\n";
    CHECK_EQUAL(result.output, takes + about + optimize + processor + format + color + maxErrors);
}

// The decided names (docs/design/errors.md): `--set maxErrors`, `--set color=never`, `--set messageFormat=json`.
TEST(theMessageSettingsTakeTheirDecidedNames) {
    pipeline::Settings settings;
    const base::SettingsWalk walk = [&](base::SettingsVisitor& visitor) { pipeline::visit(settings, visitor); };
    const std::vector<std::string> problems = base::applySettings(walk, {{.name = "maxErrors", .value = "5"},
                                                                         {.name = "color", .value = "never"},
                                                                         {.name = "messageFormat", .value = "json"}});
    CHECK(problems.empty());
    CHECK_EQUAL(settings.diagnostics.maxErrors, 5);
    CHECK(settings.diagnostics.color == diagnostics::Color::never);
    CHECK(settings.diagnostics.format == diagnostics::MessageFormat::json);
}

// Claude's runs carry --set runName=claude, so the Stop hook can tell them from the user's (docs/design/building.md).
TEST(aRunTakesItsName) {
    driver::RunResult result =
        driver::runCaracal(std::vector<std::string_view>{"--version", "--set", "runName=claude"});
    CHECK_EQUAL(result.exitCode, 0);
    CHECK_EQUAL(result.errors, std::string(""));
}

TEST(aRunWithNoArgumentsPrintsHelp) {
    driver::RunResult result = driver::runCaracal(std::vector<std::string_view>{});
    CHECK_EQUAL(result.exitCode, 0);
    CHECK_EQUAL(result.output, driver::helpText(driver::aliases));
}
