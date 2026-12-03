#include "codegen/stack_table.h"

#include "runtime/stack_table.h"

#include <llvm/DebugInfo/DIContext.h>
#include <llvm/DebugInfo/DWARF/DWARFContext.h>
#include <llvm/DebugInfo/DWARF/DWARFDie.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GlobalVariable.h>

#include <algorithm>
#include <compare>
#include <cstdint>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace codegen {

namespace {

// A place in the object's code: its section's index and the offset in it.
using CodePlace = std::pair<std::uint64_t, std::uint64_t>;

struct FunctionCode {
    std::string symbol;
    CodePlace start;
    std::uint64_t size = 0;
};

// A frame before its texts are laid out: names and files as text, the caller by its index.
struct FrameKey {
    std::string name;
    std::string file;
    std::uint32_t line = 0;
    std::uint32_t column = 0;
    std::uint32_t caller = runtime::noFrame;

    auto operator<=>(const FrameKey&) const = default;
};

// LLVM's answer when it has no name or file.
std::string textOrNothing(const std::string& text) {
    return text == llvm::DILineInfo::BadString ? "" : text;
}

std::map<CodePlace, std::string> functionSymbols(const llvm::object::ObjectFile& object) {
    std::map<CodePlace, std::string> symbols;
    for (const llvm::object::SymbolRef& symbol : object.symbols()) {
        if (llvm::cantFail(symbol.getType()) != llvm::object::SymbolRef::ST_Function) {
            continue;
        }
        const llvm::object::section_iterator section = llvm::cantFail(symbol.getSection());
        if (section != object.section_end()) {
            symbols[{section->getIndex(), llvm::cantFail(symbol.getAddress())}] =
                llvm::cantFail(symbol.getName()).str();
        }
    }
    return symbols;
}

// Each function's code, from its entry in the debug data, and in order of place, so the table is the same each time.
std::vector<FunctionCode> functionsOf(llvm::DWARFContext& context, const llvm::object::ObjectFile& object) {
    const std::map<CodePlace, std::string> symbols = functionSymbols(object);
    std::vector<FunctionCode> functions;
    for (const std::unique_ptr<llvm::DWARFUnit>& unit : context.compile_units()) {
        unit->getUnitDIE(false);
        for (const llvm::DWARFDebugInfoEntry& entry : unit->dies()) {
            const llvm::DWARFDie die(unit.get(), &entry);
            std::uint64_t low = 0;
            std::uint64_t high = 0;
            std::uint64_t section = 0;
            if (die.getTag() != llvm::dwarf::DW_TAG_subprogram || !die.getLowAndHighPC(low, high, section)) {
                continue;
            }
            const auto symbol = symbols.find({section, low});
            if (symbol == symbols.end()) {
                throw std::logic_error("a function in the debug data has no symbol in the object");
            }
            functions.push_back({.symbol = symbol->second, .start = {section, low}, .size = high - low});
        }
    }
    std::ranges::sort(functions, {}, &FunctionCode::start);
    return functions;
}

// Where the answer to "which frames is this code in" may change: each line-table row, and each inlined call's ends.
std::set<CodePlace> rowStarts(llvm::DWARFContext& context) {
    std::set<CodePlace> starts;
    for (const std::unique_ptr<llvm::DWARFUnit>& unit : context.compile_units()) {
        if (const llvm::DWARFDebugLine::LineTable* lines = context.getLineTableForUnit(unit.get())) {
            for (const llvm::DWARFDebugLine::Row& row : lines->Rows) {
                starts.insert({row.Address.SectionIndex, row.Address.Address});
            }
        }
        for (const llvm::DWARFDebugInfoEntry& entry : unit->dies()) {
            const llvm::DWARFDie die(unit.get(), &entry);
            if (die.getTag() != llvm::dwarf::DW_TAG_inlined_subroutine) {
                continue;
            }
            llvm::Expected<llvm::DWARFAddressRangesVector> ranges = die.getAddressRanges();
            if (!ranges) {
                llvm::consumeError(ranges.takeError());
                continue;
            }
            for (const llvm::DWARFAddressRange& range : *ranges) {
                starts.insert({range.SectionIndex, range.LowPC});
                starts.insert({range.SectionIndex, range.HighPC});
            }
        }
    }
    return starts;
}

class TableBuilder {
public:
    explicit TableBuilder(llvm::DWARFContext& context) : context(context) {}

    void addFunction(const FunctionCode& function, const std::set<CodePlace>& starts) {
        const auto firstRow = static_cast<std::uint32_t>(rows.size());
        const CodePlace end = {function.start.first, function.start.second + function.size};
        for (auto start = starts.lower_bound(function.start); start != starts.end() && *start < end; ++start) {
            const std::uint32_t frame = innermostFrame(*start);
            if (frame == runtime::noFrame) {
                continue;
            }
            if (rows.size() > firstRow && rows.back().frame == frame) {
                continue;
            }
            rows.push_back(
                {.offset = static_cast<std::uint32_t>(start->second - function.start.second), .frame = frame});
        }
        functions.push_back({.symbol = function.symbol,
                             .size = static_cast<std::uint32_t>(function.size),
                             .firstRow = firstRow,
                             .rowCount = static_cast<std::uint32_t>(rows.size()) - firstRow});
    }

    std::unique_ptr<llvm::Module> module(llvm::LLVMContext& llvmContext) const;

private:
    struct TableFunction {
        std::string symbol;
        std::uint32_t size;
        std::uint32_t firstRow;
        std::uint32_t rowCount;
    };

    // The chain of frames the code at the place is in, outermost first, so each frame's caller is known when it is
    // added; the innermost's index is returned.
    std::uint32_t innermostFrame(CodePlace place) {
        const llvm::DILineInfoSpecifier specifier(llvm::DILineInfoSpecifier::FileLineInfoKind::RawValue,
                                                  llvm::DINameKind::ShortName);
        const llvm::DIInliningInfo chain =
            context.getInliningInfoForAddress({.Address = place.second, .SectionIndex = place.first}, specifier);
        std::uint32_t caller = runtime::noFrame;
        for (std::uint32_t index = chain.getNumberOfFrames(); index-- > 0;) {
            const llvm::DILineInfo& info = chain.getFrame(index);
            caller = frameIndex({.name = textOrNothing(info.FunctionName),
                                 .file = textOrNothing(info.FileName),
                                 .line = info.Line,
                                 .column = info.Column,
                                 .caller = caller});
        }
        return caller;
    }

    std::uint32_t frameIndex(const FrameKey& key) {
        const auto [found, added] = frameIndices.try_emplace(key, static_cast<std::uint32_t>(frames.size()));
        if (added) {
            frames.push_back(key);
        }
        return found->second;
    }

    llvm::DWARFContext& context;
    std::vector<TableFunction> functions;
    std::vector<runtime::StackRow> rows;
    std::vector<FrameKey> frames;
    std::map<FrameKey, std::uint32_t> frameIndices;
};

// Each text once, in order of first use.
class Texts {
public:
    std::pair<std::uint32_t, std::uint32_t> add(const std::string& text) {
        const auto [found, added] = offsets.try_emplace(text, static_cast<std::uint32_t>(bytes.size()));
        if (added) {
            bytes += text;
        }
        return {found->second, static_cast<std::uint32_t>(text.size())};
    }

    const std::string& all() const {
        return bytes;
    }

private:
    std::string bytes;
    std::map<std::string, std::uint32_t> offsets;
};

// The function's address minus the image's, 32 bits: lld writes it as IMAGE_REL_AMD64_ADDR32NB, as in .pdata.
llvm::Constant* imageRelative(llvm::Module& module, const std::string& symbol) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* i64 = llvm::Type::getInt64Ty(context);
    llvm::GlobalValue* imageBase = module.getNamedGlobal("__ImageBase");
    if (!imageBase) {
        auto* declared = new llvm::GlobalVariable(module, llvm::Type::getInt8Ty(context), true,
                                                  llvm::GlobalValue::ExternalLinkage, nullptr, "__ImageBase");
        declared->setDSOLocal(true);
        imageBase = declared;
    }
    llvm::Function* function = llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context), false),
                                                      llvm::Function::ExternalLinkage, symbol, module);
    function->setDSOLocal(true);
    return llvm::ConstantExpr::getTrunc(llvm::ConstantExpr::getSub(llvm::ConstantExpr::getPtrToInt(function, i64),
                                                                   llvm::ConstantExpr::getPtrToInt(imageBase, i64)),
                                        llvm::Type::getInt32Ty(context));
}

llvm::Constant* wordArray(llvm::LLVMContext& context, const std::vector<llvm::Constant*>& words) {
    return llvm::ConstantArray::get(llvm::ArrayType::get(llvm::Type::getInt32Ty(context), words.size()), words);
}

llvm::Constant* arrayOf(llvm::LLVMContext& context, const std::vector<llvm::Constant*>& entries,
                        std::uint64_t wordsEach) {
    llvm::Type* entry = llvm::ArrayType::get(llvm::Type::getInt32Ty(context), wordsEach);
    return llvm::ConstantArray::get(llvm::ArrayType::get(entry, entries.size()), entries);
}

std::unique_ptr<llvm::Module> TableBuilder::module(llvm::LLVMContext& llvmContext) const {
    auto table = std::make_unique<llvm::Module>("stack table", llvmContext);
    llvm::Type* i32 = llvm::Type::getInt32Ty(llvmContext);
    auto word = [&](std::uint32_t value) { return llvm::ConstantInt::get(i32, value); };

    std::vector<llvm::Constant*> functionEntries;
    for (const TableFunction& function : functions) {
        functionEntries.push_back(wordArray(llvmContext, {imageRelative(*table, function.symbol), word(function.size),
                                                          word(function.firstRow), word(function.rowCount)}));
    }
    std::vector<llvm::Constant*> rowEntries;
    for (const runtime::StackRow& row : rows) {
        rowEntries.push_back(wordArray(llvmContext, {word(row.offset), word(row.frame)}));
    }
    Texts texts;
    std::vector<llvm::Constant*> frameEntries;
    for (const FrameKey& frame : frames) {
        const auto [name, nameLength] = texts.add(frame.name);
        const auto [file, fileLength] = texts.add(frame.file);
        frameEntries.push_back(wordArray(llvmContext, {word(name), word(nameLength), word(file), word(fileLength),
                                                       word(frame.line), word(frame.column), word(frame.caller)}));
    }
    llvm::Constant* header = wordArray(llvmContext, {word(static_cast<std::uint32_t>(functions.size())),
                                                     word(static_cast<std::uint32_t>(rows.size())),
                                                     word(static_cast<std::uint32_t>(frames.size())),
                                                     word(static_cast<std::uint32_t>(texts.all().size()))});
    constexpr std::uint64_t functionWords = sizeof(runtime::StackFunction) / sizeof(std::uint32_t);
    constexpr std::uint64_t rowWords = sizeof(runtime::StackRow) / sizeof(std::uint32_t);
    constexpr std::uint64_t frameWords = sizeof(runtime::StackFrame) / sizeof(std::uint32_t);
    llvm::Constant* contents = llvm::ConstantStruct::getAnon(
        {header, arrayOf(llvmContext, functionEntries, functionWords), arrayOf(llvmContext, rowEntries, rowWords),
         arrayOf(llvmContext, frameEntries, frameWords),
         llvm::ConstantDataArray::getString(llvmContext, texts.all(), false)});
    auto* global = new llvm::GlobalVariable(*table, contents->getType(), true, llvm::GlobalValue::ExternalLinkage,
                                            contents, runtime::stackTableName);
    global->setDSOLocal(true);
    global->setSection(runtime::stackTableSection);
    global->setAlignment(llvm::Align(alignof(runtime::StackTable)));
    return table;
}

} // namespace

void exposeFunctionsToTheStackTable(llvm::Module& module) {
    for (llvm::Function& function : module) {
        if (!function.isDeclaration() && function.getSubprogram()) {
            function.setLinkage(llvm::GlobalValue::ExternalLinkage);
            function.setDSOLocal(true);
        }
    }
}

std::unique_ptr<llvm::Module> stackTableModule(const llvm::object::ObjectFile& object, llvm::LLVMContext& context) {
    std::unique_ptr<llvm::DWARFContext> dwarf = llvm::DWARFContext::create(object);
    const std::vector<FunctionCode> functions = functionsOf(*dwarf, object);
    const std::set<CodePlace> starts = rowStarts(*dwarf);
    TableBuilder builder(*dwarf);
    for (const FunctionCode& function : functions) {
        builder.addFunction(function, starts);
    }
    return builder.module(context);
}

} // namespace codegen
