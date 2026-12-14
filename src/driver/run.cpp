#include "driver/run.h"

#include "base/clock.h"
#include "base/settings.h"
#include "base/stage_times.h"
#include "diagnostics/collector.h"
#include "diagnostics/print.h"
#include "driver/color.h"
#include "driver/command_line.h"
#include "driver/learn.h"
#include "driver/libraries.h"
#include "driver/program_cache.h"
#include "driver/start_program.h"
#include "driver/time_report.h"
#include "driver/version.h"
#include "driver/write_text.h"
#include "pipeline/build.h"
#include "pipeline/settings.h"
#include "source/source_files.h"

#include <format>
#include <optional>
#include <vector>

namespace driver {

namespace {

// The exit codes caracal gives itself (docs/design/building.md): 1 when it refuses (mistakes in the code, a bad
// setting), 124 when the timeout stops the program (GNU timeout's). A program's own code is passed on.
constexpr int refusedExitCode = 1;
constexpr int timedOutExitCode = 124;

std::string settingsListing(const base::SettingsWalk& walk) {
    std::string text;
    for (const std::string& line : base::listSettings(walk)) {
        text += line + "\n";
    }
    return text;
}

RunResult refused(std::string errors) {
    return {.errors = std::move(errors), .exitCode = refusedExitCode};
}

std::filesystem::path pathFromText(std::string_view text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

// All that shapes a program besides its sources: Caracal's and LLVM's versions, the compiler itself, the settings of
// every layer that decides what is built or refused (listed by its own visit, so a new setting joins without a line
// here), and the name the program prints for its source.
std::string shapingOf(const pipeline::Settings& settings, std::string_view shownSource) {
    pipeline::Settings shaping = settings;
    const base::SettingsWalk walk = [&](base::SettingsVisitor& visitor) {
        lex::visit(shaping.lex, visitor);
        check::visit(shaping.check, visitor);
        lower::visit(shaping.lower, visitor);
        codegen::visit(shaping.codegen, visitor);
    };
    return compilerShaping() + settingsListing(walk) + "source " + std::string(shownSource) + "\n";
}

// A built program, or the messages saying why there is none; warnings come with a program too. The time report,
// when asked for, comes first, so the JSON form's summary stays the last line.
struct Built {
    std::optional<std::filesystem::path> program;
    std::string messages = "";
};

std::string timeReportIfAsked(const base::StageTimes& times, const std::filesystem::path& source, bool fromCache,
                              const pipeline::Settings& settings) {
    if (!times.on()) {
        return "";
    }
    return timeReport(times, source.generic_string(), fromCache, settings.diagnostics.format);
}

// Nothing without messages, but for the JSON form's summary, a tool's last line.
std::string messagesText(const diagnostics::Collector& collector, const source::SourceFiles& files,
                         const diagnostics::Options& options) {
    if (collector.empty() && options.format != diagnostics::MessageFormat::json) {
        return "";
    }
    return diagnostics::printMessages(collector.sorted(), files, options, standardErrorGetsColor(options.color));
}

// Builds the source through the cache, or finds it there. The cache's lock is let go before returning, so the
// program can be started (docs/architecture/command-line.md).
Built buildCached(const std::filesystem::path& source, const pipeline::Settings& settings) {
    base::StageTimes times = settings.timeReport ? base::StageTimes(base::systemClock()) : base::StageTimes();
    const std::filesystem::path cacheFolder =
        settings.cache.folder.empty() ? defaultCacheFolder() : pathFromText(settings.cache.folder);
    ProgramCache cache(cacheFolder, base::systemClock());
    const std::filesystem::path programName = source.stem().wstring() + L".exe";
    CacheEntry entry = [&] {
        const auto looking = times.time("cache");
        cache.cleanIfDue(settings.cache.keepDays);
        return cache.open({.shaping = shapingOf(settings, source.generic_string()),
                           .source = std::filesystem::absolute(source),
                           .programName = programName.string()},
                          settings.cache.use);
    }();
    source::SourceFiles files;
    diagnostics::Collector collector;
    if (entry.program()) {
        return {.program = entry.program(),
                .messages = timeReportIfAsked(times, source, true, settings) +
                            messagesText(collector, files, settings.diagnostics)};
    }
    const std::vector<std::filesystem::path> libraries = [&] {
        const auto looking = times.time("cache");
        return compiledLibraries(cache);
    }();
    const bool built = pipeline::buildProgram(source, entry.workFolder() / programName, entry.workFolder(), libraries,
                                              settings, times, files, collector);
    Built result;
    if (built) {
        std::vector<SourceRead> sources;
        for (std::uint32_t index = 0; index < files.fileCount(); ++index) {
            const source::FileId file{.value = index};
            sources.push_back(
                {.path = std::filesystem::absolute(pathFromText(files.name(file))), .text = files.text(file)});
        }
        const auto storing = times.time("cache");
        result.program = entry.store(sources);
    }
    result.messages =
        timeReportIfAsked(times, source, false, settings) + messagesText(collector, files, settings.diagnostics);
    return result;
}

std::string secondsText(int seconds) {
    return seconds == 1 ? "1 second" : std::format("{} seconds", seconds);
}

RunResult runCommand(const std::filesystem::path& source, const pipeline::Settings& settings) {
    const Built built = buildCached(source, settings);
    if (!built.program) {
        return refused(built.messages);
    }
    // Messages so far (warnings) go out before the program's own output.
    writeErrors(built.messages);
    const ProgramEnding ending =
        runProgram({.program = *built.program, .timeoutMilliseconds = settings.timeout * 1000});
    return programEnding(ending, source.generic_string(), settings.timeout);
}

RunResult buildCommand(const std::filesystem::path& source, const pipeline::Settings& settings) {
    const Built built = buildCached(source, settings);
    if (!built.program) {
        return refused(built.messages);
    }
    const std::filesystem::path output = settings.output.empty()
                                             ? std::filesystem::path(source.stem().wstring() + L".exe")
                                             : pathFromText(settings.output);
    std::error_code error;
    std::filesystem::copy_file(*built.program, output, std::filesystem::copy_options::overwrite_existing, error);
    if (error) {
        return refused(built.messages +
                       std::format("caracal: can't write {}: {}\n", output.generic_string(), error.message()));
    }
    return {.errors = built.messages};
}

// The source named relative to the folder caracal runs in, as messages and the call stack show it; on another drive,
// where no relative path exists, as typed (docs/design/errors.md). Lexical, so links aren't followed.
std::filesystem::path shownSource(const std::filesystem::path& typed) {
    std::error_code error;
    const std::filesystem::path here = std::filesystem::current_path(error);
    if (error) {
        return typed;
    }
    const std::filesystem::path relative = std::filesystem::absolute(typed, error).lexically_proximate(here);
    return error || relative.empty() ? typed : relative;
}

RunResult learnCommand(std::string_view name) {
    if (name.empty()) {
        return {.output = lessonList()};
    }
    const Lesson* lesson = lessonNamed(name);
    if (lesson == nullptr) {
        return refused(std::format("caracal: no lesson '{}': caracal learn lists them\n", name));
    }
    return {.output = terminalText(lesson->markdown)};
}

// run and build: a cache that can't be used (a full disk, no right to write) is a problem with caracal's
// surroundings, said in one line, never a crash.
RunResult sourceCommand(const CommandLine& line, const pipeline::Settings& settings) {
    const std::filesystem::path source = shownSource(pathFromText(line.source));
    try {
        return line.command == Command::Run ? runCommand(source, settings) : buildCommand(source, settings);
    } catch (const std::filesystem::filesystem_error& problem) {
        return refused(std::format("caracal: the cache can't be used: {}\n", problem.what()));
    }
}

} // namespace

// How the program ended, as caracal run reports it: its own code passed on; caracal's line for a timeout or a crash.
RunResult programEnding(const ProgramEnding& ending, std::string_view shownSource, int timeoutSeconds) {
    if (!ending.startProblem.empty()) {
        return refused("caracal: " + ending.startProblem + "\n");
    }
    if (ending.timedOut) {
        return {.errors = std::format("caracal: {} was stopped after {} (--set timeout={})\n", shownSource,
                                      secondsText(timeoutSeconds), timeoutSeconds),
                .exitCode = timedOutExitCode};
    }
    RunResult result = {.exitCode = static_cast<int>(ending.exitCode)};
    if (const std::optional<std::string_view> crash = crashName(ending.exitCode)) {
        result.errors = std::format("caracal: {} crashed: {} (0x{:08X})\n", shownSource, *crash, ending.exitCode);
    }
    return result;
}

pipeline::Settings defaultSettings(Command command) {
    pipeline::Settings settings;
    settings.lower.checkedHeap = command != Command::Build;
    return settings;
}

RunResult runCaracal(std::span<const std::string_view> arguments) {
    CommandLine line = parseCommandLine(arguments, aliases);
    pipeline::Settings settings = defaultSettings(line.command);
    base::SettingsWalk walk = [&](base::SettingsVisitor& visitor) { pipeline::visit(settings, visitor); };

    std::vector<std::string> problems = line.problems;
    std::vector<std::string> settingProblems = base::applySettings(walk, line.assignments);
    problems.insert(problems.end(), settingProblems.begin(), settingProblems.end());
    if (!problems.empty()) {
        RunResult result = {.exitCode = refusedExitCode};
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
    case Command::Run:
    case Command::Build:
        return sourceCommand(line, settings);
    case Command::Learn:
        return learnCommand(line.lesson);
    case Command::Help:
        break;
    }
    return {.output = helpText(aliases)};
}

} // namespace driver
