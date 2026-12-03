#include "codegen/link.h"

#include <lld/Common/Driver.h>
#include <llvm/Support/raw_ostream.h>

#include <cstdint>
#include <format>
#include <stdexcept>
#include <string>

LLD_HAS_DRIVER(coff)

namespace codegen {

namespace {

// lld's lines start "lld-link: error: "; the message reads better without the program's name.
std::string withoutLinkerName(std::string text) {
    const std::string prefix = "lld-link: ";
    std::string cleaned;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        end = end == std::string::npos ? text.size() : end;
        std::string_view line(text.data() + start, end - start);
        if (line.starts_with(prefix)) {
            line.remove_prefix(prefix.size());
        }
        if (!line.empty()) {
            cleaned += (cleaned.empty() ? "" : "; ") + std::string(line);
        }
        start = end + 1;
    }
    return cleaned;
}

} // namespace

bool link(const LinkJob& job, diagnostics::Collector& collector) {
    // lld may not run again after it crashed (canRunAgain): a compiler bug, never the user's.
    static bool linkerUsable = true;
    if (!linkerUsable) {
        throw std::logic_error("lld crashed in an earlier link and can't run again");
    }
    std::vector<std::string> arguments = {
        "lld-link",
        "/nologo",
        "/out:" + job.executable.string(),
        "/entry:" + std::string(job.entry),
        "/subsystem:console",
        "/machine:x64",
        // No C runtime: nothing of it may slip in.
        "/nodefaultlib",
        // The PE header's time stamp becomes a hash of the file, so builds are identical (rule 9).
        "/Brepro",
        // Reserved, not committed: Windows takes memory only as the stack grows into it.
        "/stack:" + std::to_string(static_cast<std::uint64_t>(job.stackMegabytes) * 1024 * 1024),
    };
    for (const std::filesystem::path& input : job.inputs) {
        arguments.push_back(input.string());
    }
    std::vector<const char*> pointers;
    for (const std::string& argument : arguments) {
        pointers.push_back(argument.c_str());
    }

    std::string output;
    llvm::raw_string_ostream outputStream(output);
    const lld::Result result = lld::lldMain(pointers, outputStream, outputStream, {{lld::WinLink, &lld::coff::link}});
    linkerUsable = result.canRunAgain;
    if (result.retCode != 0) {
        collector.report({.kind = diagnostics::Kind::linkFailed,
                          .span = std::nullopt,
                          .message = std::format("linking `{}` failed: {}", job.executable.generic_string(),
                                                 withoutLinkerName(output))});
        return false;
    }
    return true;
}

} // namespace codegen
