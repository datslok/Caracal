#include "driver/run.h"

#include "base/settings.h"
#include "driver/command_line.h"
#include "driver/version.h"
#include "pipeline/settings.h"

#include <vector>

namespace driver {

namespace {

std::string settingsListing(const base::SettingsWalk& walk) {
    std::vector<std::string> lines = base::listSettings(walk);
    if (lines.empty()) {
        return "No settings yet.\n";
    }
    std::string text;
    for (const std::string& line : lines) {
        text += line + "\n";
    }
    return text;
}

} // namespace

RunResult runCaracal(std::span<const std::string_view> arguments) {
    CommandLine line = parseCommandLine(arguments, aliases);
    pipeline::Settings settings;
    base::SettingsWalk walk = [&](base::SettingsVisitor& visitor) { pipeline::visit(settings, visitor); };

    std::vector<std::string> problems = line.problems;
    std::vector<std::string> settingProblems = base::applySettings(walk, line.assignments);
    problems.insert(problems.end(), settingProblems.begin(), settingProblems.end());
    if (!problems.empty()) {
        RunResult result = {.exitCode = 1};
        for (const std::string& problem : problems) {
            result.errors += "caracal: " + problem + "\n";
        }
        return result;
    }

    switch (line.command) {
    case Command::Version:
        return {.output = versionText() + "\n"};
    case Command::Settings:
        return {.output = settingsListing(walk)};
    case Command::Help:
        break;
    }
    return {.output = helpText(aliases)};
}

} // namespace driver
