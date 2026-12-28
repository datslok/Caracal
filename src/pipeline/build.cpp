#include "pipeline/build.h"

#include "base/interner.h"
#include "check/check.h"
#include "codegen/codegen.h"
#include "lex/tokenized_file.h"
#include "lower/lower.h"
#include "parse/parse.h"
#include "pipeline/window_file.h"

#include <llvm/IR/LLVMContext.h>

#include <optional>
#include <string>
#include <string_view>

namespace pipeline {

bool buildProgram(const std::filesystem::path& sourceFile, const std::filesystem::path& executable,
                  const std::filesystem::path& workFolder, const std::vector<std::filesystem::path>& libraries,
                  const Settings& settings, base::StageTimes& times, source::SourceFiles& files,
                  diagnostics::Collector& collector) {
    const std::optional<source::FileId> file = [&] {
        const auto reading = times.time("reading");
        return files.load(sourceFile, collector);
    }();
    if (!file) {
        return false;
    }
    // Lexing, parsing and checking each go on after a mistake, so one run reports every mistake they can find.
    base::Interner names;
    const lex::TokenizedFile tokens = [&] {
        const auto lexing = times.time("lexing");
        lex::TokenizedFile lexed = lex::tokenize(files, *file, names, settings.lex, collector);
        joinWindowFile(lexed, files, names, settings.lex, collector);
        return lexed;
    }();
    const parse::Tree tree = [&] {
        const auto parsing = times.time("parsing");
        return parse::parseFile(tokens, files, collector);
    }();
    const program::Program checked = [&] {
        const auto checking = times.time("checking");
        return check::checkFile(tree, tokens, names, settings.lex, settings.check, files, collector);
    }();
    if (collector.errorCount() > 0) {
        return false;
    }
    llvm::LLVMContext context;
    lower::LoweredProgram lowered = [&] {
        const auto lowering = times.time("lowering");
        return lower::lowerProgram(checked, files, names, settings.lower, context);
    }();
    return codegen::buildExecutable(lowered, settings.codegen, executable, workFolder, libraries, times, collector);
}

} // namespace pipeline
