#include "helpers.h"

#include "step_record.h"
#include "watchdog.h"

#include <windows.h>

#include <charconv>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

namespace test {

namespace {

// A helper that stopped its own hung test ends with this, as caracal run does after its timeout.
constexpr unsigned long timedOutExitCode = 124;

// A helper's own temporary folder, as the run sees it and as the helper makes it before moving in.
std::filesystem::path helperFolder(std::string_view number) {
    return std::filesystem::temp_directory_path() / "caracal_helpers" / number;
}

// The step a helper recorded before it was killed (step_record.h).
std::string helpersLastStep(std::size_t number) {
    return recordedStep(helperFolder(std::to_string(number)));
}

struct HandleCloser {
    void operator()(HANDLE handle) const {
        CloseHandle(handle);
    }
};

using OwnedHandle = std::unique_ptr<void, HandleCloser>;

std::runtime_error windowsFailure(std::string_view what) {
    return std::runtime_error(std::format("{}: Windows' error {}", what, GetLastError()));
}

// Pipes hold at most what fits their buffer at a time, so a read or write goes on until all of it is through. False
// when the other end is gone.
bool readWhole(HANDLE pipe, void* bytes, std::size_t size) {
    auto* at = static_cast<char*>(bytes);
    while (size > 0) {
        DWORD done = 0;
        if (!ReadFile(pipe, at, static_cast<DWORD>(size), &done, nullptr) || done == 0) {
            return false;
        }
        at += done;
        size -= done;
    }
    return true;
}

bool writeWhole(HANDLE pipe, const void* bytes, std::size_t size) {
    const auto* at = static_cast<const char*>(bytes);
    while (size > 0) {
        DWORD done = 0;
        if (!WriteFile(pipe, at, static_cast<DWORD>(size), &done, nullptr)) {
            return false;
        }
        at += done;
        size -= done;
    }
    return true;
}

// A pipe whose one end the helper inherits; the other stays this process's own.
struct Pipe {
    OwnedHandle ours;
    OwnedHandle helpers;
};

enum class HelperEnd {
    reads,
    writes,
};

Pipe pipeWhoseHelper(HelperEnd end) {
    SECURITY_ATTRIBUTES inheritable = {
        .nLength = sizeof(SECURITY_ATTRIBUTES), .lpSecurityDescriptor = nullptr, .bInheritHandle = TRUE};
    HANDLE readEnd = nullptr;
    HANDLE writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, &inheritable, 0)) {
        throw windowsFailure("can't make a helper's pipe");
    }
    Pipe pipe = end == HelperEnd::reads ? Pipe{.ours = OwnedHandle(writeEnd), .helpers = OwnedHandle(readEnd)}
                                        : Pipe{.ours = OwnedHandle(readEnd), .helpers = OwnedHandle(writeEnd)};
    SetHandleInformation(pipe.ours.get(), HANDLE_FLAG_INHERIT, 0);
    return pipe;
}

std::wstring thisProgram() {
    std::wstring path(MAX_PATH, L'\0');
    while (true) {
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length < path.size()) {
            path.resize(length);
            return path;
        }
        path.resize(path.size() * 2);
    }
}

// The helpers end with the run, however it ends: the job closes with it (rule 11).
OwnedHandle jobForHelpers() {
    OwnedHandle job(CreateJobObjectW(nullptr, nullptr));
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job || !SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
        throw windowsFailure("can't make the helpers' job object");
    }
    return job;
}

// One helper, seen from the run.
class Helper {
public:
    Helper(HANDLE job, std::size_t number, int timeoutSeconds) {
        // One at a time, the helper's ends closed here before the next: one that inherited another's would keep its
        // pipe open after a crash, and the run would wait for ever.
        static std::mutex starting;
        const std::lock_guard lock(starting);
        // An earlier run's step would be told for a helper that hangs before its first test.
        std::error_code ignored;
        std::filesystem::remove(helperFolder(std::to_string(number)) / stepFileName, ignored);
        Pipe requestPipe = pipeWhoseHelper(HelperEnd::reads);
        Pipe replyPipe = pipeWhoseHelper(HelperEnd::writes);
        const std::wstring program = thisProgram();
        std::wstring commandLine =
            std::format(L"\"{}\" --helper {} {} {} {}", program, number,
                        reinterpret_cast<std::uintptr_t>(requestPipe.helpers.get()),
                        reinterpret_cast<std::uintptr_t>(replyPipe.helpers.get()), timeoutSeconds);
        STARTUPINFOW startup = {};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION started = {};
        if (!CreateProcessW(program.c_str(), commandLine.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr,
                            nullptr, &startup, &started)) {
            throw windowsFailure("can't start a helper");
        }
        process.reset(started.hProcess);
        const OwnedHandle thread(started.hThread);
        if (!AssignProcessToJobObject(job, process.get())) {
            const std::runtime_error failure = windowsFailure("can't put a helper in its job object");
            TerminateProcess(process.get(), 1);
            throw failure;
        }
        ResumeThread(thread.get());
        requests = std::move(requestPipe.ours);
        replies = std::move(replyPipe.ours);
    }

    // The result sent back, or nothing when the helper ended instead.
    std::optional<std::string> run(std::size_t testNumber) {
        const auto number = static_cast<std::uint32_t>(testNumber);
        std::uint32_t size = 0;
        if (!writeWhole(requests.get(), &number, sizeof(number)) || !readWhole(replies.get(), &size, sizeof(size))) {
            return std::nullopt;
        }
        std::string reply(size, '\0');
        if (!readWhole(replies.get(), reply.data(), reply.size())) {
            return std::nullopt;
        }
        return reply;
    }

    // Closes its requests, which tells it to end, and waits; its own watchdog ends one that hangs on the way out.
    unsigned long finish() {
        requests.reset();
        WaitForSingleObject(process.get(), INFINITE);
        DWORD exitCode = 0;
        GetExitCodeProcess(process.get(), &exitCode);
        return exitCode;
    }

private:
    OwnedHandle process;
    OwnedHandle requests;
    OwnedHandle replies;
};

// One phase: each helper's thread takes the next test until none is left.
class PhaseRun {
public:
    PhaseRun(const HelperRun& run, const Phase& phase, HANDLE job, std::vector<TestResult>& results)
        : run(run), phase(phase), job(job), results(results) {}

    void runAll() {
        {
            std::vector<std::jthread> threads;
            for (std::size_t number = 0; number < phase.helpers; ++number) {
                threads.emplace_back([this, number] { serve(number); });
            }
        }
        if (problem) {
            std::rethrow_exception(problem);
        }
    }

private:
    // An exception can't leave a thread: the first is kept for the run, and the others stop at their next test.
    void serve(std::size_t number) {
        try {
            serveTests(number);
        } catch (...) {
            const std::lock_guard lock(mutex);
            if (!problem) {
                problem = std::current_exception();
            }
        }
    }

    void serveTests(std::size_t number) {
        std::optional<Helper> helper;
        while (const std::optional<std::size_t> position = takeNext()) {
            if (!helper) {
                helper.emplace(job, number, run.timeoutSeconds);
            }
            TestResult result;
            if (const std::optional<std::string> reply = helper->run(run.wanted[*position])) {
                result = parseResult(*reply);
            } else {
                // The helper ended during the test; the next test gets a new one.
                result.exitCode = helper->finish();
                result.ending = result.exitCode == timedOutExitCode ? Ending::timedOut : Ending::crashed;
                if (result.ending == Ending::timedOut) {
                    result.lastStep = helpersLastStep(number);
                }
                helper.reset();
            }
            const std::lock_guard lock(mutex);
            run.onEnd(*position, result);
            results[*position] = std::move(result);
        }
        if (helper) {
            const unsigned long exitCode = helper->finish();
            if (exitCode != 0) {
                throw std::runtime_error(
                    std::format("a helper ended with exit code 0x{:08X} after its last test", exitCode));
            }
        }
    }

    std::optional<std::size_t> takeNext() {
        const std::lock_guard lock(mutex);
        if (problem || next == phase.tests.size()) {
            return std::nullopt;
        }
        const std::size_t position = phase.tests[next];
        ++next;
        run.onStart(position);
        return position;
    }

    const HelperRun& run;
    const Phase& phase;
    HANDLE job;
    std::vector<TestResult>& results;
    std::mutex mutex;
    std::size_t next = 0;
    std::exception_ptr problem;
};

std::uint64_t numberIn(std::string_view word) {
    std::uint64_t number = 0;
    auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), number);
    if (error != std::errc{} || end != word.data() + word.size()) {
        throw std::runtime_error(std::format("a helper was given `{}` for a number", word));
    }
    return number;
}

// A pipe's end as the run passed it on, kept from the programs the tests start.
OwnedHandle inheritedPipe(std::string_view word) {
    auto* handle = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(numberIn(word)));
    SetHandleInformation(handle, HANDLE_FLAG_INHERIT, 0);
    return OwnedHandle(handle);
}

// Everything this helper and what it starts call temporary goes in a folder of its own, so two helpers never write
// one file. Windows reads TMP first.
void useOwnTemporaryFolder(std::string_view number) {
    const std::filesystem::path folder = helperFolder(number);
    std::filesystem::create_directories(folder);
    SetEnvironmentVariableW(L"TMP", folder.c_str());
    SetEnvironmentVariableW(L"TEMP", folder.c_str());
}

} // namespace

std::vector<TestResult> runWithHelpers(const HelperRun& run, const std::vector<Phase>& plan) {
    const OwnedHandle job = jobForHelpers();
    std::vector<TestResult> results(run.wanted.size());
    for (const Phase& phase : plan) {
        PhaseRun(run, phase, job.get(), results).runAll();
    }
    return results;
}

int runAsHelper(const std::vector<Test>& allTests, const std::vector<std::string_view>& words) {
    if (words.size() != 4) {
        throw std::runtime_error("a helper is started by tests.exe itself, with four words");
    }
    useOwnTemporaryFolder(words[0]);
    const OwnedHandle requests = inheritedPipe(words[1]);
    const OwnedHandle replies = inheritedPipe(words[2]);
    // TerminateProcess, as _Exit still lets each library tidy up, and LLVM's then waits for ever for threads Windows
    // has already stopped. Never destroyed, so it still watches while the program exits, past main's end.
    auto* watchdog = new Watchdog(std::chrono::seconds(numberIn(words[3])),
                                  [](std::string_view) { TerminateProcess(GetCurrentProcess(), timedOutExitCode); });

    std::uint32_t number = 0;
    while (readWhole(requests.get(), &number, sizeof(number))) {
        const Test& test = allTests.at(number);
        watchdog->watch(std::string(test.name));
        recordStep(testsOwnCode);
        const auto start = std::chrono::steady_clock::now();
        const Outcome outcome = runTest(test);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        watchdog->rest();
        const std::string reply = formatResult(seconds, outcome);
        const auto size = static_cast<std::uint32_t>(reply.size());
        if (!writeWhole(replies.get(), &size, sizeof(size)) || !writeWhole(replies.get(), reply.data(), reply.size())) {
            return 1;
        }
    }
    watchdog->watch("the helper's exit");
    return 0;
}

} // namespace test
