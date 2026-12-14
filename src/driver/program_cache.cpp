#include "driver/program_cache.h"

#include <llvm/Support/BLAKE3.h>

#include <windows.h>

#include <array>
#include <atomic>
#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <system_error>
#include <vector>

namespace driver {

namespace {

using namespace std::chrono_literals;
using base::Time;

// The cache's tuning (rule 5): a used program is marked at most this often, so a run writes nothing most times;
// cleaning runs at most this often (Go's numbers, docs/research/RUN_COMMAND.md); a work folder this old was left
// by a run that was killed.
constexpr auto markUsedEvery = 1h;
constexpr auto cleanEvery = 24h;
constexpr auto workFolderLeftAfter = 24h;

// 128 bits as 32 hex characters, Zig's length: plenty against chance clashes; it guards no secret.
constexpr std::size_t hashBytes = 16;

// A source as recorded in a key's list. Time 0 means "never trust the time, read the file": its time was as new as
// the build's, so a change in the same tick would not show.
struct SourceLine {
    std::uint64_t size = 0;
    std::int64_t time = 0;
    std::string hash;
    std::filesystem::path path;
};

std::string hexOf(const std::array<std::uint8_t, hashBytes>& bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string text;
    for (std::uint8_t byte : bytes) {
        text += digits[byte >> 4];
        text += digits[byte & 0xF];
    }
    return text;
}

std::string hashOf(std::string_view text) {
    llvm::TruncatedBLAKE3<hashBytes> hasher;
    hasher.update(llvm::StringRef(text.data(), text.size()));
    return hexOf(hasher.final());
}

std::string pathText(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

std::filesystem::path pathFromText(std::string_view text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

// A key's list of sources is named by the shaping and the source run.
std::string keyName(const CacheKey& key) {
    return hashOf(key.shaping + '\0' + pathText(key.source));
}

// A program's folder is named by the shaping and its sources' contents, not their paths, so one program kept in
// two folders is stored once.
std::string fingerprint(const std::string& shaping, const std::vector<SourceLine>& lines) {
    std::string text = shaping + '\0';
    for (const SourceLine& line : lines) {
        text += line.hash + '\n';
    }
    return hashOf(text);
}

// A file's size and last-written time in Windows' own 100 ns ticks. Not std::filesystem's: libstdc++ gives whole
// seconds on Windows (measured), too coarse for the guard below, which would then read every source edited in the
// second before a run again. Days-long times (cleaning) are fine in seconds and use std::filesystem.
struct FileStamp {
    std::uint64_t size = 0;
    std::int64_t time = 0;
};

std::int64_t ticksOf(FILETIME time) {
    return static_cast<std::int64_t>((static_cast<std::uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime);
}

std::optional<FileStamp> stampOf(const std::filesystem::path& path) {
    WIN32_FILE_ATTRIBUTE_DATA data = {};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) {
        return std::nullopt;
    }
    return FileStamp{.size = (static_cast<std::uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow,
                     .time = ticksOf(data.ftLastWriteTime)};
}

// None once it is gone: another run may rename or delete it at any moment.
std::optional<Time> timeOf(const std::filesystem::path& path) {
    std::error_code error;
    const auto time = std::filesystem::last_write_time(path, error);
    return error ? std::nullopt : std::optional(Time(std::chrono::file_clock::to_sys(time)));
}

// What a folder holds now; nothing if it is gone, and what was met so far if it goes meanwhile.
std::vector<std::filesystem::path> itemsIn(const std::filesystem::path& folder) {
    std::vector<std::filesystem::path> items;
    std::error_code error;
    std::filesystem::directory_iterator item(folder, error);
    while (!error && item != std::filesystem::directory_iterator()) {
        items.push_back(item->path());
        item.increment(error);
    }
    return items;
}

void setTime(const std::filesystem::path& path, Time time) {
    std::error_code ignored;
    std::filesystem::last_write_time(path, std::chrono::file_clock::from_sys(time), ignored);
}

std::string bytesOf(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

// "size time hash path" a line; nothing when the list is missing or damaged, which counts as a miss.
std::optional<std::vector<SourceLine>> readLines(const std::filesystem::path& listPath) {
    std::ifstream file(listPath, std::ios::binary);
    if (!file) {
        return std::nullopt;
    }
    std::vector<SourceLine> lines;
    std::string text;
    while (std::getline(file, text)) {
        SourceLine line;
        std::istringstream fields(text);
        if (!(fields >> line.size >> line.time >> line.hash) || line.hash.size() != hashBytes * 2) {
            return std::nullopt;
        }
        fields.get();
        std::string path;
        std::getline(fields, path);
        line.path = pathFromText(path);
        lines.push_back(std::move(line));
    }
    return lines.empty() ? std::nullopt : std::optional(std::move(lines));
}

void writeLines(const std::filesystem::path& listPath, const std::vector<SourceLine>& lines) {
    std::ofstream file(listPath, std::ios::binary | std::ios::trunc);
    for (const SourceLine& line : lines) {
        file << line.size << ' ' << line.time << ' ' << line.hash << ' ' << pathText(line.path) << '\n';
    }
}

// A source as it is now, read only when its size or time differ from the list's (Zig's shortcut). Nothing when it
// is gone. A time as new as the build's is recorded as 0, never trusted (Zig's guard against coarse clocks).
std::optional<SourceLine> currentLine(const SourceLine& recorded, std::int64_t buildTime) {
    const std::optional<FileStamp> stamp = stampOf(recorded.path);
    if (!stamp) {
        return std::nullopt;
    }
    SourceLine line = {.size = stamp->size, .time = stamp->time, .hash = recorded.hash, .path = recorded.path};
    if (line.time >= buildTime) {
        line.time = 0;
    }
    if (recorded.time == 0 || line.size != recorded.size || line.time != recorded.time) {
        line.hash = hashOf(bytesOf(recorded.path));
    }
    return line;
}

// Takes the key's lock, waiting while another run holds it, and marks the lock file written: its time is the
// file system's "now", the build's time for the guard above.
struct Lock {
    HANDLE file = INVALID_HANDLE_VALUE;
    std::int64_t buildTime = 0;
};

Lock takeLock(const std::filesystem::path& lockPath) {
    Lock lock;
    lock.file = CreateFileW(lockPath.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (lock.file == INVALID_HANDLE_VALUE) {
        throw std::filesystem::filesystem_error(
            "can't open the cache's lock", lockPath,
            std::error_code(static_cast<int>(GetLastError()), std::system_category()));
    }
    OVERLAPPED whole = {};
    LockFileEx(lock.file, LOCKFILE_EXCLUSIVE_LOCK, 0, MAXDWORD, MAXDWORD, &whole);
    DWORD written = 0;
    SetFilePointer(lock.file, 0, nullptr, FILE_BEGIN);
    WriteFile(lock.file, "x", 1, &written, nullptr);
    FILETIME writeTime = {};
    GetFileTime(lock.file, nullptr, nullptr, &writeTime);
    lock.buildTime = ticksOf(writeTime);
    return lock;
}

void releaseLock(Lock& lock) {
    if (lock.file == INVALID_HANDLE_VALUE) {
        return;
    }
    OVERLAPPED whole = {};
    UnlockFileEx(lock.file, 0, MAXDWORD, MAXDWORD, &whole);
    CloseHandle(lock.file);
    lock.file = INVALID_HANDLE_VALUE;
}

// A work folder name of this run's own: the process's number and a count, so no two runs or entries share one.
std::string workFolderName() {
    static std::atomic<std::uint64_t> count = 0;
    return std::to_string(GetCurrentProcessId()) + "-" + std::to_string(++count);
}

// Deletes a file, or a folder with all in it, as far as it can. Not std::filesystem::remove_all: libstdc++'s never ends
// when another run deletes the same folder meanwhile (docs/BUILDLOG.md, `cache-cleaning-race`).
void deleteAll(const std::filesystem::path& path) {
    for (const std::filesystem::path& item : itemsIn(path)) {
        deleteAll(item);
    }
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

// The newest time of anything in a folder: when its program was last marked used. A file's own time.
std::optional<Time> newestTime(const std::filesystem::path& path) {
    std::optional<Time> newest = timeOf(path);
    for (const std::filesystem::path& item : itemsIn(path)) {
        newest = std::max(newest, timeOf(item));
    }
    return newest;
}

// Deletes each item of a folder older than the limit; one in use (a running program) stays, for next time.
void deleteOlderThan(const std::filesystem::path& folder, Time now, Time::duration limit, bool byNewestInside) {
    for (const std::filesystem::path& item : itemsIn(folder)) {
        const std::optional<Time> time = byNewestInside ? newestTime(item) : timeOf(item);
        if (time && now - *time > limit) {
            deleteAll(item);
        }
    }
}

} // namespace

struct CacheEntry::State {
    ProgramCache* cache = nullptr;
    CacheKey key;
    Lock lock;
    std::optional<std::filesystem::path> program;
    std::filesystem::path workFolder;

    std::filesystem::path listPath() const {
        return cache->folder / "h" / (keyName(key) + ".txt");
    }

    // Marks the program and its list used, at most once an hour, so cleaning keeps them.
    void markUsed() const {
        const Time now = cache->clock.now();
        if (now - timeOf(*program).value_or(now) > markUsedEvery) {
            setTime(*program, now);
            setTime(listPath(), now);
        }
    }
};

ProgramCache::ProgramCache(std::filesystem::path folder, const base::Clock& clock)
    : folder(std::move(folder)), clock(clock) {}

CacheEntry ProgramCache::open(const CacheKey& key, bool mayFind) {
    std::filesystem::create_directories(folder / "h");
    std::filesystem::create_directories(folder / "tmp");
    auto state = std::make_unique<CacheEntry::State>();
    state->cache = this;
    state->key = key;
    state->lock = takeLock(folder / "h" / (keyName(key) + ".lock"));
    CacheEntry entry(std::move(state));
    CacheEntry::State& found = *entry.state;
    if (const std::optional<std::vector<SourceLine>> recorded = mayFind ? readLines(found.listPath()) : std::nullopt) {
        // The fingerprint is worked out from the sources as they are now, so a source changed back to a version
        // built before finds that program again.
        std::vector<SourceLine> current;
        bool changed = false;
        for (const SourceLine& line : *recorded) {
            const std::optional<SourceLine> now = currentLine(line, found.lock.buildTime);
            if (!now) {
                current.clear();
                break;
            }
            changed = changed || now->time != line.time || now->size != line.size || now->hash != line.hash;
            current.push_back(*now);
        }
        const std::filesystem::path program = folder / "o" / fingerprint(key.shaping, current) / key.programName;
        if (!current.empty() && std::filesystem::exists(program)) {
            found.program = program;
            if (changed) {
                writeLines(found.listPath(), current);
            }
            found.markUsed();
            return entry;
        }
    }
    found.workFolder = folder / "tmp" / workFolderName();
    std::filesystem::create_directories(found.workFolder);
    return entry;
}

std::filesystem::path ProgramCache::library(std::string_view shaping, std::string_view fileName,
                                            std::span<const unsigned char> bytes) {
    const std::filesystem::path path = folder / "l" / hashOf(shaping) / pathFromText(fileName);
    // A file of another size was cut short: written again below, the one case that replaces a file.
    const std::optional<FileStamp> found = stampOf(path);
    if (found && found->size == bytes.size()) {
        const Time now = clock.now();
        if (now - timeOf(path).value_or(now) > markUsedEvery) {
            setTime(path, now);
        }
        return path;
    }
    std::filesystem::create_directories(path.parent_path());
    std::filesystem::create_directories(folder / "tmp");
    const std::filesystem::path written = folder / "tmp" / (workFolderName() + "-" + std::string(fileName));
    {
        std::ofstream file(written, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!file.flush()) {
            throw std::filesystem::filesystem_error("can't write a library into the cache", written,
                                                    std::make_error_code(std::errc::io_error));
        }
    }
    setTime(written, clock.now());
    // Another run may have put the whole library there meanwhile and be linking with it: replacing it would leave the
    // file unopenable for a moment, so the rename fails instead and that one is used. Only a cut-short file is
    // replaced, which nothing uses.
    const DWORD replace = found ? MOVEFILE_REPLACE_EXISTING : 0;
    if (!MoveFileExW(written.c_str(), path.c_str(), replace)) {
        const DWORD failure = GetLastError();
        std::error_code ignored;
        std::filesystem::remove(written, ignored);
        const std::optional<FileStamp> stamp = stampOf(path);
        if (!stamp || stamp->size != bytes.size()) {
            throw std::filesystem::filesystem_error("can't put a library into the cache", path,
                                                    std::error_code(static_cast<int>(failure), std::system_category()));
        }
    }
    return path;
}

void ProgramCache::cleanIfDue(int keepDays) {
    const Time now = clock.now();
    const std::filesystem::path marker = folder / "cleaned";
    const std::string last = bytesOf(marker);
    std::int64_t lastSeconds = 0;
    const bool read = std::from_chars(last.data(), last.data() + last.size(), lastSeconds).ec == std::errc();
    if (read && now - Time(std::chrono::seconds(lastSeconds)) < cleanEvery) {
        return;
    }
    std::filesystem::create_directories(folder);
    std::ofstream(marker, std::ios::binary | std::ios::trunc)
        << std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
    const auto keep = std::chrono::days(keepDays);
    deleteOlderThan(folder / "o", now, keep, true);
    deleteOlderThan(folder / "h", now, keep, false);
    deleteOlderThan(folder / "l", now, keep, true);
    deleteOlderThan(folder / "tmp", now, workFolderLeftAfter, false);
}

CacheEntry::CacheEntry(std::unique_ptr<State> state) : state(std::move(state)) {}
CacheEntry::CacheEntry(CacheEntry&&) noexcept = default;

CacheEntry::~CacheEntry() {
    if (!state) {
        return;
    }
    if (!state->workFolder.empty()) {
        deleteAll(state->workFolder);
    }
    releaseLock(state->lock);
}

std::optional<std::filesystem::path> CacheEntry::program() const {
    return state->program;
}

std::filesystem::path CacheEntry::workFolder() const {
    return state->workFolder;
}

std::filesystem::path CacheEntry::store(std::span<const SourceRead> sources) {
    std::vector<SourceLine> lines;
    for (const SourceRead& source : sources) {
        const std::int64_t time = stampOf(source.path).value_or(FileStamp{}).time;
        lines.push_back({.size = source.text.size(),
                         .time = time >= state->lock.buildTime ? 0 : time,
                         .hash = hashOf(source.text),
                         .path = source.path});
    }
    ProgramCache& cache = *state->cache;
    const std::filesystem::path target = cache.folder / "o" / fingerprint(state->key.shaping, lines);
    std::filesystem::create_directories(target.parent_path());
    std::error_code error;
    std::filesystem::rename(state->workFolder, target, error);
    // Already there: the same sources kept elsewhere, or a list lost. The work folder goes when the entry does.
    if (!error) {
        state->workFolder.clear();
    }
    state->program = target / state->key.programName;
    setTime(*state->program, cache.clock.now());
    writeLines(state->listPath(), lines);
    return *state->program;
}

std::filesystem::path defaultCacheFolder() {
    const wchar_t* localData = _wgetenv(L"LOCALAPPDATA");
    const std::filesystem::path base =
        localData != nullptr ? std::filesystem::path(localData) : std::filesystem::temp_directory_path();
    return base / "caracal";
}

} // namespace driver
