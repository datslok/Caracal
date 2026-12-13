#include "lower/element_printers.h"

#include <llvm/IR/IRBuilder.h>

#include <format>

namespace lower {

using program::Type;

std::string textBeforePart(const program::BuiltType& shape, const base::Interner& names, std::size_t part) {
    const bool isStruct = shape.kind == program::BuiltKind::structure;
    std::string text = ", ";
    if (part == 0) {
        text = isStruct ? std::format("{}(", names.text(shape.structName)) : "(";
    }
    if (!shape.names.empty()) {
        text += std::format("{} {} ", names.text(shape.names[part]), isStruct ? "=" : ":=");
    }
    return text;
}

llvm::Function* ElementPrinters::of(Type type, bool hasDecimals) {
    const auto found = functions.find({type, hasDecimals});
    if (found != functions.end()) {
        return found->second;
    }
    llvm::Function* function = made(type, hasDecimals);
    functions.emplace(std::pair(type, hasDecimals), function);
    return function;
}

llvm::Function* ElementPrinters::made(Type type, bool hasDecimals) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    llvm::Type* i32 = llvm::Type::getInt32Ty(context);
    auto* function =
        llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context), {pointer, i32, pointer}, false),
                               llvm::Function::InternalLinkage, "caracal.gather", module);
    llvm::Value* element = function->getArg(0);
    llvm::Value* decimals = function->getArg(1);
    llvm::Value* gathered = function->getArg(2);
    llvm::IRBuilder<> builder(llvm::BasicBlock::Create(context, "entry", function));
    if (table.isList(type)) {
        gatherList(builder, element, type, gathered, decimals, hasDecimals);
        builder.CreateRetVoid();
        return function;
    }
    if (!table.hasParts(type)) {
        gather(builder, element, type, gathered, decimals, hasDecimals);
        builder.CreateRetVoid();
        return function;
    }
    const program::BuiltType& shape = table.shape(type);
    for (std::size_t part = 0; part < shape.parts.size(); ++part) {
        runtime.gatherText(builder, gathered, textBeforePart(shape, names, part));
        const Type partType = shape.parts[part];
        llvm::Value* address = builder.CreateStructGEP(types.of(type), element, static_cast<unsigned>(part));
        gather(builder, address, partType, gathered, decimals, hasDecimals);
    }
    runtime.gatherText(builder, gathered, ")");
    builder.CreateRetVoid();
    return function;
}

void ElementPrinters::gather(llvm::IRBuilder<>& builder, llvm::Value* address, Type type, llvm::Value* gathered,
                             llvm::Value* decimals, bool hasDecimals) {
    if (table.hasParts(type) || table.isList(type)) {
        builder.CreateCall(of(type, hasDecimals), {address, decimals, gathered});
        return;
    }
    llvm::Value* value = builder.CreateLoad(types.inMemory(type), address);
    if (program::isWhole(type)) {
        value = builder.CreateIntCast(value, builder.getInt64Ty(), !program::isUnsigned(type));
    }
    runtime.gatherValue(builder, gathered, value, type, hasDecimals ? decimals : nullptr);
}

// A list inside a list, always on one line: the runtime goes through it, its elements gathered by their type's
// function.
void ElementPrinters::gatherList(llvm::IRBuilder<>& builder, llvm::Value* address, Type type, llvm::Value* gathered,
                                 llvm::Value* decimals, bool hasDecimals) {
    const Type element = table.shape(type).element;
    llvm::Value* list = builder.CreateLoad(types.of(type), address);
    runtime.gatherList(builder, gathered,
                       {.elements = builder.CreateExtractValue(list, 0),
                        .length = builder.CreateExtractValue(list, 1),
                        .elementBytes = types.bytes(element),
                        .decimals = decimals,
                        .all = nullptr,
                        .ending = 0},
                       of(element, hasDecimals), table.hasParts(element) || table.isList(element));
}

} // namespace lower
