#include "lower/debug_locations.h"

#include <llvm/BinaryFormat/Dwarf.h>

namespace lower {

namespace {

// LLVM's default DWARF version. Without the module's "CodeView" flag LLVM writes DWARF even for Windows' objects.
constexpr std::uint32_t dwarfVersion = 5;

// DWARF has no number for Caracal; C's is the plainest a reader knows. What debuggers should see is the debugger
// step's question (docs/research/CALL_STACK.md).
constexpr std::uint16_t sourceLanguage = llvm::dwarf::DW_LANG_C;

} // namespace

DebugLocations::DebugLocations(llvm::Module& module, const source::SourceFiles& files)
    : module(module), files(files), builder(module) {
    // No folder: a path in the program would differ between folders and could hold a home folder (rule 7).
    for (std::uint32_t index = 0; index < files.fileCount(); ++index) {
        fileEntries.push_back(builder.createFile(files.name(source::FileId{.value = index}), ""));
    }
    // Full, not line tables only: with line tables only LLVM leaves out a function's own entry, and so its name, when
    // nothing was inlined into it. There are no variables or types to describe, so full costs next to nothing more.
    builder.createCompileUnit(llvm::DISourceLanguageName(sourceLanguage), fileEntries.front(), "caracal", false, "", 0,
                              "", llvm::DICompileUnit::FullDebug);
    functionType = builder.createSubroutineType(builder.getOrCreateTypeArray({}));
}

llvm::DISubprogram* DebugLocations::describe(llvm::Function& target, const program::Function& function,
                                             std::string_view name) {
    const source::Location location = files.locate(function.at);
    llvm::DIFile* file = fileEntries[location.file.value];
    llvm::DISubprogram* subprogram =
        builder.createFunction(file, name, "", file, location.line, functionType, location.line, llvm::DINode::FlagZero,
                               llvm::DISubprogram::SPFlagDefinition);
    target.setSubprogram(subprogram);
    return subprogram;
}

llvm::DILocation* DebugLocations::at(base::Position position, llvm::DISubprogram* scope) const {
    const source::Location location = files.locate(position);
    return llvm::DILocation::get(module.getContext(), location.line, location.column, scope);
}

void DebugLocations::finish() {
    builder.finalize();
    module.addModuleFlag(llvm::Module::Warning, "Dwarf Version", dwarfVersion);
    module.addModuleFlag(llvm::Module::Warning, "Debug Info Version", llvm::DEBUG_METADATA_VERSION);
}

} // namespace lower
