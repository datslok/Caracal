#include "test.h"

#include "hand_clock.h"

#include "driver/program_cache.h"
#include "process_helpers.h"

#include <windows.h>

#include <atomic>
#include <barrier>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace {

using namespace std::chrono_literals;

void write(const std::filesystem::path& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
}

// A file's or folder's last-written time in Windows' 100 ns ticks, as the cache reads it: std::filesystem's are
// whole seconds here (libstdc++), too coarse for these tests.
std::int64_t writeTicks(const std::filesystem::path& path) {
    WIN32_FILE_ATTRIBUTE_DATA data = {};
    GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data);
    return static_cast<std::int64_t>((static_cast<std::uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32) |
                                     data.ftLastWriteTime.dwLowDateTime);
}

void setWriteTicks(const std::filesystem::path& path, std::int64_t ticks) {
    HANDLE file = CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    const FILETIME time = {.dwLowDateTime = static_cast<DWORD>(ticks),
                           .dwHighDateTime = static_cast<DWORD>(static_cast<std::uint64_t>(ticks) >> 32)};
    SetFileTime(file, nullptr, nullptr, &time);
    CloseHandle(file);
}

constexpr std::int64_t ticksPerMillisecond = 10'000;

// A file written long ago, so the cache trusts its size and time.
void writeOld(const std::filesystem::path& path, const std::string& text) {
    write(path, text);
    setWriteTicks(path, writeTicks(path) - 3'600'000 * ticksPerMillisecond);
}

// Puts a source back as it was in size and time, but with other contents.
void rewriteKeepingTime(const std::filesystem::path& path, const std::string& text) {
    const std::int64_t ticks = writeTicks(path);
    write(path, text);
    setWriteTicks(path, ticks);
}

driver::CacheKey keyFor(const std::filesystem::path& source, std::string shaping = "optimize=2") {
    return {.shaping = std::move(shaping), .source = source, .programName = "fib.exe"};
}

// What a build does on a miss: the program into the work folder, then stored with the sources it read.
std::filesystem::path build(driver::CacheEntry& entry, const std::filesystem::path& source,
                            const std::string& program = "a program") {
    write(entry.workFolder() / "fib.exe", program);
    const std::string text = bytesOf(source);
    const driver::SourceRead read = {.path = source, .text = text};
    return entry.store({&read, 1});
}

std::filesystem::path buildFresh(driver::ProgramCache& cache, const driver::CacheKey& key) {
    driver::CacheEntry entry = cache.open(key);
    return build(entry, key.source);
}

bool hits(driver::ProgramCache& cache, const driver::CacheKey& key) {
    return cache.open(key).program().has_value();
}

} // namespace

TEST(aProgramIsBuiltOnceThenFound) {
    const std::filesystem::path folder = freshFolder("cache_found");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    writeOld(folder / "fib.car", "print(1)\n");
    std::filesystem::path stored;
    {
        driver::CacheEntry entry = cache.open(keyFor(folder / "fib.car"));
        CHECK(!entry.program().has_value());
        CHECK(std::filesystem::is_directory(entry.workFolder()));
        CHECK(std::filesystem::is_empty(entry.workFolder()));
        stored = build(entry, folder / "fib.car", "version 1");
    }
    CHECK_EQUAL(bytesOf(stored), std::string("version 1"));
    driver::CacheEntry again = cache.open(keyFor(folder / "fib.car"));
    REQUIRE(again.program().has_value());
    CHECK(*again.program() == stored);
}

TEST(aChangedSourceIsBuiltAgain) {
    const std::filesystem::path folder = freshFolder("cache_changed");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    writeOld(folder / "fib.car", "print(1)\n");
    const std::filesystem::path first = buildFresh(cache, keyFor(folder / "fib.car"));
    writeOld(folder / "fib.car", "print(22)\n");
    CHECK(!hits(cache, keyFor(folder / "fib.car")));
    const std::filesystem::path second = buildFresh(cache, keyFor(folder / "fib.car"));
    CHECK(second != first);
    CHECK(hits(cache, keyFor(folder / "fib.car")));
}

// Zig's shortcut: a source whose size and time are as recorded is not read again, so a run costs what changed.
TEST(aSourceOfTheSameSizeAndTimeIsNotReadAgain) {
    const std::filesystem::path folder = freshFolder("cache_trusted");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    writeOld(folder / "fib.car", "print(1)\n");
    buildFresh(cache, keyFor(folder / "fib.car"));
    rewriteKeepingTime(folder / "fib.car", "print(2)\n");
    CHECK(hits(cache, keyFor(folder / "fib.car")));
}

// Zig's guard: a time as new as the build's could hide a change made in the same tick, so it is never trusted. Here
// the source's time is just after the first build's start, standing for one in its tick (a test can't hit a tick on
// purpose), and before the next build's, so only the guard when storing can catch the change.
TEST(aSourceAsNewAsTheBuildIsReadAgain) {
    const std::filesystem::path folder = freshFolder("cache_racy");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    const std::filesystem::path source = folder / "fib.car";
    write(source, "print(1)\n");
    {
        driver::CacheEntry entry = cache.open(keyFor(source));
        // The work folder was made after the build's start: 50 ms past it is within the build.
        setWriteTicks(source, writeTicks(entry.workFolder()) + 50 * ticksPerMillisecond);
        build(entry, source);
    }
    std::this_thread::sleep_for(100ms);
    rewriteKeepingTime(source, "print(2)\n");
    CHECK(!hits(cache, keyFor(source)));
}

// A source saved again unchanged is read once, then its new time is trusted: it is not read on every run after.
TEST(aSourceSavedUnchangedIsReadOnce) {
    const std::filesystem::path folder = freshFolder("cache_saved");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    writeOld(folder / "fib.car", "print(1)\n");
    buildFresh(cache, keyFor(folder / "fib.car"));
    setWriteTicks(folder / "fib.car", writeTicks(folder / "fib.car") + 60'000 * ticksPerMillisecond);
    CHECK(hits(cache, keyFor(folder / "fib.car")));
    rewriteKeepingTime(folder / "fib.car", "print(2)\n");
    CHECK(hits(cache, keyFor(folder / "fib.car")));
}

// The guard holds for a time recorded on a hit too: a source as new as the run is read again next time.
TEST(aSourceAsNewAsAFindingRunIsReadAgain) {
    const std::filesystem::path folder = freshFolder("cache_racy_hit");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    writeOld(folder / "fib.car", "print(1)\n");
    buildFresh(cache, keyFor(folder / "fib.car"));
    // An hour ahead: at or after any run's start in this test.
    setWriteTicks(folder / "fib.car", writeTicks(folder / "fib.car") + 2 * 3'600'000 * ticksPerMillisecond);
    CHECK(hits(cache, keyFor(folder / "fib.car")));
    rewriteKeepingTime(folder / "fib.car", "print(2)\n");
    CHECK(!hits(cache, keyFor(folder / "fib.car")));
}

TEST(aSourceChangedBackFindsItsEarlierProgram) {
    const std::filesystem::path folder = freshFolder("cache_back");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    writeOld(folder / "fib.car", "print(1)\n");
    const std::filesystem::path first = buildFresh(cache, keyFor(folder / "fib.car"));
    writeOld(folder / "fib.car", "print(22)\n");
    buildFresh(cache, keyFor(folder / "fib.car"));
    writeOld(folder / "fib.car", "print(1)\n");
    driver::CacheEntry entry = cache.open(keyFor(folder / "fib.car"));
    REQUIRE(entry.program().has_value());
    CHECK(*entry.program() == first);
}

TEST(anotherShapingIsAnotherProgram) {
    const std::filesystem::path folder = freshFolder("cache_shaping");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    writeOld(folder / "fib.car", "print(1)\n");
    const std::filesystem::path fast = buildFresh(cache, keyFor(folder / "fib.car", "optimize=2"));
    CHECK(!hits(cache, keyFor(folder / "fib.car", "optimize=0")));
    const std::filesystem::path quick = buildFresh(cache, keyFor(folder / "fib.car", "optimize=0"));
    CHECK(fast != quick);
    CHECK(hits(cache, keyFor(folder / "fib.car", "optimize=2")));
    CHECK(hits(cache, keyFor(folder / "fib.car", "optimize=0")));
}

TEST(theSameSourcesInTwoFoldersShareOneProgram) {
    const std::filesystem::path folder = freshFolder("cache_shared");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    std::filesystem::create_directories(folder / "a");
    std::filesystem::create_directories(folder / "b");
    writeOld(folder / "a" / "fib.car", "print(1)\n");
    writeOld(folder / "b" / "fib.car", "print(1)\n");
    const std::filesystem::path first = buildFresh(cache, keyFor(folder / "a" / "fib.car"));
    const std::filesystem::path second = buildFresh(cache, keyFor(folder / "b" / "fib.car"));
    CHECK(first == second);
    CHECK(std::filesystem::exists(second));
}

// The second run waits on the first's lock, then finds what the first built instead of building it again.
TEST(aSecondRunWaitsForTheFirstsBuild) {
    const std::filesystem::path folder = freshFolder("cache_lock");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    writeOld(folder / "fib.car", "print(1)\n");
    bool secondFound = false;
    std::thread second;
    {
        driver::CacheEntry first = cache.open(keyFor(folder / "fib.car"));
        second = std::thread([&] { secondFound = hits(cache, keyFor(folder / "fib.car")); });
        std::this_thread::sleep_for(200ms);
        build(first, folder / "fib.car");
    }
    second.join();
    CHECK(secondFound);
}

TEST(programsUnusedForKeepDaysAreDeleted) {
    const std::filesystem::path folder = freshFolder("cache_clean");
    HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    writeOld(folder / "fib.car", "print(1)\n");
    const std::filesystem::path program = buildFresh(cache, keyFor(folder / "fib.car"));
    clock.time += 24h * 4;
    cache.cleanIfDue(5);
    CHECK(std::filesystem::exists(program));
    clock.time += 24h * 2;
    cache.cleanIfDue(5);
    CHECK(!std::filesystem::exists(program));
    CHECK(!hits(cache, keyFor(folder / "fib.car")));
}

TEST(aFoundProgramCountsAsUsed) {
    const std::filesystem::path folder = freshFolder("cache_used");
    HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    writeOld(folder / "fib.car", "print(1)\n");
    const std::filesystem::path program = buildFresh(cache, keyFor(folder / "fib.car"));
    clock.time += 24h * 3;
    CHECK(hits(cache, keyFor(folder / "fib.car")));
    clock.time += 24h * 3;
    cache.cleanIfDue(5);
    CHECK(std::filesystem::exists(program));
}

TEST(cleaningRunsAtMostOnceADay) {
    const std::filesystem::path folder = freshFolder("cache_daily");
    HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    writeOld(folder / "fib.car", "print(1)\n");
    const std::filesystem::path program = buildFresh(cache, keyFor(folder / "fib.car"));
    clock.time += 12h;
    cache.cleanIfDue(1);
    CHECK(std::filesystem::exists(program));
    // Unused for 30 hours, past a day, but the last cleaning was 18 hours ago.
    clock.time += 18h;
    cache.cleanIfDue(1);
    CHECK(std::filesystem::exists(program));
    clock.time += 7h;
    cache.cleanIfDue(1);
    CHECK(!std::filesystem::exists(program));
}

TEST(anEntryDroppedWithoutStoringTakesItsWorkFolder) {
    const std::filesystem::path folder = freshFolder("cache_dropped");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    writeOld(folder / "fib.car", "print(1)\n");
    const std::filesystem::path work = cache.open(keyFor(folder / "fib.car")).workFolder();
    CHECK(!std::filesystem::exists(work));
}

// A run killed while building leaves its work folder in the cache's tmp: gone after a day.
TEST(workFoldersLeftByAKilledRunAreDeletedAfterADay) {
    const std::filesystem::path folder = freshFolder("cache_work");
    HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    const std::filesystem::path left = folder / "cache" / "tmp" / "1234-1";
    std::filesystem::create_directories(left);
    write(left / "fib.obj", "half a build");
    clock.time += 2h;
    cache.cleanIfDue(5);
    CHECK(std::filesystem::exists(left));
    clock.time += 24h;
    cache.cleanIfDue(5);
    CHECK(!std::filesystem::exists(left));
}

TEST(theCacheIsPerUserByDefault) {
    const std::filesystem::path folder = driver::defaultCacheFolder();
    CHECK(folder.filename() == "caracal");
    CHECK(folder.parent_path() == std::filesystem::path(_wgetenv(L"LOCALAPPDATA")));
}

namespace {

const std::string libraryBytes = "a library's machine code";

std::filesystem::path libraryIn(driver::ProgramCache& cache, const std::string& shaping = "caracal 1") {
    return cache.library(shaping, "runtime.lib",
                         {reinterpret_cast<const unsigned char*>(libraryBytes.data()), libraryBytes.size()});
}

} // namespace

// Compiled libraries (docs/design/building.md): written the first time, then found and never written again.
TEST(aLibraryIsWrittenOnceThenFound) {
    const std::filesystem::path folder = freshFolder("cache_library");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    const std::filesystem::path library = libraryIn(cache);
    CHECK(library.filename() == "runtime.lib");
    CHECK_EQUAL(bytesOf(library), libraryBytes);
    rewriteKeepingTime(library, std::string(libraryBytes.size(), 'x'));
    CHECK(libraryIn(cache) == library);
    CHECK_EQUAL(bytesOf(library), std::string(libraryBytes.size(), 'x'));
}

TEST(anotherShapingIsAnotherLibrary) {
    const std::filesystem::path folder = freshFolder("cache_library_shaping");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    const std::filesystem::path first = libraryIn(cache, "caracal 1");
    const std::filesystem::path second = libraryIn(cache, "caracal 2");
    CHECK(first != second);
    CHECK_EQUAL(bytesOf(first), libraryBytes);
    CHECK_EQUAL(bytesOf(second), libraryBytes);
}

// A run killed while writing, or a full disk, may leave part of a library: it never counts as written.
TEST(aCutShortLibraryIsWrittenAgain) {
    const std::filesystem::path folder = freshFolder("cache_library_short");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    const std::filesystem::path library = libraryIn(cache);
    write(library, libraryBytes.substr(0, 5));
    CHECK(libraryIn(cache) == library);
    CHECK_EQUAL(bytesOf(library), libraryBytes);
}

// Each run writes under a name of its own and renames, so runs at once never see each other's half-written file.
TEST(runsAtOnceAllGetTheWholeLibrary) {
    const std::filesystem::path folder = freshFolder("cache_library_runs");
    const HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    std::vector<std::filesystem::path> found(8);
    std::vector<std::string> contents(8);
    std::vector<std::thread> runs;
    for (std::size_t run = 0; run < found.size(); ++run) {
        runs.emplace_back([&, run] {
            found[run] = libraryIn(cache);
            contents[run] = bytesOf(found[run]);
        });
    }
    for (std::thread& run : runs) {
        run.join();
    }
    for (std::size_t run = 0; run < found.size(); ++run) {
        CHECK(found[run] == found[0]);
        CHECK_EQUAL(contents[run], libraryBytes);
    }
    CHECK(std::filesystem::is_empty(folder / "cache" / "tmp"));
}

// Runs make and delete their own files while two others clean: what is gone by the time its age is read is passed by,
// and a folder both cleaners delete ends for both.
TEST(cleaningPassesByWhatOtherRunsTakeAway) {
    const std::filesystem::path folder = freshFolder("cache_clean_runs");
    std::atomic<bool> cleaned = false;
    std::vector<std::thread> runs;
    for (const char* where : {"tmp", "o", "l", "h"}) {
        const std::filesystem::path busy = folder / "cache" / where;
        std::filesystem::create_directories(busy);
        runs.emplace_back([busy, &cleaned] {
            std::error_code ignored;
            while (!cleaned) {
                std::filesystem::create_directories(busy / "work", ignored);
                write(busy / "work" / "fib.obj", "a build");
                write(busy / "runtime.lib", "a library");
                std::filesystem::remove(busy / "work" / "fib.obj", ignored);
                std::filesystem::remove(busy / "work", ignored);
                std::filesystem::remove(busy / "runtime.lib", ignored);
            }
        });
    }
    std::vector<std::string> failures(2);
    std::vector<std::thread> cleaners;
    for (std::string& failure : failures) {
        cleaners.emplace_back([&folder, &failure] {
            HandClock clock;
            driver::ProgramCache cache(folder / "cache", clock);
            for (int day = 0; day < 50 && failure.empty(); ++day) {
                clock.time += 25h;
                try {
                    cache.cleanIfDue(5);
                } catch (const std::filesystem::filesystem_error& error) {
                    failure = error.what();
                }
            }
        });
    }
    for (std::thread& cleaner : cleaners) {
        cleaner.join();
    }
    cleaned = true;
    for (std::thread& run : runs) {
        run.join();
    }
    CHECK_EQUAL(failures, std::vector<std::string>(2));
}

// Two runs that start together both find the cleaning due and delete the same folders: both end, and the folders go.
// Each round has plenty to delete, so the two meet.
TEST(twoRunsCleaningAtOnceBothEnd) {
    const std::filesystem::path folder = freshFolder("cache_clean_twice");
    const std::filesystem::path left = folder / "cache" / "tmp";
    constexpr int rounds = 10;
    std::barrier together(3);
    std::vector<std::thread> cleaners;
    for (int cleaner = 0; cleaner < 2; ++cleaner) {
        cleaners.emplace_back([&] {
            HandClock clock;
            driver::ProgramCache cache(folder / "cache", clock);
            for (int round = 0; round < rounds; ++round) {
                clock.time += 25h;
                together.arrive_and_wait();
                cache.cleanIfDue(5);
                together.arrive_and_wait();
            }
        });
    }
    for (int round = 0; round < rounds; ++round) {
        for (int work = 0; work < 20; ++work) {
            const std::filesystem::path made = left / std::to_string(work);
            std::filesystem::create_directories(made);
            write(made / "fib.obj", "a build");
            write(made / "fib.exe", "a program");
        }
        together.arrive_and_wait();
        together.arrive_and_wait();
        CHECK(std::filesystem::is_empty(left));
    }
    for (std::thread& cleaner : cleaners) {
        cleaner.join();
    }
}

TEST(librariesUnusedForKeepDaysAreDeleted) {
    const std::filesystem::path folder = freshFolder("cache_library_clean");
    HandClock clock;
    driver::ProgramCache cache(folder / "cache", clock);
    const std::filesystem::path library = libraryIn(cache);
    clock.time += 24h * 3;
    libraryIn(cache);
    clock.time += 24h * 3;
    cache.cleanIfDue(5);
    CHECK(std::filesystem::exists(library));
    clock.time += 24h * 6;
    cache.cleanIfDue(5);
    CHECK(!std::filesystem::exists(library));
    CHECK_EQUAL(bytesOf(libraryIn(cache)), libraryBytes);
}
