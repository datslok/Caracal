#pragma once

#include "base/clock.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace driver {

// What a cached program is looked up by (docs/design/building.md; Zig's two layers, docs/research/RUN_COMMAND.md).
struct CacheKey {
    // All that shapes the program besides its sources' contents: the compiler, LLVM, the settings, the name the
    // program prints for its source. Programs with the same shaping and sources share one entry.
    std::string shaping;
    // The source file run, absolute: with the shaping, it names the list of files read and what they held.
    std::filesystem::path source;
    // The program's file name in its entry: fib.exe.
    std::string programName;
};

// A source file the compiler read, and the text it read: the text is hashed, not the file again, so a file changed
// after the build is never recorded as built.
struct SourceRead {
    std::filesystem::path path;
    std::string_view text;
};

class CacheEntry;

/*
 * Built programs, each in a folder named by its fingerprint: the shaping and every source's contents, hashed by
 * BLAKE3. A key's list records each source's size, time and hash, so a source is read again only when its size or
 * time changed: a run's cost grows with the files changed, not with all of them (rule 8).
 */
class ProgramCache {
public:
    ProgramCache(std::filesystem::path folder, const base::Clock& clock);

    // Locks the key, so two runs of one program build it once, and looks for the program; the lock holds until the
    // entry is dropped, which the caller does before starting the program. Without `mayFind` it looks for none, as if
    // never built.
    CacheEntry open(const CacheKey& key, bool mayFind = true);

    // A compiled library, written the first time a shaping needs it and found after (docs/design/building.md): its
    // path, l/<shaping's hash>/<fileName>. Written under a name of this run's own and renamed, so a cut-short file
    // never counts.
    std::filesystem::path library(std::string_view shaping, std::string_view fileName,
                                  std::span<const unsigned char> bytes);

    // At most once a day: deletes the programs and libraries unused for keepDays days, and work folders a day old.
    void cleanIfDue(int keepDays);

private:
    friend class CacheEntry;
    std::filesystem::path folder;
    const base::Clock& clock;
};

class CacheEntry {
public:
    CacheEntry(CacheEntry&&) noexcept;
    ~CacheEntry();

    // The program when the cache has it, built from sources as they are now.
    std::optional<std::filesystem::path> program() const;

    // An empty folder of this run's own to build the program into, on a miss.
    std::filesystem::path workFolder() const;

    // Moves the work folder's program into place under its fingerprint and records the sources read; returns the
    // program's path.
    std::filesystem::path store(std::span<const SourceRead> sources);

private:
    friend class ProgramCache;
    struct State;
    explicit CacheEntry(std::unique_ptr<State> state);
    std::unique_ptr<State> state;
};

// The cache's folder when the setting leaves it empty: %LOCALAPPDATA%\caracal (the user's choice).
std::filesystem::path defaultCacheFolder();

} // namespace driver
