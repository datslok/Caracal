#include "lower/body.h"

#include <llvm/IR/Constants.h>
#include <llvm/IR/Instructions.h>

#include <format>
#include <limits>
#include <stdexcept>

namespace lower {

using program::Op;
using program::Type;

llvm::Type* typeOf(Type type, llvm::LLVMContext& context) {
    switch (type) {
    case Type::nothing:
        return llvm::Type::getVoidTy(context);
    case Type::i64:
        return llvm::Type::getInt64Ty(context);
    case Type::f64:
        return llvm::Type::getDoubleTy(context);
    case Type::boolean:
        return llvm::Type::getInt1Ty(context);
    }
    throw std::logic_error("lowering met a type it doesn't know");
}

BodyLowerer::BodyLowerer(const ProgramParts& parts, program::FunctionId function)
    : parts(parts), function(parts.program.functions[function]), target(parts.functions[function.value]),
      subprogram(parts.debug.describe(*target, this->function,
                                      function == parts.program.script ? "" : parts.names.text(this->function.name))),
      builder(target->getContext()), values(this->function.instructionCount, nullptr) {}

void BodyLowerer::lower() {
    enter(newBlock("entry"));
    locate(function.at);
    // Every slot in the first block, so each is a fixed place in the frame (as windows_calls.cpp explains).
    slots.assign(function.localCount, nullptr);
    for (std::uint32_t index = 0; index < function.localCount; ++index) {
        const program::Local& local = parts.program.locals[program::LocalId{.value = function.firstLocal + index}];
        const std::uint32_t storage = local.storage.value - function.firstLocal;
        if (storage == index) {
            slots[index] = builder.CreateAlloca(typeOf(local.type, target->getContext()));
        }
    }
    for (std::uint32_t index = 0; index < function.localCount; ++index) {
        const program::Local& local = parts.program.locals[program::LocalId{.value = function.firstLocal + index}];
        slots[index] = slots[local.storage.value - function.firstLocal];
    }
    for (std::uint32_t parameter = 0; parameter < function.parameterCount; ++parameter) {
        builder.CreateStore(target->getArg(parameter), slots[parameter]);
    }
    for (std::uint32_t index = 0; index < function.instructionCount; ++index) {
        values[index] = lowerInstruction(
            parts.program.instructions[program::InstructionId{.value = function.firstInstruction + index}]);
    }
    finish();
}

llvm::Value* BodyLowerer::lowerInstruction(const program::Instruction& instruction) {
    switch (instruction.op) {
    case Op::integer:
        return builder.getInt64(parts.program.integers[program::IntegerId{.value = instruction.first}]);
    case Op::decimal:
        return llvm::ConstantFP::get(builder.getDoubleTy(),
                                     parts.program.decimals[program::DecimalId{.value = instruction.first}]);
    case Op::readLocal:
        return builder.CreateLoad(typeOf(instruction.type, target->getContext()), slotOf(instruction.first));
    case Op::writeLocal:
        builder.CreateStore(valueOf(instruction.second), slotOf(instruction.first));
        return nullptr;
    case Op::add:
    case Op::subtract:
    case Op::multiply:
    case Op::divide:
    case Op::floorDivide:
    case Op::remainder:
        return arithmetic(instruction);
    case Op::negate:
        return negate(instruction);
    case Op::equal:
    case Op::notEqual:
    case Op::less:
    case Op::lessEqual:
    case Op::greater:
    case Op::greaterEqual:
        return compare(instruction);
    case Op::logicalNot:
        return builder.CreateNot(valueOf(instruction.first));
    case Op::andStart:
    case Op::orStart:
        startShortCircuit(valueOf(instruction.first), instruction.op == Op::orStart);
        return nullptr;
    case Op::shortCircuitEnd:
        return endShortCircuit(valueOf(instruction.first));
    case Op::call:
        return call(instruction);
    case Op::print:
        if (operandType(instruction) == Type::f64) {
            parts.runtime.printDecimal(builder, valueOf(instruction.first));
        } else {
            parts.runtime.printInteger(builder, valueOf(instruction.first));
        }
        return nullptr;
    case Op::ifStart:
        startIf(valueOf(instruction.first));
        return nullptr;
    case Op::elseStart:
        startElse();
        return nullptr;
    case Op::ifEnd:
        endIf();
        return nullptr;
    case Op::loopStart:
        startLoop();
        return nullptr;
    case Op::exitUnless:
        exitUnless(valueOf(instruction.first));
        return nullptr;
    case Op::forStart:
        startFor(instruction);
        return nullptr;
    case Op::loopEnd:
        endLoop();
        return nullptr;
    case Op::breakLoop:
        builder.CreateBr(loops.back().exit);
        afterJump();
        return nullptr;
    case Op::continueLoop:
        builder.CreateBr(loops.back().next);
        afterJump();
        return nullptr;
    case Op::returnValue:
        if (instruction.type == Type::nothing) {
            builder.CreateRetVoid();
        } else {
            builder.CreateRet(valueOf(instruction.first));
        }
        afterJump();
        return nullptr;
    }
    throw std::logic_error("lowering met an instruction it doesn't know");
}

llvm::Value* BodyLowerer::arithmetic(const program::Instruction& instruction) {
    locate(instruction.at);
    llvm::Value* left = valueOf(instruction.first);
    llvm::Value* right = valueOf(instruction.second);
    if (instruction.op == Op::divide) {
        return divide(instruction, left, right);
    }
    if (instruction.type == Type::i64) {
        return wholeArithmetic(instruction, left, right);
    }
    switch (instruction.op) {
    case Op::add:
        return builder.CreateFAdd(left, right);
    case Op::subtract:
        return builder.CreateFSub(left, right);
    case Op::multiply:
        return builder.CreateFMul(left, right);
    case Op::floorDivide:
        return parts.runtime.floorDivideDecimal(builder, left, right);
    default:
        return parts.runtime.remainderDecimal(builder, left, right);
    }
}

llvm::Value* BodyLowerer::wholeArithmetic(const program::Instruction& instruction, llvm::Value* left,
                                          llvm::Value* right) {
    switch (instruction.op) {
    case Op::add:
        return checked(llvm::Intrinsic::sadd_with_overflow, left, right, "+", instruction.at);
    case Op::subtract:
        return checked(llvm::Intrinsic::ssub_with_overflow, left, right, "-", instruction.at);
    case Op::multiply:
        return checked(llvm::Intrinsic::smul_with_overflow, left, right, "*", instruction.at);
    case Op::floorDivide:
        return floorDivide(left, right, instruction.at);
    default:
        return remainder(left, right, instruction.at);
    }
}

// The result, or a run-time error naming both numbers when it doesn't fit (docs/design/numbers.md).
llvm::Value* BodyLowerer::checked(llvm::Intrinsic::ID operation, llvm::Value* left, llvm::Value* right,
                                  std::string_view operatorText, base::Position at) {
    llvm::Value* both = builder.CreateBinaryIntrinsic(operation, left, right);
    llvm::BasicBlock* fine = startFailure(builder.CreateExtractValue(both, 1));
    parts.runtime.overflow(builder, left, operatorText, right, place(at));
    enter(fine);
    return builder.CreateExtractValue(both, 0);
}

llvm::BasicBlock* BodyLowerer::startFailure(llvm::Value* failed) {
    llvm::BasicBlock* failure = newBlock("failure");
    llvm::BasicBlock* fine = newBlock("fine");
    builder.CreateCondBr(failed, failure, fine);
    enter(failure);
    return fine;
}

void BodyLowerer::failIfZero(llvm::Value* divisor, base::Position at) {
    llvm::BasicBlock* fine = startFailure(builder.CreateICmpEQ(divisor, builder.getInt64(0)));
    parts.runtime.divisionByZero(builder, place(at));
    enter(fine);
}

/*
 * Python's `//`: LLVM's division rounds towards zero, so a quotient whose remainder isn't 0 and has the other sign
 * from the divisor is one too high (CPython's and Julia's way, docs/research/LOWERING.md). LLVM's division is
 * undefined for a zero divisor and for the smallest i64 by -1, so both are checked first.
 */
llvm::Value* BodyLowerer::floorDivide(llvm::Value* left, llvm::Value* right, base::Position at) {
    failIfZero(right, at);
    llvm::Value* smallest = builder.getInt64(std::numeric_limits<std::int64_t>::min());
    llvm::Value* tooLarge =
        builder.CreateAnd(builder.CreateICmpEQ(left, smallest), builder.CreateICmpEQ(right, builder.getInt64(-1)));
    llvm::BasicBlock* fine = startFailure(tooLarge);
    parts.runtime.overflow(builder, left, "//", right, place(at));
    enter(fine);
    llvm::Value* quotient = builder.CreateSDiv(left, right);
    llvm::Value* rest = builder.CreateSRem(left, right);
    llvm::Value* signsDiffer = builder.CreateICmpSLT(builder.CreateXor(rest, right), builder.getInt64(0));
    llvm::Value* adjust = builder.CreateAnd(builder.CreateICmpNE(rest, builder.getInt64(0)), signsDiffer);
    return builder.CreateSub(quotient, builder.CreateZExt(adjust, builder.getInt64Ty()));
}

// Python's `%`, taking the divisor's sign. By -1 the remainder is 0, even for the smallest i64, where LLVM's own
// would be undefined: dividing by 1 instead gives that 0 (the user's choice, docs/design/numbers.md).
llvm::Value* BodyLowerer::remainder(llvm::Value* left, llvm::Value* right, base::Position at) {
    failIfZero(right, at);
    llvm::Value* minusOne = builder.CreateICmpEQ(right, builder.getInt64(-1));
    llvm::Value* rest = builder.CreateSRem(left, builder.CreateSelect(minusOne, builder.getInt64(1), right));
    llvm::Value* signsDiffer = builder.CreateICmpSLT(builder.CreateXor(rest, right), builder.getInt64(0));
    llvm::Value* adjust = builder.CreateAnd(builder.CreateICmpNE(rest, builder.getInt64(0)), signsDiffer);
    return builder.CreateSelect(adjust, builder.CreateAdd(rest, right), rest);
}

// Real division. Whole numbers become decimals, a whole zero divisor stopping the program; a decimal zero gives inf
// or nan, as IEEE says (the user's choice, docs/design/numbers.md).
llvm::Value* BodyLowerer::divide(const program::Instruction& instruction, llvm::Value* left, llvm::Value* right) {
    if (operandType(instruction) == Type::i64) {
        failIfZero(right, instruction.at);
        left = builder.CreateSIToFP(left, builder.getDoubleTy());
        right = builder.CreateSIToFP(right, builder.getDoubleTy());
    }
    return builder.CreateFDiv(left, right);
}

llvm::Value* BodyLowerer::negate(const program::Instruction& instruction) {
    locate(instruction.at);
    llvm::Value* value = valueOf(instruction.first);
    if (instruction.type == Type::f64) {
        return builder.CreateFNeg(value);
    }
    llvm::Value* both = builder.CreateBinaryIntrinsic(llvm::Intrinsic::ssub_with_overflow, builder.getInt64(0), value);
    llvm::BasicBlock* fine = startFailure(builder.CreateExtractValue(both, 1));
    parts.runtime.negationOverflow(builder, value, place(instruction.at));
    enter(fine);
    return builder.CreateExtractValue(both, 0);
}

// Decimals compare as C, Rust and Python do: `nan` is unequal to everything, itself included, and every other
// comparison with it is false (docs/research/LOWERING.md).
llvm::Value* BodyLowerer::compare(const program::Instruction& instruction) {
    llvm::Value* left = valueOf(instruction.first);
    llvm::Value* right = valueOf(instruction.second);
    const bool decimal = operandType(instruction) == Type::f64;
    using Predicate = llvm::CmpInst::Predicate;
    Predicate predicate = Predicate::BAD_ICMP_PREDICATE;
    switch (instruction.op) {
    case Op::equal:
        predicate = decimal ? Predicate::FCMP_OEQ : Predicate::ICMP_EQ;
        break;
    case Op::notEqual:
        predicate = decimal ? Predicate::FCMP_UNE : Predicate::ICMP_NE;
        break;
    case Op::less:
        predicate = decimal ? Predicate::FCMP_OLT : Predicate::ICMP_SLT;
        break;
    case Op::lessEqual:
        predicate = decimal ? Predicate::FCMP_OLE : Predicate::ICMP_SLE;
        break;
    case Op::greater:
        predicate = decimal ? Predicate::FCMP_OGT : Predicate::ICMP_SGT;
        break;
    default:
        predicate = decimal ? Predicate::FCMP_OGE : Predicate::ICMP_SGE;
        break;
    }
    return decimal ? builder.CreateFCmp(predicate, left, right) : builder.CreateICmp(predicate, left, right);
}

llvm::Value* BodyLowerer::call(const program::Instruction& instruction) {
    locate(instruction.at);
    const program::Function& called = parts.program.functions[program::FunctionId{.value = instruction.first}];
    std::vector<llvm::Value*> arguments;
    for (std::uint32_t index = 0; index < called.parameterCount; ++index) {
        arguments.push_back(valueOf(parts.program.arguments[instruction.second + index].value));
    }
    llvm::Value* result = builder.CreateCall(parts.functions[instruction.first], arguments);
    return called.returnType == Type::nothing ? nullptr : result;
}

void BodyLowerer::startIf(llvm::Value* condition) {
    llvm::BasicBlock* then = newBlock("then");
    ifs.push_back({.otherwise = newBlock("else"), .merge = newBlock("endIf")});
    builder.CreateCondBr(condition, then, ifs.back().otherwise);
    enter(then);
}

void BodyLowerer::startElse() {
    builder.CreateBr(ifs.back().merge);
    ifs.back().elseStarted = true;
    enter(ifs.back().otherwise);
}

void BodyLowerer::endIf() {
    const OpenIf open = ifs.back();
    ifs.pop_back();
    builder.CreateBr(open.merge);
    if (!open.elseStarted) {
        enter(open.otherwise);
        builder.CreateBr(open.merge);
    }
    enter(open.merge);
}

void BodyLowerer::startLoop() {
    llvm::BasicBlock* header = newBlock("loop");
    builder.CreateBr(header);
    enter(header);
    loops.push_back({.next = header, .exit = newBlock("endLoop"), .header = header});
}

void BodyLowerer::exitUnless(llvm::Value* condition) {
    llvm::BasicBlock* body = newBlock("body");
    builder.CreateCondBr(condition, body, loops.back().exit);
    enter(body);
}

/*
 * `for i in a .. b`: the end is worked out once, before the loop. Each round tests before it steps, and `..` leaves
 * after the round where i is b, so i never steps past the largest i64 (Julia's way, docs/research/LOWERING.md).
 */
void BodyLowerer::startFor(const program::Instruction& instruction) {
    llvm::Value* variable = slotOf(instruction.first);
    builder.CreateStore(valueOf(instruction.second), variable);
    llvm::Value* end = valueOf(instruction.third);
    llvm::BasicBlock* header = newBlock("for");
    builder.CreateBr(header);
    enter(header);
    llvm::Value* current = builder.CreateLoad(builder.getInt64Ty(), variable);
    llvm::Value* inside =
        instruction.inclusive ? builder.CreateICmpSLE(current, end) : builder.CreateICmpSLT(current, end);
    llvm::BasicBlock* body = newBlock("body");
    loops.push_back({.next = newBlock("step"),
                     .exit = newBlock("endFor"),
                     .header = header,
                     .isFor = true,
                     .inclusive = instruction.inclusive,
                     .forVariable = variable,
                     .end = end});
    builder.CreateCondBr(inside, body, loops.back().exit);
    enter(body);
}

void BodyLowerer::endLoop() {
    const OpenLoop open = loops.back();
    loops.pop_back();
    builder.CreateBr(open.next);
    if (open.isFor) {
        enter(open.next);
        llvm::Value* current = builder.CreateLoad(builder.getInt64Ty(), open.forVariable);
        if (open.inclusive) {
            llvm::BasicBlock* step = newBlock("stepOn");
            builder.CreateCondBr(builder.CreateICmpEQ(current, open.end), open.exit, step);
            enter(step);
        }
        // Below the end, so one more fits.
        builder.CreateStore(builder.CreateNSWAdd(current, builder.getInt64(1)), open.forVariable);
        builder.CreateBr(open.header);
    }
    enter(open.exit);
}

void BodyLowerer::startShortCircuit(llvm::Value* left, bool isOr) {
    llvm::BasicBlock* right = newBlock(isOr ? "orRight" : "andRight");
    shortCircuits.push_back({.decided = builder.GetInsertBlock(), .end = newBlock("endLogic"), .isOr = isOr});
    if (isOr) {
        builder.CreateCondBr(left, shortCircuits.back().end, right);
    } else {
        builder.CreateCondBr(left, right, shortCircuits.back().end);
    }
    enter(right);
}

// The result: what the left side decided alone (true for `or`, false for `and`), or else the right side.
llvm::Value* BodyLowerer::endShortCircuit(llvm::Value* right) {
    const OpenShortCircuit open = shortCircuits.back();
    shortCircuits.pop_back();
    llvm::BasicBlock* rightEnd = builder.GetInsertBlock();
    builder.CreateBr(open.end);
    enter(open.end);
    llvm::PHINode* result = builder.CreatePHI(builder.getInt1Ty(), 2);
    result->addIncoming(open.isOr ? builder.getTrue() : builder.getFalse(), open.decided);
    result->addIncoming(right, rightEnd);
    return result;
}

void BodyLowerer::afterJump() {
    enter(newBlock("unreachable"));
}

// The end of the body: a function giving nothing returns; one giving a value has returned on every path (the
// checker's `missing-return`), so the end can't be reached.
void BodyLowerer::finish() {
    if (function.returnType == Type::nothing) {
        builder.CreateRetVoid();
    } else {
        builder.CreateUnreachable();
    }
}

llvm::BasicBlock* BodyLowerer::newBlock(const char* name) {
    return llvm::BasicBlock::Create(target->getContext(), name);
}

void BodyLowerer::enter(llvm::BasicBlock* block) {
    block->insertInto(target);
    builder.SetInsertPoint(block);
}

llvm::Value* BodyLowerer::valueOf(std::uint32_t instruction) const {
    return values[instruction - function.firstInstruction];
}

llvm::Value* BodyLowerer::slotOf(std::uint32_t local) const {
    return slots[local - function.firstLocal];
}

// The type of an instruction's first operand, which comparisons and division share with their second.
Type BodyLowerer::operandType(const program::Instruction& instruction) const {
    return parts.program.instructions[program::InstructionId{.value = instruction.first}].type;
}

std::string BodyLowerer::place(base::Position at) const {
    const source::Location location = parts.files.locate(at);
    return std::format(" --> {}:{}:{}\n", parts.files.name(location.file), location.line, location.column);
}

// Only calls and arithmetic carry a position; the code between keeps the last one, which no stack line points at.
void BodyLowerer::locate(base::Position at) {
    builder.SetCurrentDebugLocation(parts.debug.at(at, subprogram));
}

} // namespace lower
