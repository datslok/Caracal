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

// An alias table standing in for caracal's own: one with its value, one taking the next word as its value.
constexpr std::array<driver::Alias, 2> sampleAliases = {
    driver::Alias{.flag = "-O2", .name = "codegen.optimise", .value = "2"},
    driver::Alias{.flag = "-o", .name = "output", .value = ""}};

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

TEST(runAndBuildTakeTheirFile) {
    driver::CommandLine run = parse({"run", "fib.car"});
    CHECK(run.problems.empty());
    CHECK(run.command == driver::Command::Run);
    CHECK_EQUAL(run.source, std::string("fib.car"));
    driver::CommandLine build = parse({"--set", "optimize=0", "build", "sims/fib.car"});
    CHECK(build.problems.empty());
    CHECK(build.command == driver::Command::Build);
    CHECK_EQUAL(build.source, std::string("sims/fib.car"));
}

TEST(anAliasWithoutAValueTakesTheNextWord) {
    driver::CommandLine line = parse({"build", "fib.car", "-o", "game.exe"});
    CHECK(line.problems.empty());
    REQUIRE_EQUAL(line.assignments.size(), 1);
    CHECK_EQUAL(line.assignments[0].name, std::string("output"));
    CHECK_EQUAL(line.assignments[0].value, std::string("game.exe"));
    driver::CommandLine missing = parse({"build", "fib.car", "-o"});
    REQUIRE_EQUAL(missing.problems.size(), 1);
    CHECK_EQUAL(missing.problems[0], std::string("-o needs a value, as in -o game.exe"));
}

TEST(runAndBuildNeedOneFile) {
    driver::CommandLine none = parse({"run"});
    REQUIRE_EQUAL(none.problems.size(), 1);
    CHECK_EQUAL(none.problems[0], std::string("run needs a .car file, as in caracal run fib.car"));
    driver::CommandLine two = parse({"build", "a.car", "b.car"});
    REQUIRE_EQUAL(two.problems.size(), 1);
    CHECK_EQUAL(two.problems[0], std::string("one file at a time: a.car, then b.car"));
}

TEST(unknownOptionsAndCommandsAreProblems) {
    driver::CommandLine line = parse({"--nope", "make", "-O9"});
    REQUIRE_EQUAL(line.problems.size(), 3);
    CHECK_EQUAL(line.problems[0], std::string("unknown option '--nope': caracal --help lists them"));
    CHECK_EQUAL(line.problems[1], std::string("unknown command 'make': caracal --help lists them"));
    CHECK_EQUAL(line.problems[2], std::string("unknown option '-O9': caracal --help lists them"));
}

TEST(twoCommandsAreAProblem) {
    driver::CommandLine line = parse({"--version", "settings"});
    REQUIRE_EQUAL(line.problems.size(), 1);
    CHECK_EQUAL(line.problems[0], std::string("one command at a time: --version, then settings"));
}

TEST(helpListsTheCommandsAndEachAlias) {
    std::string help = driver::helpText(sampleAliases);
    for (std::string_view part :
         {"caracal run fib.car", "caracal build fib.car", "caracal --version", "caracal --help", "caracal settings",
          "--set name=value", "-O2", "--set codegen.optimise=2", "-o <value>", "--set output=<value>"}) {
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
    const std::string timeout = std::string("timeout = 0  (0 to 604800)  ") +
                                "Seconds before caracal run stops the program, exit code 124; 0 waits for ever\n";
    const std::string output = std::string("output =   (text, at most 32767 bytes)  ") +
                               "Where caracal build writes the program; empty for fib.exe in the current folder\n";
    const std::string timeReport = std::string("timeReport = false  (true or false)  ") +
                                   "Prints how long each stage of compiling took, on standard error\n";
    const std::string cacheFolder = std::string("cache.folder =   (text, at most 32767 bytes)  ") +
                                    "Where built programs are kept; empty for the folder per user, " +
                                    "%LOCALAPPDATA%\\caracal\n";
    const std::string useCache = std::string("cache.use = true  (true or false)  ") +
                                 "Runs the program found in the cache; off, it is always built again\n";
    const std::string keepDays =
        "cache.keepDays = 5  (1 to 3650)  Programs unused this many days are deleted from the cache\n";
    const std::string wholeNumberBits =
        std::string("wholeNumberBits = 4096  (64 to 65536)  ") +
        "Bits a written whole number, or a step in working one out, may take while compiling\n";
    const std::string maxCallNotes = std::string("maxCallNotes = 10  (0 to 1000000)  ") +
                                     "How many calls an error inside a copy names; 0 names every one\n";
    const std::string maxCopyDepth =
        std::string("maxCopyDepth = 128  (1 to 100000)  ") +
        "How many copies of one function a chain of calls may hold, each asking for the next\n";
    const std::string maxTypeDepth =
        std::string("maxTypeDepth = 3  (1 to 16)  ") +
        "How deep a type in a message shows tuples inside tuples; deeper ones are written \U00002026\n";
    const std::string optimize =
        "optimize = 2  (0 to 3)  How hard LLVM optimises the program: 0 compiles fastest, 3 tries hardest\n";
    const std::string processor =
        std::string("processor = x86-64-v2  (x86-64-v2, x86-64-v3 or x86-64-v4)  ") +
        "The oldest processors the program runs on: x86-64-v2 has every PC since about 2008\n";
    const std::string overflowRoom = std::string("stackOverflowRoomKilobytes = 32  (8 to 1024)  ") +
                                     "Stack in KB kept back for printing a stack overflow's error\n";
    const std::string largestValue = std::string("largestValueBytes = 32  (0 to 1048576)  ") +
                                     "Tuples and structs of more bytes are passed by address\n" +
                                     "largestValueNumbers = 8  (0 to 1048576)  " +
                                     "Tuples and structs of more numbers are passed by address\n";
    const std::string heap = std::string("checkedHeap = true  (true or false)  ") +
                             "Checks the heap and reports leaks; on for run and test, off for build\n" +
                             "leakStacks = false  (true or false)  " +
                             "With checkedHeap, the leak report shows the calls that made each leaked block\n" +
                             "freeLists = true  (true or false)  " +
                             "Frees each list after its last use; off only to try the leak report\n";
    const std::string windows = std::string("showWindows = true  (true or false)  ") +
                                "Shows the windows a program opens; off, they are drawn in but never seen\n" +
                                "windowFrames = 0  (0 to 1073741824)  " +
                                "Frames after which a program's windows close by themselves; 0 for never\n";
    const std::string ahead = std::string("checkLoopsAhead = true  (true or false)  ") +
                              "Asks before a loop whether every index in it fits, and runs it without checks if so\n" +
                              "largestLoopCopied = 300  (0 to 1000000)  " +
                              "The largest loop copied for that, in LLVM's instructions\n";
    const std::string stack = std::string("stackMegabytes = 8  (1 to 1024)  ") +
                              "The program's stack in MB, the same on every system; memory is used only as it fills\n";
    const std::string format = std::string("messageFormat = human  (human, short or json)  ") +
                               "How messages are written: human for people, short for editors, json for tools\n";
    const std::string color = std::string("color = auto  (auto, always or never)  ") +
                              "Colour in messages: auto colours only a terminal, and NO_COLOR turns it off\n";
    const std::string maxErrors = std::string("maxErrors = 20  (0 to 1000000)  ") +
                                  "How many errors a run shows before it stops showing them; 0 shows every one\n";
    CHECK_EQUAL(result.output, takes + about + timeout + output + timeReport + useCache + cacheFolder + keepDays +
                                   wholeNumberBits + maxCallNotes + maxCopyDepth + maxTypeDepth + overflowRoom +
                                   largestValue + heap + windows + optimize + ahead + processor + stack + format +
                                   color + maxErrors);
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
