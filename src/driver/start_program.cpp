#include "driver/start_program.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

namespace driver {

namespace {

// Windows' crash codes with their names from its own header (ntstatus.h), as Cargo names them; sorted by code.
struct Crash {
    std::uint32_t code;
    std::string_view name;
};

constexpr std::array<Crash, 27> crashes = {{
    {0x40000015, "STATUS_FATAL_APP_EXIT"},
    {0x80000002, "STATUS_DATATYPE_MISALIGNMENT"},
    {0x80000003, "STATUS_BREAKPOINT"},
    {0xC0000005, "STATUS_ACCESS_VIOLATION"},
    {0xC0000006, "STATUS_IN_PAGE_ERROR"},
    {0xC0000008, "STATUS_INVALID_HANDLE"},
    {0xC0000017, "STATUS_NO_MEMORY"},
    {0xC000001D, "STATUS_ILLEGAL_INSTRUCTION"},
    {0xC0000025, "STATUS_NONCONTINUABLE_EXCEPTION"},
    {0xC000008C, "STATUS_ARRAY_BOUNDS_EXCEEDED"},
    {0xC000008E, "STATUS_FLOAT_DIVIDE_BY_ZERO"},
    {0xC0000090, "STATUS_FLOAT_INVALID_OPERATION"},
    {0xC0000091, "STATUS_FLOAT_OVERFLOW"},
    {0xC0000092, "STATUS_FLOAT_STACK_CHECK"},
    {0xC0000093, "STATUS_FLOAT_UNDERFLOW"},
    {0xC0000094, "STATUS_INTEGER_DIVIDE_BY_ZERO"},
    {0xC0000095, "STATUS_INTEGER_OVERFLOW"},
    {0xC0000096, "STATUS_PRIVILEGED_INSTRUCTION"},
    {0xC00000FD, "STATUS_STACK_OVERFLOW"},
    {0xC0000135, "STATUS_DLL_NOT_FOUND"},
    {0xC0000138, "STATUS_ORDINAL_NOT_FOUND"},
    {0xC0000139, "STATUS_ENTRYPOINT_NOT_FOUND"},
    {0xC000013A, "STATUS_CONTROL_C_EXIT"},
    {0xC0000142, "STATUS_DLL_INIT_FAILED"},
    {0xC0000374, "STATUS_HEAP_CORRUPTION"},
    {0xC0000409, "STATUS_STACK_BUFFER_OVERRUN"},
    {0xC0000420, "STATUS_ASSERTION_FAILURE"},
}};

// Closes a Windows handle when it goes out of scope (RAII); null and INVALID_HANDLE_VALUE are left alone.
struct HandleCloser {
    void operator()(HANDLE handle) const {
        if (handle != nullptr && handle != INVALID_HANDLE_VALUE) {
            CloseHandle(handle);
        }
    }
};

using OwnedHandle = std::unique_ptr<void, HandleCloser>;

std::string pathText(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

// Windows' words for an error in English, or its number where the English text isn't installed.
std::string windowsError(DWORD error) {
    char* text = nullptr;
    const DWORD length = FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error,
        MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), reinterpret_cast<char*>(&text), 0, nullptr);
    std::string words = length == 0 ? "Windows' error " + std::to_string(error) : std::string(text, length);
    LocalFree(text);
    while (!words.empty() && (words.back() == '\n' || words.back() == '\r' || words.back() == '.')) {
        words.pop_back();
    }
    return words;
}

// An inheritable copy of a handle for the program, or null for none. Copies, not the handles themselves, so the
// caller's own handles need not be inheritable, and each copy is distinct, as Windows' inherit list requires.
OwnedHandle inheritableCopy(HANDLE handle) {
    HANDLE copy = nullptr;
    if (handle == nullptr || handle == INVALID_HANDLE_VALUE ||
        !DuplicateHandle(GetCurrentProcess(), handle, GetCurrentProcess(), &copy, 0, TRUE, DUPLICATE_SAME_ACCESS)) {
        return OwnedHandle(nullptr);
    }
    return OwnedHandle(copy);
}

// A job whose processes all end when its last handle closes, so nothing the program starts outlives caracal, even
// when caracal itself is killed (rule 11).
OwnedHandle killOnCloseJob() {
    OwnedHandle job(CreateJobObjectW(nullptr, nullptr));
    if (!job) {
        return job;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
        return OwnedHandle(nullptr);
    }
    return job;
}

BOOL WINAPI consoleHandler(DWORD event) {
    return outlivesConsoleEvent(event) ? TRUE : FALSE;
}

// The process, started suspended so it joins the job before it can start anything of its own; or why it can't.
struct Started {
    PROCESS_INFORMATION process = {};
    std::string problem = "";
};

Started startSuspended(const ProgramStart& start) {
    const std::array<OwnedHandle, 3> streams = {
        inheritableCopy(GetStdHandle(STD_INPUT_HANDLE)),
        inheritableCopy(start.output != nullptr ? start.output : GetStdHandle(STD_OUTPUT_HANDLE)),
        inheritableCopy(start.errors != nullptr ? start.errors : GetStdHandle(STD_ERROR_HANDLE))};
    // Only these handles are passed on, never any other caracal happens to hold (a cache lock, a test's file).
    std::vector<HANDLE> inherited;
    for (const OwnedHandle& stream : streams) {
        if (stream) {
            inherited.push_back(stream.get());
        }
    }
    SIZE_T attributesSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attributesSize);
    std::vector<unsigned char> attributesBuffer(attributesSize);
    auto* attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributesBuffer.data());
    InitializeProcThreadAttributeList(attributes, 1, 0, &attributesSize);
    if (!inherited.empty()) {
        UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited.data(),
                                  inherited.size() * sizeof(HANDLE), nullptr, nullptr);
    }
    // Windows' own structs: zeroed, then the fields needed.
    STARTUPINFOEXW startup = {};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = streams[0].get();
    startup.StartupInfo.hStdOutput = streams[1].get();
    startup.StartupInfo.hStdError = streams[2].get();
    startup.lpAttributeList = attributes;
    std::wstring commandLine = L"\"" + start.program.wstring() + L"\"";
    if (!start.arguments.empty()) {
        commandLine += L" " + start.arguments;
    }
    Started started;
    const BOOL ok = CreateProcessW(start.program.c_str(), commandLine.data(), nullptr, nullptr, !inherited.empty(),
                                   CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT, nullptr,
                                   start.workingFolder.empty() ? nullptr : start.workingFolder.c_str(),
                                   &startup.StartupInfo, &started.process);
    const DWORD error = GetLastError();
    DeleteProcThreadAttributeList(attributes);
    if (!ok) {
        started.problem = "can't start " + pathText(start.program) + ": " + windowsError(error);
    }
    return started;
}

// Tells whoever asked what is about to be waited for: "program.exe to end".
void tellWait(const ProgramStart& start, std::string_view what) {
    if (start.onWait) {
        start.onWait(start.program.filename().string() + std::string(what));
    }
}

// Waits for the program; a timeout ends the whole job. Ctrl-C meanwhile is the program's: caracal ignores it.
bool waitTimedOut(HANDLE job, HANDLE process, const ProgramStart& start) {
    SetConsoleCtrlHandler(consoleHandler, TRUE);
    const DWORD limit = start.timeoutMilliseconds > 0 ? static_cast<DWORD>(start.timeoutMilliseconds) : INFINITE;
    tellWait(start, " to end");
    const bool timedOut = WaitForSingleObject(process, limit) == WAIT_TIMEOUT;
    if (timedOut) {
        tellWait(start, " to end after it was stopped at its limit");
        TerminateJobObject(job, 1);
        WaitForSingleObject(process, INFINITE);
    }
    SetConsoleCtrlHandler(consoleHandler, FALSE);
    return timedOut;
}

} // namespace

ProgramEnding runProgram(const ProgramStart& start) {
    OwnedHandle job = killOnCloseJob();
    if (!job) {
        return {.startProblem = "can't make a job object to run " + pathText(start.program) +
                                " in: " + windowsError(GetLastError())};
    }
    if (start.onWait) {
        start.onWait("Windows to start " + start.program.filename().string());
    }
    Started started = startSuspended(start);
    if (!started.problem.empty()) {
        return {.startProblem = started.problem};
    }
    OwnedHandle process(started.process.hProcess);
    OwnedHandle thread(started.process.hThread);
    if (!AssignProcessToJobObject(job.get(), process.get())) {
        const DWORD error = GetLastError();
        TerminateProcess(process.get(), 1);
        return {.startProblem = "can't put " + pathText(start.program) + " in its job object: " + windowsError(error)};
    }
    ResumeThread(thread.get());
    ProgramEnding ending = {.processId = started.process.dwProcessId};
    ending.timedOut = waitTimedOut(job.get(), process.get(), start);
    DWORD exitCode = 0;
    GetExitCodeProcess(process.get(), &exitCode);
    ending.exitCode = exitCode;
    // Closing the job here ends anything the program started and left running.
    return ending;
}

std::optional<std::string_view> crashName(std::uint32_t exitCode) {
    const auto found = std::ranges::lower_bound(crashes, exitCode, {}, &Crash::code);
    if (found == crashes.end() || found->code != exitCode) {
        return std::nullopt;
    }
    return found->name;
}

bool outlivesConsoleEvent(unsigned long event) {
    return event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT;
}

} // namespace driver
