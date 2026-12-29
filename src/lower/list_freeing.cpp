#include "lower/list_freeing.h"

namespace lower {

using program::Type;

// A list without room has no block of its own, as one never given anything, moved away, or only looked at.
void ListFreeing::free(llvm::IRBuilder<>& builder, llvm::Value* value, Type type) {
    if (!frees || !table.holdsList(type)) {
        return;
    }
    if (!table.isList(type)) {
        builder.CreateCall(functionOf(type), {value});
        return;
    }
    freeBlock(builder, value, type, true);
}

void ListFreeing::freeEmptied(llvm::IRBuilder<>& builder, llvm::Value* list, Type type) {
    if (frees) {
        freeBlock(builder, list, type, false);
    }
}

// A list's block if it has room, the lists inside its elements first when `withInside`.
void ListFreeing::freeBlock(llvm::IRBuilder<>& builder, llvm::Value* list, Type type, bool withInside) {
    llvm::Function* function = builder.GetInsertBlock()->getParent();
    llvm::Value* room = builder.CreateExtractValue(list, 2);
    auto* free = llvm::BasicBlock::Create(module.getContext(), "free", function);
    auto* freed = llvm::BasicBlock::Create(module.getContext(), "freed", function);
    builder.CreateCondBr(builder.CreateICmpEQ(room, builder.getInt64(0)), freed, free);
    builder.SetInsertPoint(free);
    if (withInside) {
        freeInside(builder, list, type);
    }
    const std::uint64_t elementBytes = types.bytes(table.shape(type).element);
    runtime.freeBlock(builder, builder.CreateExtractValue(list, 0),
                      builder.CreateNUWMul(room, builder.getInt64(elementBytes)));
    builder.CreateBr(freed);
    builder.SetInsertPoint(freed);
}

void ListFreeing::freeInside(llvm::IRBuilder<>& builder, llvm::Value* list, Type type) {
    if (!frees || !table.holdsList(table.shape(type).element)) {
        return;
    }
    builder.CreateCall(functionOf(type), {builder.CreateExtractValue(list, 0), builder.CreateExtractValue(list, 1)});
}

llvm::Function* ListFreeing::functionOf(Type type) {
    const auto found = functions.find(type);
    if (found != functions.end()) {
        return found->second;
    }
    llvm::Function* function = table.isList(type) ? madeForElements(type) : madeForParts(type);
    functions.emplace(type, function);
    return function;
}

llvm::Value* ListFreeing::lyingAt(llvm::IRBuilder<>& builder, llvm::Value* address, Type type) {
    return types.isLarge(type) ? address : builder.CreateLoad(types.of(type), address);
}

// caracal.freeInside(elements, length): frees what each element lying at `elements` holds.
llvm::Function* ListFreeing::madeForElements(Type list) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    llvm::Type* i64 = llvm::Type::getInt64Ty(context);
    auto* function =
        llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context), {pointer, i64}, false),
                               llvm::Function::InternalLinkage, "caracal.freeInside", module);
    auto* entry = llvm::BasicBlock::Create(context, "entry", function);
    auto* header = llvm::BasicBlock::Create(context, "each", function);
    auto* body = llvm::BasicBlock::Create(context, "body", function);
    auto* end = llvm::BasicBlock::Create(context, "end", function);
    llvm::IRBuilder<> builder(entry);
    builder.CreateBr(header);
    builder.SetInsertPoint(header);
    llvm::PHINode* position = builder.CreatePHI(i64, 2);
    position->addIncoming(builder.getInt64(0), entry);
    builder.CreateCondBr(builder.CreateICmpULT(position, function->getArg(1)), body, end);
    builder.SetInsertPoint(body);
    const Type inner = table.shape(list).element;
    free(builder, lyingAt(builder, builder.CreateInBoundsGEP(types.of(inner), function->getArg(0), position), inner),
         inner);
    position->addIncoming(builder.CreateNUWAdd(position, builder.getInt64(1)), builder.GetInsertBlock());
    builder.CreateBr(header);
    builder.SetInsertPoint(end);
    builder.CreateRetVoid();
    return function;
}

// caracal.freeParts(value): frees what each part of the tuple or struct holds.
llvm::Function* ListFreeing::madeForParts(Type type) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* whole = types.of(type);
    const bool isLarge = types.isLarge(type);
    llvm::Type* given = isLarge ? llvm::PointerType::getUnqual(context) : whole;
    auto* function = llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context), {given}, false),
                                            llvm::Function::InternalLinkage, "caracal.freeParts", module);
    llvm::IRBuilder<> builder(llvm::BasicBlock::Create(context, "entry", function));
    const std::vector<Type>& partTypes = table.shape(type).parts;
    for (std::uint32_t part = 0; part < partTypes.size(); ++part) {
        if (table.holdsList(partTypes[part])) {
            free(builder,
                 isLarge ? lyingAt(builder, types.partAt(builder, type, function->getArg(0), part), partTypes[part])
                         : builder.CreateExtractValue(function->getArg(0), types.field(type, part)),
                 partTypes[part]);
        }
    }
    builder.CreateRetVoid();
    return function;
}

} // namespace lower
