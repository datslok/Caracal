#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace test {

// What a test is waiting for, kept in a file in the helper's own temporary folder: a helper killed for a hang can't
// say it, so the run reads it there instead (docs/architecture/testing.md).
inline constexpr const char* stepFileName = "step.txt";

// Recorded as each test starts and after each program it runs: no wait outside the test's code.
inline constexpr std::string_view testsOwnCode = "the test's own code";

// Records "waiting since 08:21:56.982 for: <what>", the time of day so it matches the files' times.
void recordStep(std::string_view what);

// The step last recorded in that folder, or empty when none was.
std::string recordedStep(const std::filesystem::path& folder);

} // namespace test
