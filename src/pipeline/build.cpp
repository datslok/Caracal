#include "pipeline/build.h"

#include "base/interner.h"
#include "check/check.h"
#include "codegen/codegen.h"
#include "lex/tokenized_file.h"
#include "lower/lower.h"
#include "parse/parse.h"

#include <llvm/IR/LLVMContext.h>

#include <optional>
#include <string>
#include <string_view>

namespace pipeline {

namespace {

// Until the `lower-slice` step: the checker accepts more than lowering can run yet.
constexpr std::string_view notRunnableYet =
    "checked, but running it isn't built yet; so far Caracal runs only `print` of whole numbers";

} // namespace

bool buildProgram(const std::filesystem::path& sourceFile, const std::filesystem::path& executable,
                  const std::filesystem::path& workFolder, const Settings& settings, source::SourceFiles& files,
                  diagnostics::Collector& collector) {
    const std::optional<source::FileId> file = files.load(sourceFile, collector);
    if (!file) {
        return false;
    }
    // Lexing, parsing and checking each go on after a mistake, so one run reports every mistake they can find.
    base::Interner names;
    const lex::TokenizedFile tokens = lex::tokenize(files, *file, names, collector);
    const parse::Tree tree = parse::parseFile(tokens, files, collector);
    const program::Program checked = check::checkFile(tree, tokens, names, files, collector);
    if (collector.errorCount() > 0) {
        return false;
    }
    if (!lower::canLower(checked)) {
        collector.report({.kind = diagnostics::Kind::notBuiltYet,
                          .span = std::nullopt,
                          .message = std::string(notRunnableYet)});
        return false;
    }
    llvm::LLVMContext context;
    lower::LoweredProgram lowered = lower::lowerProgram(checked, context);
    return codegen::buildExecutable(lowered, settings.codegen, executable, workFolder, collector);
}

} // namespace pipeline
