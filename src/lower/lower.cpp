#include "lower/lower.h"

#include "lower/windows_calls.h"

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>

#include <span>

namespace lower {

namespace {

// An i64 needs at most 19 digits, a minus sign and the line's end.
constexpr std::uint64_t printBufferBytes = 24;

/*
 * print for an i64, as LLVM code: digits written from the buffer's end backwards, the remainder by 10 each time,
 * then a minus sign if negative, then one write. The magnitude is divided unsigned, so the most negative i64,
 * whose negation doesn't fit, still prints.
 */
llvm::Function* definePrintInteger(llvm::Module& module, WindowsCalls& windows) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* i64 = llvm::Type::getInt64Ty(context);
    llvm::Type* i8 = llvm::Type::getInt8Ty(context);
    auto* function = llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context), {i64}, false),
                                            llvm::Function::InternalLinkage, "caracal.printInteger", module);
    llvm::Value* number = function->getArg(0);
    auto* entry = llvm::BasicBlock::Create(context, "entry", function);
    auto* digits = llvm::BasicBlock::Create(context, "digits", function);
    auto* afterDigits = llvm::BasicBlock::Create(context, "afterDigits", function);
    auto* sign = llvm::BasicBlock::Create(context, "sign", function);
    auto* write = llvm::BasicBlock::Create(context, "write", function);
    llvm::IRBuilder<> builder(entry);

    llvm::Type* bufferType = llvm::ArrayType::get(i8, printBufferBytes);
    llvm::Value* buffer = builder.CreateAlloca(bufferType);
    auto byteAt = [&](llvm::Value* index) { return builder.CreateGEP(i8, buffer, index); };
    llvm::Value* isNegative = builder.CreateICmpSLT(number, builder.getInt64(0));
    llvm::Value* magnitude = builder.CreateSelect(isNegative, builder.CreateNeg(number), number);
    llvm::Value* end = builder.getInt64(printBufferBytes - 1);
    builder.CreateStore(builder.getInt8('\n'), byteAt(end));
    builder.CreateBr(digits);

    builder.SetInsertPoint(digits);
    llvm::PHINode* position = builder.CreatePHI(i64, 2);
    llvm::PHINode* rest = builder.CreatePHI(i64, 2);
    llvm::Value* digitPosition = builder.CreateSub(position, builder.getInt64(1));
    llvm::Value* digit = builder.CreateTrunc(builder.CreateURem(rest, builder.getInt64(10)), i8);
    builder.CreateStore(builder.CreateAdd(digit, builder.getInt8('0')), byteAt(digitPosition));
    llvm::Value* nextRest = builder.CreateUDiv(rest, builder.getInt64(10));
    builder.CreateCondBr(builder.CreateICmpEQ(nextRest, builder.getInt64(0)), afterDigits, digits);
    position->addIncoming(end, entry);
    position->addIncoming(digitPosition, digits);
    rest->addIncoming(magnitude, entry);
    rest->addIncoming(nextRest, digits);

    builder.SetInsertPoint(afterDigits);
    builder.CreateCondBr(isNegative, sign, write);

    builder.SetInsertPoint(sign);
    llvm::Value* signPosition = builder.CreateSub(digitPosition, builder.getInt64(1));
    builder.CreateStore(builder.getInt8('-'), byteAt(signPosition));
    builder.CreateBr(write);

    builder.SetInsertPoint(write);
    llvm::PHINode* start = builder.CreatePHI(i64, 2);
    start->addIncoming(digitPosition, afterDigits);
    start->addIncoming(signPosition, sign);
    llvm::Value* length = builder.CreateTrunc(builder.CreateSub(builder.getInt64(printBufferBytes), start),
                                              llvm::Type::getInt32Ty(context));
    windows.writeOutput(builder, byteAt(start), length);
    builder.CreateRetVoid();
    return function;
}

} // namespace

namespace {

const program::Function& scriptOf(const program::Program& program) {
    return program.functions[program.script];
}

// The script's instructions, in order.
auto scriptInstructions(const program::Program& program) {
    const program::Function& script = scriptOf(program);
    return std::span(program.instructions.begin() + script.firstInstruction, script.instructionCount);
}

} // namespace

bool canLower(const program::Program& program) {
    for (const program::Instruction& instruction : scriptInstructions(program)) {
        const bool wholeNumber = instruction.op == program::Op::integer;
        const bool printOfOne = instruction.op == program::Op::print &&
                                program.instructions[program::InstructionId{.value = instruction.first}].op ==
                                    program::Op::integer;
        if (!wholeNumber && !printOfOne) {
            return false;
        }
    }
    return true;
}

LoweredProgram lowerProgram(const program::Program& program, llvm::LLVMContext& context) {
    LoweredProgram lowered = {.module = std::make_unique<llvm::Module>("program", context), .imports = {}};
    llvm::Module& module = *lowered.module;
    WindowsCalls windows(module, lowered.imports);

    auto* start = llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context), false),
                                         llvm::Function::ExternalLinkage, entryName, module);
    llvm::IRBuilder<> builder(llvm::BasicBlock::Create(context, "entry", start));
    llvm::Function* printInteger = nullptr;
    for (const program::Instruction& instruction : scriptInstructions(program)) {
        if (instruction.op != program::Op::print) {
            continue;
        }
        if (!printInteger) {
            printInteger = definePrintInteger(module, windows);
        }
        const program::Instruction& argument = program.instructions[program::InstructionId{.value = instruction.first}];
        const std::int64_t value = program.integers[program::IntegerId{.value = argument.first}];
        builder.CreateCall(printInteger, {builder.getInt64(value)});
    }
    windows.exitProcess(builder, builder.getInt32(0));
    return lowered;
}

} // namespace lower
