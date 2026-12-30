#include "lower/body.h"

#include "runtime/allocator.h"
#include "runtime/lists.h"
#include "runtime/runtime.h"

#include <llvm/IR/Constants.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/MDBuilder.h>
#include <llvm/Transforms/Utils/Local.h>

#include <algorithm>
#include <format>
#include <limits>
#include <stdexcept>

namespace lower {

using program::isDecimal;
using program::isUnsigned;
using program::isWhole;
using program::Op;
using program::Type;

namespace {

// How the call stack names a function: a copy by its parameters as a definition writes them, `half(x: i64)`, so the
// copies of one name are told apart (docs/design/errors.md).
std::string stackName(const ProgramParts& parts, const program::Function& function) {
    if (!function.written.empty()) {
        return function.written;
    }
    if (!function.symbol.empty()) {
        const auto side = [&](std::uint32_t parameter) {
            const program::Local& local = function.locals[program::LocalId{.value = parameter}];
            return std::format("({}: {})", parts.names.text(local.name),
                               parts.program.types.name(local.type, parts.names));
        };
        return function.parameterCount == 1 ? std::format("{}{}", function.symbol, side(0))
                                            : std::format("{} {} {}", side(0), function.symbol, side(1));
    }
    std::string name = function.structName ? std::string(parts.names.text(*function.structName)) + "." : "";
    name += parts.names.text(function.name);
    if (!function.namedByTypes) {
        return name;
    }
    name += "(";
    for (std::uint32_t parameter = 0; parameter < function.parameterCount; ++parameter) {
        const program::Local& local = function.locals[program::LocalId{.value = parameter}];
        const std::string type = parts.program.types.name(local.type, parts.names);
        name += std::format("{}{}: {}", parameter == 0 ? "" : ", ", parts.names.text(local.name), type);
    }
    return name + ")";
}

// The looks picked by an `if` of which the instruction asks which side ran.
std::vector<std::uint32_t> looksAsked(const program::Program& program, const program::Instruction& instruction) {
    if (instruction.op == Op::isPicked) {
        return {instruction.first};
    }
    std::vector<std::uint32_t> looks;
    if (instruction.op == Op::checkNameKept && program.nameChecks[instruction.first].isNeeded) {
        for (const program::SideRan& ran : program.nameChecks[instruction.first].sides) {
            looks.push_back(ran.picked);
        }
    }
    return looks;
}

} // namespace

BodyLowerer::BodyLowerer(const ProgramParts& parts, program::FunctionId function)
    : parts(parts), function(parts.program.functions[function]), target(parts.functions[function.value]),
      subprogram(this->function.fillsDefaults
                     ? nullptr
                     : parts.debug.describe(*target, this->function,
                                            function == parts.program.script ? "" : stackName(parts, this->function))),
      builder(target->getContext()), values(this->function.instructions.size(), nullptr),
      largeValues(findLargeValues(parts.program, this->function, parts.types)),
      lastUses(parts.options.freeLists ? program::findLastUses(parts.program, this->function) : program::LastUses()),
      firstParameter(parts.types.takesResultPlace(parts.program, this->function) ? 1 : 0) {
    // A large value with no name lies in the frame until its lists are freed, which may be after its own last use: a
    // list read from it outlives that.
    for (const std::vector<program::LastUse>& uses : {lastUses.after, lastUses.whenSkipped}) {
        for (const program::LastUse& last : uses) {
            if (!last.owner.local && !largeValues.lastUse.empty()) {
                std::uint32_t& until = largeValues.lastUse[last.owner.made.value];
                until = std::max(until, last.at.value);
            }
        }
    }
}

void BodyLowerer::lower() {
    enter(newBlock("entry"));
    locate(function.at);
    // Every slot in the first block, so each is a fixed place in the frame (as windows_calls.cpp explains).
    slots.assign(function.locals.size(), nullptr);
    for (std::uint32_t index = 0; index < function.locals.size(); ++index) {
        const program::Local& local = function.locals[program::LocalId{.value = index}];
        if (givenByAddress(index)) {
            // The caller's own value: changed where it lies if `mut`, else only looked at.
            slots[index] = target->getArg(firstParameter + index);
        } else if (local.isLook) {
            // Its element's place, from its lookAtElement or forStart on.
            continue;
        } else if (local.storage.value == index) {
            slots[index] = builder.CreateAlloca(parts.types.inMemory(local.type));
        }
    }
    for (std::uint32_t index = 0; index < function.locals.size(); ++index) {
        slots[index] = slots[function.locals[program::LocalId{.value = index}].storage.value];
    }
    pickedSlots.assign(function.locals.size(), nullptr);
    for (std::uint32_t index = 0; index < function.locals.size(); ++index) {
        if (const std::optional<program::LocalId> picked = function.locals[program::LocalId{.value = index}].pickedAs;
            picked && !pickedSlots[picked->value]) {
            pickedSlots[picked->value] = builder.CreateAlloca(builder.getPtrTy());
        }
    }
    for (const program::Instruction& instruction : function.instructions) {
        for (const std::uint32_t picked : looksAsked(parts.program, instruction)) {
            if (!pickedBranches.contains(picked)) {
                pickedBranches.emplace(picked, builder.CreateAlloca(builder.getInt32Ty()));
            }
        }
    }
    for (std::uint32_t index = 0; index < function.instructions.size(); ++index) {
        if (callGivesPlace(index)) {
            namelessSlots.emplace(index, builder.CreateAlloca(parts.types.inMemory(typeOfValue(index))));
        }
    }
    for (std::uint32_t index = 0; index < function.instructions.size(); ++index) {
        const program::Instruction& call = function.instructions[program::InstructionId{.value = index}];
        if (call.op == Op::call && calledBy(call).toldHolders) {
            toldPlaces.emplace(index, builder.CreateAlloca(parts.types.told(calledBy(call))));
        }
    }
    for (const program::LastUse& empty : lastUses.empty) {
        const std::uint32_t made = empty.owner.made.value;
        if (!empty.owner.local && !namelessSlots.contains(made)) {
            namelessSlots.emplace(made, builder.CreateAlloca(parts.types.inMemory(typeOfValue(made))));
        }
    }
    for (std::uint32_t parameter = 0; parameter < function.parameterCount; ++parameter) {
        if (!givenByAddress(parameter)) {
            const Type type = function.locals[program::LocalId{.value = parameter}].type;
            store(target->getArg(firstParameter + parameter), type, slots[parameter]);
        }
    }
    for (current = 0; current < function.instructions.size(); ++current) {
        values[current] = lowerInstruction(function.instructions[program::InstructionId{.value = current}]);
        keepNameless();
        leaveEmpty();
        // A return has freed its own, before the function left.
        if (function.instructions[program::InstructionId{.value = current}].op != Op::returnValue) {
            freeLists(lastUses.after, current);
        }
        endPlaces();
    }
    finish();
    if (!pickedBranches.empty()) {
        keepForAfterBranches();
    }
}

// Checks run after an `if` (Op::isPicked, Op::checkNameKept) use again what its branch worked out, a place in a list or
// a position: each such value is kept in the frame, as the code after the `if` is also reached without it.
void BodyLowerer::keepForAfterBranches() {
    const llvm::DominatorTree reaches(*target);
    std::vector<llvm::Instruction*> kept;
    for (llvm::Instruction& value : llvm::instructions(*target)) {
        if (std::ranges::any_of(value.uses(), [&](const llvm::Use& use) { return !reaches.dominates(&value, use); })) {
            kept.push_back(&value);
        }
    }
    for (llvm::Instruction* value : kept) {
        llvm::DemoteRegToStack(*value);
    }
}

bool BodyLowerer::givenByAddress(std::uint32_t local) const {
    return local < function.parameterCount && parts.types.isByAddress(parts.program, function, local);
}

// A place in the frame for the large value the current instruction makes, the frame's again after its last use.
llvm::Value* BodyLowerer::newPlace(Type type) {
    llvm::BasicBlock& entry = target->getEntryBlock();
    llvm::IRBuilder<> atEntry(&entry, entry.begin());
    llvm::Value* made = atEntry.CreateAlloca(parts.types.of(type));
    builder.CreateLifetimeStart(made);
    openPlaces[largeValues.lastUse[current]].push_back(made);
    return made;
}

void BodyLowerer::endPlaces() {
    const auto ending = openPlaces.find(current);
    if (ending == openPlaces.end()) {
        return;
    }
    // A return has ended them all.
    if (function.instructions[program::InstructionId{.value = current}].op != Op::returnValue) {
        for (llvm::Value* place : ending->second) {
            builder.CreateLifetimeEnd(place);
        }
    }
    openPlaces.erase(ending);
}

// A bool is an i1 in registers and a byte in memory (Types::inMemory).
llvm::Value* BodyLowerer::toMemory(llvm::Value* value, Type type) {
    return type == Type::boolean ? builder.CreateZExt(value, builder.getInt8Ty()) : value;
}

// Only 0 and 1 are ever stored, which the truncation tells LLVM.
llvm::Value* BodyLowerer::fromMemory(llvm::Value* value, Type type) {
    return type == Type::boolean ? builder.CreateTrunc(value, builder.getInt1Ty(), "", true) : value;
}

llvm::Value* BodyLowerer::load(Type type, llvm::Value* address) {
    llvm::LoadInst* loaded = builder.CreateLoad(parts.types.inMemory(type), address);
    loaded->setAAMetadata(parts.types.promise(type));
    return fromMemory(loaded, type);
}

// One of the three numbers of the list lying at `list` (Types::made).
llvm::Value* BodyLowerer::loadListPart(Type listType, llvm::Value* list, unsigned part) {
    llvm::Type* whole = parts.types.of(listType);
    llvm::LoadInst* loaded =
        builder.CreateLoad(whole->getStructElementType(part), builder.CreateStructGEP(whole, list, part));
    loaded->setAAMetadata(parts.types.promise(listType));
    return loaded;
}

void BodyLowerer::storeListPart(llvm::Value* value, Type listType, llvm::Value* list, unsigned part) {
    builder.CreateStore(value, builder.CreateStructGEP(parts.types.of(listType), list, part))
        ->setAAMetadata(parts.types.promise(listType));
}

// An interval's or a range's true or false, stored among its fields.
llvm::Value* BodyLowerer::flagOf(llvm::Value* whole, unsigned index) {
    return fromMemory(builder.CreateExtractValue(whole, index), Type::boolean);
}

// A large value is the address it is copied from, in one go.
void BodyLowerer::store(llvm::Value* value, Type type, llvm::Value* address) {
    if (!parts.types.isLarge(type)) {
        builder.CreateStore(toMemory(value, type), address)->setAAMetadata(parts.types.promise(type));
        return;
    }
    const llvm::Align alignment = target->getDataLayout().getABITypeAlign(parts.types.of(type));
    builder.CreateMemCpy(address, alignment, value, alignment, parts.types.bytes(type), false,
                         parts.types.promise(type));
}

// A large value stays where it lies, unless that changes before the value's last use.
llvm::Value* BodyLowerer::read(Type type, llvm::Value* address) {
    if (!parts.types.isLarge(type)) {
        return load(type, address);
    }
    if (!largeValues.needsCopy[current]) {
        return address;
    }
    llvm::Value* copy = newPlace(type);
    store(address, type, copy);
    return copy;
}

// Part `part` of a tuple's or struct's value: a large part of a large value is an address inside it.
llvm::Value* BodyLowerer::partOf(llvm::Value* whole, Type type, std::uint32_t part) {
    const Type partType = parts.program.types.shape(type).parts[part];
    if (!parts.types.isLarge(type)) {
        return fromMemory(builder.CreateExtractValue(whole, parts.types.field(type, part)), partType);
    }
    llvm::Value* address = parts.types.partAt(builder, type, whole, part);
    return parts.types.isLarge(partType) ? address : load(partType, address);
}

llvm::Value* BodyLowerer::lowerInstruction(const program::Instruction& instruction) {
    switch (instruction.op) {
    case Op::integer:
        return llvm::ConstantInt::get(parts.types.of(instruction.type),
                                      parts.program.integers[program::IntegerId{.value = instruction.first}], true);
    case Op::decimal:
        return llvm::ConstantFP::get(parts.types.of(instruction.type),
                                     parts.program.decimals[program::DecimalId{.value = instruction.first}]);
    case Op::readLocal:
        return read(instruction.type, slotOf(instruction.first));
    case Op::writeLocal:
        // A variable's old list is freed after its own last use (last_uses.h); the caller's or one inside another
        // value, here.
        if (function.locals[program::LocalId{.value = instruction.first}].holdsAnothers()) {
            storeKept(instruction.second, slotOf(instruction.first));
        } else {
            store(valueOf(instruction.second), typeOfValue(instruction.second), slotOf(instruction.first));
            pick(instruction.first);
        }
        return nullptr;
    case Op::readPlace:
        return read(instruction.type, placeOf(instruction.first, instruction.second));
    case Op::writePlace:
        storeKept(instruction.second, placeOf(instruction.first, instruction.third));
        return nullptr;
    case Op::addressOf:
        return placeOf(instruction.first, instruction.second);
    case Op::add:
    case Op::subtract:
    case Op::multiply:
    case Op::divide:
    case Op::floorDivide:
    case Op::remainder:
        return arithmetic(instruction);
    case Op::power:
        return power(instruction);
    case Op::convert:
        return convert(instruction);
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
    case Op::choiceStart:
        startChoice(valueOf(instruction.first));
        return nullptr;
    case Op::choiceElse:
        startSecondValue();
        return nullptr;
    case Op::choiceFirst:
        goOnWithFirstValue();
        return nullptr;
    case Op::choiceEnd:
        return endChoice(valueOf(instruction.first), valueOf(instruction.second));
    case Op::call:
        return call(instruction);
    case Op::print:
        print(valueOf(instruction.first), operandType(instruction), printedAs(instruction));
        return nullptr;
    case Op::printOption:
        return printOption(instruction);
    case Op::maths:
        return maths(instruction);
    case Op::windowFunction:
        return windowFunction(instruction);
    case Op::makeTuple:
        return makeTuple(instruction);
    case Op::makeList:
        return makeList(instruction);
    case Op::copyList:
        return copyList(instruction);
    case Op::takeLocal:
        return taken(instruction.type, slotOf(instruction.first));
    case Op::takePlace:
        return taken(instruction.type, placeOf(instruction.first, instruction.second));
    case Op::giveLook:
        return builder.CreateInsertValue(valueOf(instruction.first), builder.getInt64(0), 2);
    case Op::handOver:
        return handOver(instruction);
    case Op::listLength:
        return builder.CreateExtractValue(valueOf(instruction.first), 1);
    case Op::sameNumbers:
    case Op::lessNumbers:
    case Op::lessEqualNumbers:
        return compareNumbers(instruction);
    case Op::checkLengthsMatch:
        checkLengthsMatch(instruction);
        return nullptr;
    case Op::checkRowsMatch:
        checkRowsMatch(instruction);
        return nullptr;
    case Op::listElement:
        return read(instruction.type, elementAddress(instruction.first, instruction.second, instruction.at));
    case Op::listWindow:
        return listWindow(instruction);
    case Op::writeWindow:
        writeWindow(instruction);
        return nullptr;
    case Op::fillWindow:
        fillWindow(instruction);
        return nullptr;
    case Op::setListElement:
        storeKept(instruction.third, elementAddress(instruction.first, instruction.second, instruction.at));
        return nullptr;
    case Op::lookAtElement:
        slots[instruction.first] = elementAddress(instruction.second, instruction.third, instruction.at);
        pick(instruction.first);
        return nullptr;
    case Op::lookAtResult:
        slots[instruction.first] = givenPlaces.at(instruction.second);
        resultOf.emplace(instruction.first, instruction.second);
        pick(instruction.first);
        return nullptr;
    case Op::tellInput:
        tellInput(instruction);
        return nullptr;
    case Op::tellHolder:
        tellHolder(instruction);
        return nullptr;
    case Op::tellAsCall:
        tellAsCall(instruction);
        return nullptr;
    case Op::lookAtHolder:
        return lookAtHolder(instruction);
    case Op::liesInInput:
        return liesInInput(instruction);
    case Op::lookAtPart:
        slots[instruction.first] = placeOf(instruction.second, instruction.third);
        pick(instruction.first);
        return nullptr;
    case Op::isPicked:
        return sideRan({.picked = instruction.first, .side = instruction.second});
    case Op::appendToList:
        appendToList(instruction);
        return nullptr;
    case Op::removeFromList:
        return removeFromList(instruction);
    case Op::liftFromList:
        return liftFromList(instruction);
    case Op::moveElementDown:
        moveElementDown(instruction);
        return nullptr;
    case Op::cutList:
        return cutList(instruction);
    case Op::reserveList:
        reserveList(instruction);
        return nullptr;
    case Op::clearList:
        clearList(instruction);
        return nullptr;
    case Op::shrinkList:
        parts.runtime.shrinkList(builder, slotOf(instruction.first), listNote(instruction));
        return nullptr;
    case Op::tuplePart:
        return partOf(valueOf(instruction.first), typeOfValue(instruction.first), instruction.second);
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
    case Op::makeInterval:
        return makeInterval(instruction);
    case Op::intervalEnd:
        return builder.CreateExtractValue(valueOf(instruction.first), instruction.second);
    case Op::inInterval:
        return inInterval(instruction);
    case Op::makeRange:
        return makeRange(instruction);
    case Op::checkHolds: {
        llvm::BasicBlock* fine = startFailure(builder.CreateNot(valueOf(instruction.first)));
        parts.runtime.checkFailed(builder, parts.program.checkTexts[instruction.second], place(instruction.at));
        enter(fine);
        return nullptr;
    }
    case Op::checkApart:
        checkApart(instruction);
        return nullptr;
    case Op::checkWindowsApart:
        checkWindowsApart(instruction);
        return nullptr;
    case Op::checkNameKept:
        checkNameKept(instruction);
        return nullptr;
    case Op::tradePlaces:
        tradePlaces(parts.program.trades[instruction.first]);
        return nullptr;
    case Op::tradeWindows:
        tradeWindows(instruction);
        return nullptr;
    case Op::inRange:
        return inRange(instruction);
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
            freeLists(lastUses.after, current);
            builder.CreateRetVoid();
        } else if (program::givesPlace(parts.program, function)) {
            llvm::Value* place = placeToReturn(instruction.first);
            freeLists(lastUses.after, current);
            builder.CreateRet(place);
        } else if (parts.types.isLarge(function.returnType)) {
            store(valueToReturn(instruction.first), function.returnType, target->getArg(0));
            freeLists(lastUses.after, current);
            builder.CreateRetVoid();
        } else {
            llvm::Value* value = valueToReturn(instruction.first);
            freeLists(lastUses.after, current);
            builder.CreateRet(value);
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
    if (isWhole(instruction.type)) {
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
    const Type type = instruction.type;
    const bool isSigned = !isUnsigned(type);
    switch (instruction.op) {
    case Op::add:
        if (instruction.wraps) {
            return builder.CreateAdd(left, right);
        }
        return checked(isSigned ? llvm::Intrinsic::sadd_with_overflow : llvm::Intrinsic::uadd_with_overflow, left,
                       right, type, "+", instruction.at);
    case Op::subtract:
        if (instruction.wraps) {
            return builder.CreateSub(left, right);
        }
        return checked(isSigned ? llvm::Intrinsic::ssub_with_overflow : llvm::Intrinsic::usub_with_overflow, left,
                       right, type, "-", instruction.at);
    case Op::multiply:
        if (instruction.wraps) {
            return builder.CreateMul(left, right);
        }
        return checked(isSigned ? llvm::Intrinsic::smul_with_overflow : llvm::Intrinsic::umul_with_overflow, left,
                       right, type, "*", instruction.at);
    case Op::floorDivide:
        if (isSigned) {
            return instruction.wraps ? wrappedFloorDivide(left, right, instruction.at)
                                     : floorDivide(left, right, type, instruction.at);
        }
        failIfZero(right, instruction.at);
        return builder.CreateUDiv(left, right);
    default:
        if (isSigned) {
            return remainder(left, right, instruction.at);
        }
        failIfZero(right, instruction.at);
        return builder.CreateURem(left, right);
    }
}

// The result, or a run-time error naming both numbers and the type when it doesn't fit (docs/design/numbers.md).
llvm::Value* BodyLowerer::checked(llvm::Intrinsic::ID operation, llvm::Value* left, llvm::Value* right, Type type,
                                  std::string_view operatorText, base::Position at) {
    llvm::Value* both = builder.CreateBinaryIntrinsic(operation, left, right);
    llvm::BasicBlock* fine = startFailure(builder.CreateExtractValue(both, 1));
    parts.runtime.overflow(builder, widened(left, type), operatorText, widened(right, type), type, place(at));
    enter(fine);
    return builder.CreateExtractValue(both, 0);
}

// A whole number as an i64 for the runtime's printing: signed types keep their sign, unsigned ones their bits.
llvm::Value* BodyLowerer::widened(llvm::Value* value, Type type) {
    return isUnsigned(type) ? builder.CreateZExt(value, builder.getInt64Ty())
                            : builder.CreateSExt(value, builder.getInt64Ty());
}

// Two places of one type meet only where they begin, and that comparison LLVM drops where the positions differ, as in a
// loop over pairs; else one may lie anywhere in the other.
void BodyLowerer::checkApart(const program::Instruction& instruction) {
    llvm::Value* left = valueOf(instruction.first);
    llvm::Value* right = valueOf(instruction.second);
    const Type leftType = typeOfValue(instruction.first);
    const Type rightType = typeOfValue(instruction.second);
    const auto startsBeforeEnd = [&](llvm::Value* start, llvm::Value* other, Type type) {
        llvm::Value* end = builder.CreateConstInBoundsGEP1_64(builder.getInt8Ty(), other, parts.types.bytes(type));
        return builder.CreateICmpULT(start, end);
    };
    llvm::Value* meet = leftType == rightType ? builder.CreateICmpEQ(left, right)
                                              : builder.CreateAnd(startsBeforeEnd(left, right, rightType),
                                                                  startsBeforeEnd(right, left, leftType));
    stopWhere(meet, parts.program.apartChecks[instruction.third], instruction.at);
}

void BodyLowerer::stopWhere(llvm::Value* meet, const program::ApartCheck& check, base::Position at) {
    llvm::BasicBlock* fine = startFailure(meet);
    if (check.position) {
        llvm::Value* position = widened(valueOf(check.position->value), typeOfValue(check.position->value));
        parts.runtime.sameElement(builder, check.before, position, check.after, place(at));
    } else {
        parts.runtime.samePlace(builder, check.before, place(at));
    }
    enter(fine);
}

// Whether the look an `if` picked lies where this side put it.
llvm::Value* BodyLowerer::sideRan(const program::SideRan& ran) {
    return builder.CreateICmpEQ(builder.CreateLoad(builder.getInt32Ty(), pickedBranches.at(ran.picked)),
                                builder.getInt32(ran.side));
}

// The positions an element or a window lies at in its list, in 64 bits: a window's ends lie in it, checked as it was
// made.
BodyLowerer::PositionSpan BodyLowerer::spanOf(const program::ElementsAt& at) {
    llvm::Value* first = builder.getInt64(0);
    llvm::Value* count = builder.getInt64(1);
    for (const program::InstructionId window : at.windows) {
        const PositionSpan ends = windowSpan(window.value);
        first = builder.CreateAdd(first, builder.CreateTrunc(ends.first, builder.getInt64Ty()));
        count = countIn(ends);
    }
    // Checked against its own window already, as the element was read.
    if (at.position) {
        first = builder.CreateAdd(first, widened(valueOf(at.position->value), typeOfValue(at.position->value)));
        count = builder.getInt64(1);
    }
    return {.first = first, .past = builder.CreateAdd(first, count)};
}

// The name's positions lie inside their lists, so one equal to them is no negative number read as a large one.
llvm::Value* BodyLowerer::sharePosition(const program::ElementsAt& one, const program::ElementsAt& other) {
    const PositionSpan left = spanOf(one);
    const PositionSpan right = spanOf(other);
    if (one.windows.empty() && other.windows.empty()) {
        return builder.CreateICmpEQ(left.first, right.first);
    }
    return builder.CreateICmpSLT(builder.CreateBinaryIntrinsic(llvm::Intrinsic::smax, left.first, right.first),
                                 builder.CreateBinaryIntrinsic(llvm::Intrinsic::smin, left.past, right.past));
}

void BodyLowerer::checkNameKept(const program::Instruction& instruction) {
    const program::NameCheck& check = parts.program.nameChecks[instruction.first];
    if (!check.isNeeded) {
        return;
    }
    llvm::Value* meet = builder.getTrue();
    for (const auto& [named, changed] : check.positions) {
        meet = builder.CreateAnd(meet, sharePosition(named, changed));
    }
    // A position worked out on a side that didn't run is no value at all, so it counts only where the side ran.
    for (const program::SideRan& side : check.sides) {
        meet = builder.CreateLogicalAnd(sideRan(side), meet);
    }
    if (!check.given) {
        stopWhere(meet, check.said, instruction.at);
        return;
    }
    // Only then is there a place to look at.
    llvm::BasicBlock* mayMeet = newBlock("mayMeet");
    llvm::BasicBlock* kept = newBlock("kept");
    builder.CreateCondBr(meet, mayMeet, kept);
    enter(mayMeet);
    stopWhere(liesThere(*check.given, instruction.at), check.said, instruction.at);
    builder.CreateBr(kept);
    enter(kept);
}

// A list given back is three numbers, so it is the one with its elements and its length: a window of it may begin where
// it does, and an empty one, which may lie anywhere, has nothing to change.
llvm::Value* BodyLowerer::liesThere(const program::GivenLiesAt& given, base::Position at) {
    Type type = function.locals[given.variable].type;
    llvm::Value* place = slotOf(given.variable.value);
    for (const program::PlaceStep& step : given.steps) {
        const program::BuiltType& shape = parts.program.types.shape(type);
        if (!step.elements) {
            place = parts.types.partAt(builder, type, place, step.part);
            type = shape.parts[step.part];
            continue;
        }
        llvm::Value* list = load(type, place);
        for (const program::InstructionId window : step.elements->windows) {
            list = windowOf(list, type, windowSpan(window.value));
        }
        // An element's parts lie in it, so the look lies in one of the window's if anywhere between its ends.
        if (!step.elements->position) {
            const Block window = blockIn(list, type, {});
            llvm::Value* looked = slotOf(given.look.value);
            return builder.CreateAnd(builder.CreateICmpUGE(looked, window.first),
                                     builder.CreateICmpULT(looked, window.second));
        }
        place = elementIn(list, type, step.elements->position->value, at);
        type = shape.element;
    }
    const program::Local& look = function.locals[given.look];
    if (look.isLook) {
        return builder.CreateICmpEQ(slotOf(given.look.value), place);
    }
    llvm::Value* named = load(look.type, slotOf(given.look.value));
    llvm::Value* changed = load(type, place);
    if (given.elements) {
        const auto& [ofNamed, ofChanged] = *given.elements;
        return shareElements(blockIn(named, look.type, ofNamed), blockIn(changed, type, ofChanged));
    }
    llvm::Value* length = builder.CreateExtractValue(named, 1);
    llvm::Value* sameStart =
        builder.CreateICmpEQ(builder.CreateExtractValue(named, 0), builder.CreateExtractValue(changed, 0));
    llvm::Value* sameLength = builder.CreateICmpEQ(length, builder.CreateExtractValue(changed, 1));
    return builder.CreateAnd(builder.CreateAnd(sameStart, sameLength), builder.CreateIsNotNull(length));
}

// A list's block is its elements; a place beside one, an element or a part of one, is the block it fills.
void BodyLowerer::checkWindowsApart(const program::Instruction& instruction) {
    const Block one = blockOf(instruction.first);
    const Block other = blockOf(instruction.second);
    llvm::BasicBlock* fine = startFailure(shareElements(one, other));
    parts.runtime.samePlace(builder, parts.program.apartChecks[instruction.third].before, place(instruction.at));
    enter(fine);
}

BodyLowerer::Block BodyLowerer::blockOf(std::uint32_t list) {
    const Type type = typeOfValue(list);
    llvm::Value* value = valueOf(list);
    if (function.instructions[program::InstructionId{.value = list}].op == Op::addressOf) {
        return {value, builder.CreateConstInBoundsGEP1_64(parts.types.inMemory(type), value, 1)};
    }
    return blockIn(value, type, {});
}

// These elements of a list, all of them where neither a window nor a position is named. A position outside the list,
// which the change itself tells of, gives a place outside it, so not `inbounds`.
BodyLowerer::Block BodyLowerer::blockIn(llvm::Value* list, Type type, const program::ElementsAt& at) {
    llvm::Type* element = parts.types.inMemory(parts.program.types.shape(type).element);
    llvm::Value* start = builder.CreateExtractValue(list, 0);
    const PositionSpan span = at.windows.empty() && !at.position
                                  ? PositionSpan{builder.getInt64(0), builder.CreateExtractValue(list, 1)}
                                  : spanOf(at);
    return {builder.CreateGEP(element, start, span.first), builder.CreateGEP(element, start, span.past)};
}

// Two blocks meet if each starts before the other ends; an empty block, its start its end, meets none.
llvm::Value* BodyLowerer::shareElements(const Block& one, const Block& other) {
    llvm::Value* bothHoldSome = builder.CreateAnd(builder.CreateICmpULT(one.first, one.second),
                                                  builder.CreateICmpULT(other.first, other.second));
    llvm::Value* crossing = builder.CreateAnd(builder.CreateICmpULT(one.first, other.second),
                                              builder.CreateICmpULT(other.first, one.second));
    return builder.CreateAnd(bothHoldSome, crossing);
}

// Two places of different types are never one.
void BodyLowerer::tradePlaces(const program::Trade& trade) {
    std::vector<llvm::Value*> places;
    std::vector<Type> types;
    for (const program::InstructionId place : trade.places) {
        places.push_back(valueOf(place.value));
        types.push_back(typeOfValue(place.value));
    }
    stopWhereTradeMeets(trade, [&](std::uint32_t one, std::uint32_t other) -> llvm::Value* {
        return types[one] == types[other] ? builder.CreateICmpEQ(places[one], places[other]) : builder.getFalse();
    });
    exchange(places, types, trade.takes);
}

// Every place is read before any is written, so places found to be one end as numbers would: the last written stays.
void BodyLowerer::exchange(const std::vector<llvm::Value*>& places, const std::vector<Type>& types,
                           const std::vector<std::uint32_t>& takes) {
    std::vector<llvm::Value*> taken;
    for (const std::uint32_t from : takes) {
        if (!parts.types.isLarge(types[from])) {
            taken.push_back(load(types[from], places[from]));
            continue;
        }
        // The first is written before any other changes, so it needs no copy.
        if (taken.empty()) {
            taken.push_back(places[from]);
            continue;
        }
        taken.push_back(newPlace(types[from]));
        store(places[from], types[from], taken.back());
    }
    for (std::size_t index = 0; index < taken.size(); ++index) {
        store(taken[index], types[index], places[index]);
    }
}

// Costs a few comparisons, and only where the positions are known while running (Trade::stops).
void BodyLowerer::stopWhereTradeMeets(const program::Trade& trade, ArePlacesOne areOne) {
    const auto staysWritten = [&](std::uint32_t index) {
        llvm::Value* stays = builder.getTrue();
        for (std::uint32_t later = index + 1; later < trade.places.size(); ++later) {
            stays = builder.CreateAnd(stays, builder.CreateNot(areOne(index, later)));
        }
        return stays;
    };
    for (const program::Trade::Stop& stop : trade.stops) {
        llvm::Value* bothStay = builder.CreateAnd(staysWritten(stop.first), staysWritten(stop.second));
        llvm::Value* wantedTwice = areOne(trade.takes[stop.first], trade.takes[stop.second]);
        llvm::BasicBlock* fine = startFailure(builder.CreateAnd(wantedTwice, bothStay));
        parts.runtime.samePlace(builder, stop.said, place(stop.at));
        enter(fine);
    }
}

namespace {

// The trades a line holds, each a circle of places, every one taking from the next.
std::vector<std::vector<std::uint32_t>> circlesOf(const std::vector<std::uint32_t>& takes) {
    std::vector<std::vector<std::uint32_t>> circles;
    std::vector<bool> met(takes.size(), false);
    for (std::uint32_t start = 0; start < takes.size(); ++start) {
        if (met[start]) {
            continue;
        }
        std::vector<std::uint32_t>& circle = circles.emplace_back();
        for (std::uint32_t at = start; !met[at]; at = takes[at]) {
            met[at] = true;
            circle.push_back(at);
        }
    }
    return circles;
}

} // namespace

/*
 * Equal lengths and no partial overlap, both checked first, let one loop trade the windows position by position. Two
 * trades on a line may differ in length: they share the loop as far as the shortest goes, since only windows equally
 * long can be one, and each then goes on alone.
 */
void BodyLowerer::tradeWindows(const program::Instruction& instruction) {
    const program::Trade& trade = parts.program.trades[instruction.first];
    const auto lengthOf = [&](std::uint32_t window) {
        return builder.CreateExtractValue(valueOf(trade.places[window].value), 1);
    };
    const std::vector<std::vector<std::uint32_t>> circles = circlesOf(trade.takes);
    for (const std::vector<std::uint32_t>& circle : circles) {
        for (const std::uint32_t window : circle) {
            // The last is as long as the rest are.
            if (window == circle.back()) {
                continue;
            }
            llvm::Value* length = lengthOf(window);
            llvm::Value* given = lengthOf(trade.takes[window]);
            llvm::BasicBlock* fine = startFailure(builder.CreateICmpNE(length, given));
            parts.runtime.windowLengthMismatch(builder, length, given, place(instruction.at));
            enter(fine);
        }
    }
    const auto areOne = [&](std::uint32_t one, std::uint32_t other) -> llvm::Value* {
        if (typeOfValue(trade.places[one].value) != typeOfValue(trade.places[other].value)) {
            return builder.getFalse();
        }
        const Block first = blockOf(trade.places[one].value);
        const Block second = blockOf(trade.places[other].value);
        llvm::Value* sameEnds = builder.CreateAnd(builder.CreateICmpEQ(first.first, second.first),
                                                  builder.CreateICmpEQ(first.second, second.second));
        return builder.CreateAnd(sameEnds, builder.CreateICmpNE(first.first, first.second));
    };
    for (const program::Trade::Stop& pair : trade.overlaps) {
        llvm::Value* sharing =
            shareElements(blockOf(trade.places[pair.first].value), blockOf(trade.places[pair.second].value));
        llvm::BasicBlock* fine =
            startFailure(builder.CreateAnd(sharing, builder.CreateNot(areOne(pair.first, pair.second))));
        parts.runtime.samePlace(builder, pair.said, place(pair.at));
        enter(fine);
    }
    stopWhereTradeMeets(trade, areOne);
    if (circles.size() == 1) {
        tradeElements(trade, circles.front(), builder.getInt64(0), lengthOf(circles.front().front()));
        return;
    }
    std::vector<std::uint32_t> all;
    llvm::Value* shortest = lengthOf(circles.front().front());
    for (const std::vector<std::uint32_t>& circle : circles) {
        all.append_range(circle);
        shortest = builder.CreateBinaryIntrinsic(llvm::Intrinsic::umin, shortest, lengthOf(circle.front()));
    }
    tradeElements(trade, all, builder.getInt64(0), shortest);
    for (const std::vector<std::uint32_t>& circle : circles) {
        tradeElements(trade, circle, shortest, lengthOf(circle.front()));
    }
}

// The elements of these windows from one position up to the length, each position traded as places are.
void BodyLowerer::tradeElements(const program::Trade& trade, const std::vector<std::uint32_t>& windows,
                                llvm::Value* from, llvm::Value* length) {
    // In the line's order, so the last written stays.
    std::vector<std::uint32_t> ordered = windows;
    std::ranges::sort(ordered);
    std::vector<llvm::Value*> starts;
    std::vector<Type> types;
    std::vector<std::uint32_t> takes;
    for (const std::uint32_t window : ordered) {
        const std::uint32_t value = trade.places[window].value;
        starts.push_back(builder.CreateExtractValue(valueOf(value), 0));
        types.push_back(parts.program.types.shape(typeOfValue(value)).element);
        takes.push_back(static_cast<std::uint32_t>(std::ranges::find(ordered, trade.takes[window]) - ordered.begin()));
    }
    llvm::BasicBlock* before = builder.GetInsertBlock();
    llvm::BasicBlock* loop = newBlock("trade");
    llvm::BasicBlock* traded = newBlock("traded");
    builder.CreateCondBr(builder.CreateICmpEQ(from, length), traded, loop);
    enter(loop);
    llvm::PHINode* position = builder.CreatePHI(builder.getInt64Ty(), 2);
    position->addIncoming(from, before);
    std::vector<llvm::Value*> places;
    for (std::size_t index = 0; index < starts.size(); ++index) {
        places.push_back(builder.CreateInBoundsGEP(parts.types.inMemory(types[index]), starts[index], position));
    }
    exchange(places, types, takes);
    llvm::Value* next = builder.CreateNUWAdd(position, builder.getInt64(1));
    position->addIncoming(next, builder.GetInsertBlock());
    builder.CreateCondBr(builder.CreateICmpEQ(next, length), traded, loop);
    enter(traded);
}

llvm::BasicBlock* BodyLowerer::startFailure(llvm::Value* failed) {
    llvm::BasicBlock* failure = newBlock("failure");
    llvm::BasicBlock* fine = newBlock("fine");
    builder.CreateCondBr(failed, failure, fine);
    enter(failure);
    return fine;
}

void BodyLowerer::failIfZero(llvm::Value* divisor, base::Position at) {
    llvm::BasicBlock* fine = startFailure(builder.CreateICmpEQ(divisor, llvm::ConstantInt::get(divisor->getType(), 0)));
    parts.runtime.divisionByZero(builder, place(at));
    enter(fine);
}

/*
 * Python's `//`: LLVM's division rounds towards zero, so a quotient whose remainder isn't 0 and has the other sign
 * from the divisor is one too high (CPython's and Julia's way, docs/research/LOWERING.md). LLVM's division is
 * undefined for a zero divisor and for the type's smallest by -1, so both are checked first.
 */
llvm::Value* BodyLowerer::floorDivide(llvm::Value* left, llvm::Value* right, Type type, base::Position at) {
    failIfZero(right, at);
    llvm::Type* wholeType = left->getType();
    llvm::Value* minusOne = llvm::ConstantInt::getSigned(wholeType, -1);
    llvm::Value* smallest = llvm::ConstantInt::getSigned(wholeType, program::smallestOf(type));
    llvm::Value* tooLarge =
        builder.CreateAnd(builder.CreateICmpEQ(left, smallest), builder.CreateICmpEQ(right, minusOne));
    llvm::BasicBlock* fine = startFailure(tooLarge);
    parts.runtime.overflow(builder, widened(left, type), "//", widened(right, type), type, place(at));
    enter(fine);
    return roundedDown(left, right);
}

// Inside `wrap`, by -1 is negating, which goes round; dividing by 1 instead keeps LLVM's division defined there.
llvm::Value* BodyLowerer::wrappedFloorDivide(llvm::Value* left, llvm::Value* right, base::Position at) {
    failIfZero(right, at);
    llvm::Type* wholeType = left->getType();
    llvm::Value* byMinusOne = builder.CreateICmpEQ(right, llvm::ConstantInt::getSigned(wholeType, -1));
    llvm::Value* divisor = builder.CreateSelect(byMinusOne, llvm::ConstantInt::get(wholeType, 1), right);
    return builder.CreateSelect(byMinusOne, builder.CreateNeg(left), roundedDown(left, divisor));
}

// The signed quotient rounded down, its divisor neither 0 nor, for the type's smallest, -1.
llvm::Value* BodyLowerer::roundedDown(llvm::Value* left, llvm::Value* right) {
    llvm::Type* wholeType = left->getType();
    llvm::Value* zero = llvm::ConstantInt::get(wholeType, 0);
    llvm::Value* quotient = builder.CreateSDiv(left, right);
    llvm::Value* rest = builder.CreateSRem(left, right);
    llvm::Value* signsDiffer = builder.CreateICmpSLT(builder.CreateXor(rest, right), zero);
    llvm::Value* adjust = builder.CreateAnd(builder.CreateICmpNE(rest, zero), signsDiffer);
    return builder.CreateSub(quotient, builder.CreateZExt(adjust, wholeType));
}

// Python's `%`, taking the divisor's sign. By -1 the remainder is 0, even for the type's smallest, where LLVM's own
// would be undefined: dividing by 1 instead gives that 0 (the user's choice, docs/design/numbers.md).
llvm::Value* BodyLowerer::remainder(llvm::Value* left, llvm::Value* right, base::Position at) {
    failIfZero(right, at);
    llvm::Type* wholeType = left->getType();
    llvm::Value* zero = llvm::ConstantInt::get(wholeType, 0);
    llvm::Value* minusOne = builder.CreateICmpEQ(right, llvm::ConstantInt::getSigned(wholeType, -1));
    llvm::Value* rest =
        builder.CreateSRem(left, builder.CreateSelect(minusOne, llvm::ConstantInt::get(wholeType, 1), right));
    llvm::Value* signsDiffer = builder.CreateICmpSLT(builder.CreateXor(rest, right), zero);
    llvm::Value* adjust = builder.CreateAnd(builder.CreateICmpNE(rest, zero), signsDiffer);
    return builder.CreateSelect(adjust, builder.CreateAdd(rest, right), rest);
}

// Real division. Whole numbers become decimals, a whole zero divisor stopping the program; a decimal zero gives inf
// or nan, as IEEE says (the user's choice, docs/design/numbers.md).
llvm::Value* BodyLowerer::divide(const program::Instruction& instruction, llvm::Value* left, llvm::Value* right) {
    const Type type = operandType(instruction);
    if (isUnsigned(type)) {
        failIfZero(right, instruction.at);
        left = builder.CreateUIToFP(left, builder.getDoubleTy());
        right = builder.CreateUIToFP(right, builder.getDoubleTy());
    } else if (isWhole(type)) {
        failIfZero(right, instruction.at);
        left = builder.CreateSIToFP(left, builder.getDoubleTy());
        right = builder.CreateSIToFP(right, builder.getDoubleTy());
    }
    return builder.CreateFDiv(left, right);
}

// A whole number to a whole power (docs/design/powers.md): a negative exponent stops the program first, as its power
// isn't whole; then the runtime's squaring, stopping it too if the power doesn't fit the base's type.
llvm::Value* BodyLowerer::power(const program::Instruction& instruction) {
    if (isDecimal(instruction.type)) {
        return decimalPower(instruction);
    }
    locate(instruction.at);
    const Type type = instruction.type;
    const Type exponentType = typeOfValue(instruction.second);
    llvm::Value* number = widened(valueOf(instruction.first), type);
    llvm::Value* exponent = widened(valueOf(instruction.second), exponentType);
    if (!isUnsigned(exponentType)) {
        llvm::BasicBlock* fine = startFailure(builder.CreateICmpSLT(exponent, builder.getInt64(0)));
        parts.runtime.negativePower(builder, number, exponent, type, place(instruction.at));
        enter(fine);
    }
    if (instruction.wraps) {
        return builder.CreateTrunc(parts.runtime.wrappedPower(builder, number, exponent), parts.types.of(type));
    }
    const auto [result, fits] = parts.runtime.wholePower(builder, number, exponent, type);
    llvm::BasicBlock* fine = startFailure(builder.CreateNot(fits));
    parts.runtime.powerOverflow(builder, number, exponent, !isUnsigned(exponentType), type, place(instruction.at));
    enter(fine);
    return builder.CreateTrunc(result, parts.types.of(type));
}

// A decimal power (docs/design/powers.md), never failing: an exact shortcut, or the runtime's correctly rounded
// power, a whole exponent widened to 64 bits by its own sign.
llvm::Value* BodyLowerer::decimalPower(const program::Instruction& instruction) {
    const Type exponentType = typeOfValue(instruction.second);
    llvm::Value* number = valueOf(instruction.first);
    llvm::Value* exponent = valueOf(instruction.second);
    if (llvm::Value* shortcut = exactShortcut(number, exponent, isUnsigned(exponentType))) {
        return shortcut;
    }
    if (isDecimal(exponentType)) {
        return parts.runtime.decimalPower(builder, number, exponent);
    }
    return parts.runtime.wholeExponentPower(builder, number, widened(exponent, exponentType), isUnsigned(exponentType));
}

namespace {

// Whether an exponent written in the code is exactly this value, as a decimal or a whole number of either sign.
bool isExactly(llvm::Value* exponent, bool unsignedExponent, double value) {
    if (auto* decimal = llvm::dyn_cast<llvm::ConstantFP>(exponent)) {
        return decimal->isExactlyValue(value);
    }
    auto* whole = llvm::dyn_cast<llvm::ConstantInt>(exponent);
    if (!whole) {
        return false;
    }
    if (unsignedExponent) {
        return value >= 0 && static_cast<double>(whole->getZExtValue()) == value;
    }
    return static_cast<double>(whole->getSExtValue()) == value;
}

} // namespace

// Each rounds once, as IEEE does, so equals the correctly rounded power (docs/research/POWERS.md section 2). The
// square root is guarded as LLVM guards it: pow(-0, 0.5) is +0 and pow(-inf, 0.5) is +inf, where sqrt gives -0 and
// nan.
llvm::Value* BodyLowerer::exactShortcut(llvm::Value* number, llvm::Value* exponent, bool unsignedExponent) {
    llvm::Type* type = number->getType();
    if (isExactly(exponent, unsignedExponent, 2)) {
        return builder.CreateFMul(number, number);
    }
    if (isExactly(exponent, unsignedExponent, -1)) {
        return builder.CreateFDiv(llvm::ConstantFP::get(type, 1.0), number);
    }
    if (isExactly(exponent, unsignedExponent, 0)) {
        return llvm::ConstantFP::get(type, 1.0);
    }
    if (isExactly(exponent, unsignedExponent, 1)) {
        return number;
    }
    if (!isExactly(exponent, unsignedExponent, 0.5)) {
        return nullptr;
    }
    llvm::Value* root = builder.CreateUnaryIntrinsic(llvm::Intrinsic::fabs,
                                                     builder.CreateUnaryIntrinsic(llvm::Intrinsic::sqrt, number));
    llvm::Value* isNegativeInfinity = builder.CreateFCmpOEQ(number, llvm::ConstantFP::getInfinity(type, true));
    return builder.CreateSelect(isNegativeInfinity, llvm::ConstantFP::getInfinity(type), root);
}

llvm::Value* BodyLowerer::negate(const program::Instruction& instruction) {
    locate(instruction.at);
    llvm::Value* value = valueOf(instruction.first);
    if (isDecimal(instruction.type)) {
        return builder.CreateFNeg(value);
    }
    if (instruction.wraps) {
        return builder.CreateNeg(value);
    }
    llvm::Value* both = builder.CreateBinaryIntrinsic(llvm::Intrinsic::ssub_with_overflow,
                                                      llvm::ConstantInt::get(value->getType(), 0), value);
    llvm::BasicBlock* fine = startFailure(builder.CreateExtractValue(both, 1));
    parts.runtime.negationOverflow(builder, widened(value, instruction.type), instruction.type, place(instruction.at));
    enter(fine);
    return builder.CreateExtractValue(both, 0);
}

// `->` (docs/design/numbers.md): between whole types the value kept or the program stopped; to a decimal, the nearest.
llvm::Value* BodyLowerer::convert(const program::Instruction& instruction) {
    locate(instruction.at);
    llvm::Value* value = valueOf(instruction.first);
    const Type from = operandType(instruction);
    llvm::Type* toType = parts.types.of(instruction.type);
    if (isDecimal(from)) {
        return builder.CreateFPCast(value, toType);
    }
    if (isDecimal(instruction.type)) {
        return isUnsigned(from) ? builder.CreateUIToFP(value, toType) : builder.CreateSIToFP(value, toType);
    }
    if (instruction.wraps) {
        return builder.CreateIntCast(value, toType, !isUnsigned(from));
    }
    return convertWhole(value, from, instruction.type, instruction.at);
}

/*
 * The value doesn't fit when converting back changes it, or when the same bits read with the other sign turn
 * negative: one rarely taken jump, as a sum's check. A type holding every value of the other needs none.
 */
llvm::Value* BodyLowerer::convertWhole(llvm::Value* value, Type from, Type to, base::Position at) {
    llvm::Value* result = builder.CreateIntCast(value, parts.types.of(to), !isUnsigned(from));
    const bool holdsAll =
        program::smallestOf(to) <= program::smallestOf(from) && program::largestOf(to) >= program::largestOf(from);
    if (holdsAll) {
        return result;
    }
    llvm::Value* back = builder.CreateIntCast(result, value->getType(), !isUnsigned(to));
    llvm::Value* changed = builder.CreateICmpNE(back, value);
    if (isUnsigned(from) != isUnsigned(to)) {
        llvm::Value* signedSide = isUnsigned(from) ? result : value;
        llvm::Value* negative = builder.CreateICmpSLT(signedSide, llvm::ConstantInt::get(signedSide->getType(), 0));
        changed = builder.CreateOr(changed, negative);
    }
    llvm::BasicBlock* fine = startFailure(changed);
    parts.runtime.conversionOverflow(builder, widened(value, from), !isUnsigned(from), to, place(at));
    enter(fine);
    return result;
}

// Decimals compare as C, Rust and Python do: `nan` is unequal to everything, itself included, and every other
// comparison with it is false (docs/research/LOWERING.md).
llvm::Value* BodyLowerer::compare(const program::Instruction& instruction) {
    return compareValues(instruction.op, valueOf(instruction.first), valueOf(instruction.second),
                         operandType(instruction), typeOfValue(instruction.second));
}

// Two numbers of any types by their true values (docs/design/comparisons.md).
llvm::Value* BodyLowerer::compareValues(Op comparison, llvm::Value* left, llvm::Value* right, Type leftType,
                                        Type rightType) {
    if (isDecimal(leftType) != isDecimal(rightType)) {
        return wholeAgainstDecimal(comparison, left, right, leftType, rightType);
    }
    const bool decimal = isDecimal(leftType);
    bool isSigned = !isUnsigned(leftType);
    if (decimal && leftType != rightType) {
        // An f32 against an f64: every f32 is exactly an f64, so widening keeps the true value.
        left = builder.CreateFPExt(left, builder.getDoubleTy());
        right = builder.CreateFPExt(right, builder.getDoubleTy());
    } else if (leftType != rightType) {
        const Widened widened = widenedToHoldBoth(left, right, leftType, rightType);
        left = widened.left;
        right = widened.right;
        isSigned = widened.isSigned;
    }
    const llvm::CmpInst::Predicate predicate = predicateOf(comparison, decimal, isSigned);
    return decimal ? builder.CreateFCmp(predicate, left, right) : builder.CreateICmp(predicate, left, right);
}

// `x in r`: past the start and before the end, strictly where an end is left out; both tests made and one chosen.
llvm::Value* BodyLowerer::inInterval(const program::Instruction& instruction) {
    llvm::Value* number = valueOf(instruction.first);
    const Type numberType = typeOfValue(instruction.first);
    llvm::Value* interval = valueOf(instruction.second);
    const Type element = parts.program.types.shape(typeOfValue(instruction.second)).element;
    llvm::Value* start = builder.CreateExtractValue(interval, 0);
    llvm::Value* end = builder.CreateExtractValue(interval, 1);
    llvm::Value* afterStart =
        builder.CreateSelect(flagOf(interval, 2), compareValues(Op::less, start, number, element, numberType),
                             compareValues(Op::lessEqual, start, number, element, numberType));
    llvm::Value* beforeEnd =
        builder.CreateSelect(flagOf(interval, 3), compareValues(Op::less, number, end, numberType, element),
                             compareValues(Op::lessEqual, number, end, numberType, element));
    return builder.CreateAnd(afterStart, beforeEnd);
}

/*
 * `x in r`, a range: between its first and last points by true value, then a whole number of steps from the first.
 * Inside them, x's true value fits the element's type, so it is converted exactly; a decimal must be whole too.
 */
llvm::Value* BodyLowerer::inRange(const program::Instruction& instruction) {
    llvm::Value* number = valueOf(instruction.first);
    const Type numberType = typeOfValue(instruction.first);
    llvm::Value* range = valueOf(instruction.second);
    const Type element = parts.program.types.shape(typeOfValue(instruction.second)).element;
    llvm::Value* first = builder.CreateExtractValue(range, 0);
    llvm::Value* last = builder.CreateExtractValue(range, 1);
    llvm::Value* down = flagOf(range, 3);
    llvm::Value* low = builder.CreateSelect(down, last, first);
    llvm::Value* high = builder.CreateSelect(down, first, last);
    llvm::Value* inside =
        builder.CreateAnd(builder.CreateNot(flagOf(range, 4)),
                          builder.CreateAnd(compareValues(Op::lessEqual, low, number, element, numberType),
                                            compareValues(Op::lessEqual, number, high, numberType, element)));
    llvm::Type* elementType = first->getType();
    llvm::Value* whole = builder.getTrue();
    llvm::Value* converted = nullptr;
    if (isDecimal(numberType)) {
        converted = builder.CreateFreeze(isUnsigned(element) ? builder.CreateFPToUI(number, elementType)
                                                             : builder.CreateFPToSI(number, elementType));
        llvm::Value* back = isUnsigned(element) ? builder.CreateUIToFP(converted, number->getType())
                                                : builder.CreateSIToFP(converted, number->getType());
        whole = builder.CreateFCmpOEQ(back, number);
    } else {
        converted = builder.CreateIntCast(number, elementType, !isUnsigned(numberType));
    }
    llvm::Value* offset = builder.CreateZExt(
        builder.CreateSelect(down, builder.CreateSub(first, converted), builder.CreateSub(converted, first)),
        builder.getInt64Ty());
    // A one-point range's size may not fit its type; x is then the first point, its offset 0.
    llvm::Value* size = builder.CreateZExt(builder.CreateExtractValue(range, 2), builder.getInt64Ty());
    llvm::Value* divisor =
        builder.CreateSelect(builder.CreateICmpEQ(size, builder.getInt64(0)), builder.getInt64(1), size);
    llvm::Value* onPoint = builder.CreateICmpEQ(builder.CreateURem(offset, divisor), builder.getInt64(0));
    return builder.CreateSelect(inside, builder.CreateAnd(whole, onPoint), builder.getFalse());
}

llvm::CmpInst::Predicate BodyLowerer::predicateOf(Op comparison, bool decimal, bool isSigned) {
    using Predicate = llvm::CmpInst::Predicate;
    Predicate predicate = Predicate::BAD_ICMP_PREDICATE;
    switch (comparison) {
    case Op::equal:
        predicate = decimal ? Predicate::FCMP_OEQ : Predicate::ICMP_EQ;
        break;
    case Op::notEqual:
        predicate = decimal ? Predicate::FCMP_UNE : Predicate::ICMP_NE;
        break;
    case Op::less:
        predicate = decimal ? Predicate::FCMP_OLT : (isSigned ? Predicate::ICMP_SLT : Predicate::ICMP_ULT);
        break;
    case Op::lessEqual:
        predicate = decimal ? Predicate::FCMP_OLE : (isSigned ? Predicate::ICMP_SLE : Predicate::ICMP_ULE);
        break;
    case Op::greater:
        predicate = decimal ? Predicate::FCMP_OGT : (isSigned ? Predicate::ICMP_SGT : Predicate::ICMP_UGT);
        break;
    default:
        predicate = decimal ? Predicate::FCMP_OGE : (isSigned ? Predicate::ICMP_SGE : Predicate::ICMP_UGE);
        break;
    }
    return predicate;
}

/*
 * A whole number against a decimal by their true values (docs/design/comparisons.md). Up to 32 bits the whole number is
 * exact as an f64, as is an f32, so they compare as decimals; 64 bits take the runtime's exact check, whose answer
 * (less, equal, greater or unordered for nan) one test turns into true or false.
 */
llvm::Value* BodyLowerer::wholeAgainstDecimal(Op comparison, llvm::Value* left, llvm::Value* right, Type leftType,
                                              Type rightType) {
    const bool wholeLeft = isWhole(leftType);
    const Op wholeFirst = wholeLeft ? comparison : program::mirrored(comparison);
    llvm::Value* whole = wholeLeft ? left : right;
    const Type wholeType = wholeLeft ? leftType : rightType;
    llvm::Value* decimal = builder.CreateFPExt(wholeLeft ? right : left, builder.getDoubleTy());
    if (program::bitsOf(wholeType) <= 32) {
        llvm::Value* converted = isUnsigned(wholeType) ? builder.CreateUIToFP(whole, builder.getDoubleTy())
                                                       : builder.CreateSIToFP(whole, builder.getDoubleTy());
        return builder.CreateFCmp(predicateOf(wholeFirst, true, true), converted, decimal);
    }
    llvm::Value* order = parts.runtime.compareWholeDecimal(builder, whole, decimal, isUnsigned(wholeType));
    using Predicate = llvm::CmpInst::Predicate;
    switch (wholeFirst) {
    case Op::equal:
        return builder.CreateICmpEQ(order, builder.getInt32(runtime::orderEqual));
    case Op::notEqual:
        return builder.CreateICmpNE(order, builder.getInt32(runtime::orderEqual));
    case Op::less:
        return builder.CreateICmpEQ(order, builder.getInt32(runtime::orderLess));
    case Op::lessEqual:
        // Less or equal: the two orders at or below equal's.
        return builder.CreateICmp(Predicate::ICMP_SLE, order, builder.getInt32(runtime::orderEqual));
    case Op::greater:
        return builder.CreateICmpEQ(order, builder.getInt32(runtime::orderGreater));
    default:
        // Equal or greater, neither less nor unordered.
        return builder.CreateAnd(builder.CreateICmpNE(order, builder.getInt32(runtime::orderLess)),
                                 builder.CreateICmpNE(order, builder.getInt32(runtime::orderUnordered)));
    }
}

/*
 * Two whole numbers of different types, widened exactly to one type holding every value of both, so they compare by
 * their true values (docs/design/comparisons.md): the wider of two signed or two unsigned types; for mixed signs, the
 * signed one if it is wider, or else a signed type twice the unsigned one's size (i128 for a u64), which LLVM
 * compares in two instructions, as Swift's check of the signed side's sign would (docs/research/COMPARISONS.md).
 */
BodyLowerer::Widened BodyLowerer::widenedToHoldBoth(llvm::Value* left, llvm::Value* right, Type leftType,
                                                    Type rightType) {
    const bool leftSigned = !isUnsigned(leftType);
    const bool rightSigned = !isUnsigned(rightType);
    unsigned bits = std::max(program::bitsOf(leftType), program::bitsOf(rightType));
    if (leftSigned != rightSigned) {
        const unsigned signedBits = program::bitsOf(leftSigned ? leftType : rightType);
        const unsigned unsignedBits = program::bitsOf(leftSigned ? rightType : leftType);
        bits = signedBits > unsignedBits ? signedBits : 2 * unsignedBits;
    }
    llvm::Type* shared = builder.getIntNTy(bits);
    return {.left = builder.CreateIntCast(left, shared, leftSigned),
            .right = builder.CreateIntCast(right, shared, rightSigned),
            .isSigned = leftSigned || rightSigned};
}

llvm::Value* BodyLowerer::call(const program::Instruction& instruction) {
    locate(instruction.at);
    const program::Function& called = calledBy(instruction);
    const bool givesPlace = program::givesPlace(parts.program, called);
    std::vector<llvm::Value*> arguments;
    // Always a fresh place, never the variable the result goes to, which an argument may still be looking at.
    llvm::Value* place = givesPlace                               ? namelessSlots.at(current)
                         : parts.types.isLarge(called.returnType) ? newPlace(called.returnType)
                                                                  : nullptr;
    if (place != nullptr) {
        arguments.push_back(place);
    }
    if (givesPlace) {
        // It stays empty if an argument is given back, so freeing it does nothing then.
        emptyLists(place, called.returnType);
    }
    for (std::uint32_t index = 0; index < called.parameterCount; ++index) {
        const std::uint32_t argument = parts.program.arguments[instruction.second + index].value;
        const bool isPlace = givesPlace && std::ranges::contains(called.looksInto, index);
        arguments.push_back(isPlace ? lyingWhere(argument) : valueOf(argument));
    }
    if (called.toldHolders) {
        arguments.push_back(placeForTold(called));
    }
    // Never merged with another call (one in each branch of an `if`), which would lose its line in the call stack.
    llvm::CallInst* result = builder.CreateCall(parts.functions[instruction.first], arguments);
    result->addFnAttr(llvm::Attribute::NoMerge);
    if (givesPlace) {
        givenPlaces[current] = result;
        return lyingAt(result, called.returnType);
    }
    if (place != nullptr) {
        result->addParamAttr(
            0, llvm::Attribute::getWithStructRetType(target->getContext(), parts.types.of(called.returnType)));
        return place;
    }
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
        freeLists(lastUses.whenSkipped, current);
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

llvm::Value* BodyLowerer::makeInterval(const program::Instruction& instruction) {
    llvm::Value* interval = llvm::PoisonValue::get(parts.types.of(instruction.type));
    interval = builder.CreateInsertValue(interval, valueOf(instruction.first), 0);
    interval = builder.CreateInsertValue(interval, valueOf(instruction.second), 1);
    interval = builder.CreateInsertValue(interval, builder.getInt8(instruction.openStart ? 1 : 0), 2);
    return builder.CreateInsertValue(interval, builder.getInt8(instruction.openEnd ? 1 : 0), 3);
}

llvm::Value* BodyLowerer::makeTuple(const program::Instruction& instruction) {
    if (parts.types.isLarge(instruction.type)) {
        llvm::Value* made = newPlace(instruction.type);
        const std::vector<Type>& partTypes = parts.program.types.shape(instruction.type).parts;
        for (std::uint32_t part = 0; part < partTypes.size(); ++part) {
            store(valueOf(parts.program.arguments[instruction.first + part].value), partTypes[part],
                  parts.types.partAt(builder, instruction.type, made, part));
        }
        return made;
    }
    llvm::Value* tuple = llvm::PoisonValue::get(parts.types.of(instruction.type));
    const std::vector<Type>& partTypes = parts.program.types.shape(instruction.type).parts;
    for (std::uint32_t part = 0; part < partTypes.size(); ++part) {
        const program::InstructionId value = parts.program.arguments[instruction.first + part];
        tuple = builder.CreateInsertValue(tuple, toMemory(valueOf(value.value), partTypes[part]),
                                          parts.types.field(instruction.type, part));
    }
    return tuple;
}

// A list's block holds its elements and room for more: the first room one cache line's worth, at least the written
// elements, rounded up to the block the heap gives anyway (docs/design/lists.md).
llvm::Value* BodyLowerer::makeList(const program::Instruction& instruction) {
    const Type element = parts.program.types.shape(instruction.type).element;
    llvm::Type* elementType = parts.types.inMemory(element);
    const std::uint64_t elementBytes = parts.types.bytes(element);
    const std::uint64_t count = instruction.second;
    const std::uint64_t room = count == 0 ? 0 : ::runtime::listRoomFor(count, elementBytes);
    // Freed, when grown, with its room times its element's size, so it asks for just that. An empty one has no block
    // and no room, so its first element makes its first block (docs/design/heap.md).
    llvm::Value* elements =
        count == 0 ? parts.runtime.emptyListPointer(builder, instruction.at, madeWhat(instruction.type, instruction.at))
                   : parts.runtime.allocate(builder, builder.getInt64(room * elementBytes), instruction.at,
                                            madeWhat(instruction.type, instruction.at));
    for (std::uint64_t index = 0; index < count; ++index) {
        const program::InstructionId value = parts.program.arguments[instruction.first + index];
        store(valueOf(value.value), element, builder.CreateConstInBoundsGEP1_64(elementType, elements, index));
    }
    llvm::Value* list = llvm::PoisonValue::get(parts.types.of(instruction.type));
    list = builder.CreateInsertValue(list, elements, 0);
    list = builder.CreateInsertValue(list, builder.getInt64(count), 1);
    return builder.CreateInsertValue(list, builder.getInt64(room), 2);
}

// What the leak report says of a list made or copied here: `a List[f64] made at fib.car:3:6`.
std::string BodyLowerer::madeWhat(Type type, base::Position at) {
    return program::withArticle(parts.program.types.name(type, parts.names)) + " made at " + place(at);
}

// `xs.copy()`: the value in a place of its own, where the runtime swaps each list's block for a new one.
llvm::Value* BodyLowerer::copyList(const program::Instruction& instruction) {
    const Type type = instruction.type;
    if (parts.types.isLarge(type)) {
        llvm::Value* copied = newPlace(type);
        store(valueOf(instruction.first), type, copied);
        copyListsAt(copied, type, instruction);
        return copied;
    }
    if (!parts.program.types.holdsList(type)) {
        return valueOf(instruction.first);
    }
    llvm::BasicBlock& entry = target->getEntryBlock();
    llvm::IRBuilder<> atEntry(&entry, entry.begin());
    llvm::Value* copied = atEntry.CreateAlloca(parts.types.of(type));
    builder.CreateStore(valueOf(instruction.first), copied);
    copyListsAt(copied, type, instruction);
    return builder.CreateLoad(parts.types.of(type), copied);
}

// Gives each list the copied value at `place` holds a block of its own, its elements still the first one's; then, in a
// loop, each list those hold.
void BodyLowerer::copyListsAt(llvm::Value* place, Type type, const program::Instruction& copying) {
    if (!parts.program.types.holdsList(type)) {
        return;
    }
    if (!parts.program.types.isList(type)) {
        const std::vector<Type>& partTypes = parts.program.types.shape(type).parts;
        for (std::uint32_t part = 0; part < partTypes.size(); ++part) {
            copyListsAt(parts.types.partAt(builder, type, place, part), partTypes[part], copying);
        }
        return;
    }
    parts.runtime.copyList(builder, place, listNote(type, copying.at), copying.at, madeWhat(type, copying.at));
    const Type inner = parts.program.types.shape(type).element;
    if (!parts.program.types.holdsList(inner)) {
        return;
    }
    llvm::Value* whole = load(type, place);
    llvm::Value* elements = builder.CreateExtractValue(whole, 0);
    llvm::Value* length = builder.CreateExtractValue(whole, 1);
    llvm::BasicBlock* before = builder.GetInsertBlock();
    llvm::BasicBlock* header = newBlock("copyEach");
    llvm::BasicBlock* body = newBlock("copyOne");
    llvm::BasicBlock* end = newBlock("copied");
    builder.CreateBr(header);
    enter(header);
    llvm::PHINode* position = builder.CreatePHI(builder.getInt64Ty(), 2);
    position->addIncoming(builder.getInt64(0), before);
    builder.CreateCondBr(builder.CreateICmpULT(position, length), body, end);
    enter(body);
    copyListsAt(builder.CreateInBoundsGEP(parts.types.of(inner), elements, position), inner, copying);
    position->addIncoming(builder.CreateNUWAdd(position, builder.getInt64(1)), builder.GetInsertBlock());
    builder.CreateBr(header);
    enter(end);
}

// What lies at `place`, as a value of `type` is kept: a large one by that address.
llvm::Value* BodyLowerer::lyingAt(llvm::Value* place, Type type) {
    return parts.types.isLarge(type) ? place : load(type, place);
}

// A move out of a place: without room, the lists left there have no block for their free to give back, on whichever
// path the program comes to it.
llvm::Value* BodyLowerer::taken(Type type, llvm::Value* place) {
    llvm::Value* value = nullptr;
    if (parts.types.isLarge(type)) {
        value = newPlace(type);
        store(place, type, value);
    } else {
        value = load(type, place);
    }
    emptyLists(place, type);
    return value;
}

void BodyLowerer::emptyLists(llvm::Value* place, Type type) {
    if (!parts.program.types.holdsList(type)) {
        return;
    }
    llvm::Type* whole = parts.types.of(type);
    if (parts.program.types.isList(type)) {
        store(llvm::Constant::getNullValue(whole), type, place);
        return;
    }
    const std::vector<Type>& partTypes = parts.program.types.shape(type).parts;
    for (std::uint32_t part = 0; part < partTypes.size(); ++part) {
        emptyLists(parts.types.partAt(builder, type, place, part), partTypes[part]);
    }
}

// Stores a value where it is kept, the lists lying there before freed. The value never lies there itself, as only a
// new one or one moved out of its place is kept.
void BodyLowerer::storeKept(std::uint32_t value, llvm::Value* place) {
    const Type type = typeOfValue(value);
    if (parts.program.types.holdsList(type)) {
        parts.listFreeing.free(builder, lyingAt(place, type), type);
    }
    store(valueOf(value), type, place);
}

llvm::Value* BodyLowerer::compareNumbers(const program::Instruction& instruction) {
    llvm::Value* left = valueOf(instruction.first);
    llvm::Value* right = valueOf(instruction.second);
    const Type element = parts.program.types.shape(typeOfValue(instruction.first)).element;
    return parts.runtime.compareNumbers(builder, instruction.op, element, builder.CreateExtractValue(left, 0),
                                        builder.CreateExtractValue(right, 0), builder.CreateExtractValue(left, 1));
}

void BodyLowerer::checkLengthsMatch(const program::Instruction& instruction) {
    const program::LengthCheck& told = parts.program.lengthChecks[instruction.third];
    llvm::Value* left = builder.CreateExtractValue(valueOf(instruction.first), 1);
    llvm::Value* right = builder.CreateExtractValue(valueOf(instruction.second), 1);
    llvm::BasicBlock* match = startFailure(builder.CreateICmpNE(left, right));
    parts.runtime.lengthsDiffer(builder, told.before, left, told.between, right, place(instruction.at));
    enter(match);
    llvm::BasicBlock* fine = startFailure(builder.CreateIsNull(left));
    parts.runtime.nothingToCompare(builder, told.empty, place(instruction.at));
    enter(fine);
}

void BodyLowerer::checkRowsMatch(const program::Instruction& instruction) {
    const program::RowCheck& told = parts.program.rowChecks[instruction.third];
    const auto given = [&](std::uint32_t which) {
        return valueOf(parts.program.arguments[instruction.first + which].value);
    };
    llvm::Value* left = given(1);
    llvm::Value* right = given(2);
    std::vector<llvm::Value*> steps;
    for (std::uint32_t which = 3; which < instruction.second; ++which) {
        steps.push_back(given(which));
    }
    llvm::BasicBlock* fine = startFailure(given(0));
    llvm::BasicBlock* empty = startFailure(builder.CreateICmpNE(left, right));
    parts.runtime.rowLengthsDiffer(builder, told, steps, left, right, place(instruction.at));
    enter(empty);
    parts.runtime.rowsEmpty(builder, told, steps, place(instruction.at));
    enter(fine);
}

llvm::Value* BodyLowerer::elementAddress(std::uint32_t listValue, std::uint32_t position, base::Position at) {
    return elementIn(valueOf(listValue), typeOfValue(listValue), position, at);
}

// Where the element at `position` of `list` lies, the program stopped at `at` if none does. One
// unsigned comparison checks both ends: a negative index, widened with its sign, is past any length.
llvm::Value* BodyLowerer::elementIn(llvm::Value* list, Type listType, std::uint32_t position, base::Position at) {
    const Type indexType = typeOfValue(position);
    llvm::Value* index = widened(valueOf(position), indexType);
    llvm::Value* length = builder.CreateExtractValue(list, 1);
    llvm::BasicBlock* fine = startFailure(builder.CreateICmpUGE(index, length));
    parts.runtime.indexOutOfRange(builder, index, !isUnsigned(indexType), length, place(at));
    enter(fine);
    const Type element = parts.program.types.shape(listType).element;
    return builder.CreateInBoundsGEP(parts.types.inMemory(element), builder.CreateExtractValue(list, 0), index);
}

// A window's first position and one past its last, as its interval says, a `<` beside an end counted in.
BodyLowerer::PositionSpan BodyLowerer::windowSpan(std::uint32_t interval) {
    llvm::Value* ends = valueOf(interval);
    const Type endType = parts.program.types.shape(typeOfValue(interval)).element;
    llvm::Type* wide = endType == Type::u64 ? builder.getInt128Ty() : builder.getInt64Ty();
    const auto widenedEnd = [&](unsigned end) {
        llvm::Value* written = builder.CreateExtractValue(ends, end);
        return isUnsigned(endType) ? builder.CreateZExt(written, wide) : builder.CreateSExt(written, wide);
    };
    const auto isOpen = [&](unsigned end) {
        llvm::Value* open = builder.CreateTrunc(builder.CreateExtractValue(ends, end), builder.getInt1Ty());
        return builder.CreateZExt(open, wide);
    };
    return {.first = builder.CreateAdd(widenedEnd(0), isOpen(2)),
            .past = builder.CreateSub(builder.CreateAdd(widenedEnd(1), llvm::ConstantInt::get(wide, 1)), isOpen(3))};
}

// How many elements a window holds, none where its end lies before its start.
llvm::Value* BodyLowerer::countIn(const PositionSpan& window) {
    llvm::Value* count = builder.CreateTrunc(builder.CreateSub(window.past, window.first), builder.getInt64Ty());
    return builder.CreateSelect(builder.CreateICmpUGT(window.past, window.first), count, builder.getInt64(0));
}

/*
 * A window, `u[1 .. 3]` (docs/design/intervals.md): where its first element lies, how many, and no room, so freeing it
 * does nothing. No end of any whole type wraps into range: in 64 bits, one past the largest i64 is still past any list,
 * and only a u64's, `top <.. top`, needs 128, three times the instructions of a small window. It may start one
 * past the list's end and end at -1, one before the first, for an empty window; any end beyond stops the program.
 */
llvm::Value* BodyLowerer::listWindow(const program::Instruction& instruction) {
    llvm::Value* list = valueOf(instruction.first);
    llvm::Value* interval = valueOf(instruction.second);
    const Type endType = parts.program.types.shape(typeOfValue(instruction.second)).element;
    llvm::Type* wide = endType == Type::u64 ? builder.getInt128Ty() : builder.getInt64Ty();
    const auto widenedTo = [&](llvm::Value* value, llvm::Type* type) {
        return isUnsigned(endType) ? builder.CreateZExt(value, type) : builder.CreateSExt(value, type);
    };
    llvm::Value* writtenStart = builder.CreateExtractValue(interval, 0);
    llvm::Value* writtenEnd = builder.CreateExtractValue(interval, 1);
    llvm::Value* openStart = builder.CreateTrunc(builder.CreateExtractValue(interval, 2), builder.getInt1Ty());
    llvm::Value* openEnd = builder.CreateTrunc(builder.CreateExtractValue(interval, 3), builder.getInt1Ty());
    const PositionSpan span = windowSpan(instruction.second);
    llvm::Value* length = builder.CreateExtractValue(list, 1);
    llvm::Value* wideLength = builder.CreateZExtOrTrunc(length, wide);
    // Unsigned, so a negative end is past any length too.
    llvm::Value* outside =
        builder.CreateOr(builder.CreateICmpUGT(span.first, wideLength), builder.CreateICmpUGT(span.past, wideLength));
    llvm::BasicBlock* fine = startFailure(outside);
    parts.runtime.windowOutOfRange(builder, widenedTo(writtenStart, builder.getInt64Ty()),
                                   widenedTo(writtenEnd, builder.getInt64Ty()), !isUnsigned(endType), openStart,
                                   openEnd, length, place(instruction.at));
    enter(fine);
    return windowOf(list, typeOfValue(instruction.first), span);
}

// The window of the list between these ends, which lie in it.
llvm::Value* BodyLowerer::windowOf(llvm::Value* list, Type listType, const PositionSpan& span) {
    llvm::Value* first = builder.CreateTrunc(span.first, builder.getInt64Ty());
    llvm::Value* count = countIn(span);
    const Type element = parts.program.types.shape(listType).element;
    llvm::Value* elements =
        builder.CreateInBoundsGEP(parts.types.inMemory(element), builder.CreateExtractValue(list, 0), first);
    llvm::Value* window = builder.CreateInsertValue(list, elements, 0);
    window = builder.CreateInsertValue(window, count, 1);
    return builder.CreateInsertValue(window, builder.getInt64(0), 2);
}

// The lengths compared, the window's old elements freed, then one `memmove`, which is right when a window of the same
// list overlaps it; the given list's block freed after, its elements now the window's.
void BodyLowerer::writeWindow(const program::Instruction& instruction) {
    llvm::Value* window = valueOf(instruction.first);
    llvm::Value* given = valueOf(instruction.second);
    const Type listType = typeOfValue(instruction.first);
    llvm::Value* length = builder.CreateExtractValue(window, 1);
    llvm::Value* givenLength = builder.CreateExtractValue(given, 1);
    llvm::BasicBlock* fine = startFailure(builder.CreateICmpNE(length, givenLength));
    parts.runtime.windowLengthMismatch(builder, length, givenLength, place(instruction.at));
    enter(fine);
    parts.listFreeing.freeInside(builder, window, listType);
    const Type elementType = parts.program.types.shape(listType).element;
    llvm::Type* element = parts.types.inMemory(elementType);
    const llvm::DataLayout& layout = target->getDataLayout();
    const llvm::Align alignment = layout.getABITypeAlign(element);
    llvm::Value* bytes = builder.CreateNUWMul(length, builder.getInt64(layout.getTypeAllocSize(element)));
    builder.CreateMemMove(builder.CreateExtractValue(window, 0), alignment, builder.CreateExtractValue(given, 0),
                          alignment, bytes, false, parts.types.promise(elementType));
    parts.listFreeing.freeEmptied(builder, given, typeOfValue(instruction.second));
}

// The value stored into each element in turn.
void BodyLowerer::fillWindow(const program::Instruction& instruction) {
    llvm::Value* window = valueOf(instruction.first);
    llvm::Value* value = valueOf(instruction.second);
    const Type element = parts.program.types.shape(typeOfValue(instruction.first)).element;
    llvm::Value* elements = builder.CreateExtractValue(window, 0);
    llvm::Value* length = builder.CreateExtractValue(window, 1);
    llvm::BasicBlock* before = builder.GetInsertBlock();
    llvm::BasicBlock* loop = newBlock("fill");
    llvm::BasicBlock* filled = newBlock("filled");
    builder.CreateCondBr(builder.CreateICmpEQ(length, builder.getInt64(0)), filled, loop);
    enter(loop);
    llvm::PHINode* position = builder.CreatePHI(builder.getInt64Ty(), 2);
    position->addIncoming(builder.getInt64(0), before);
    store(value, element, builder.CreateInBoundsGEP(parts.types.inMemory(element), elements, position));
    llvm::Value* next = builder.CreateNUWAdd(position, builder.getInt64(1));
    position->addIncoming(next, builder.GetInsertBlock());
    builder.CreateCondBr(builder.CreateICmpEQ(next, length), filled, loop);
    enter(filled);
}

// The value goes after the last element; a full list's room is doubled first, by a call off the usual path, which
// LLVM is told is rarely taken.
void BodyLowerer::appendToList(const program::Instruction& instruction) {
    const Type listType = function.locals[program::LocalId{.value = instruction.first}].type;
    const Type element = typeOfValue(instruction.second);
    llvm::Value* slot = slotOf(instruction.first);
    llvm::Value* length = loadListPart(listType, slot, 1);
    llvm::Value* room = loadListPart(listType, slot, 2);
    llvm::BasicBlock* grow = newBlock("grow");
    llvm::BasicBlock* append = newBlock("append");
    llvm::MDBuilder weights(builder.getContext());
    builder.CreateCondBr(builder.CreateICmpEQ(length, room), grow, append, weights.createUnlikelyBranchWeights());
    enter(grow);
    parts.runtime.growList(builder, slot, listNote(instruction));
    builder.CreateBr(append);
    enter(append);
    llvm::Value* elements = loadListPart(listType, slot, 0);
    store(valueOf(instruction.second), element,
          builder.CreateInBoundsGEP(parts.types.inMemory(element), elements, length));
    storeListPart(builder.CreateNUWAdd(length, builder.getInt64(1)), listType, slot, 1);
}

// The `after` elements past the gap move down over it by one `memmove`, which LLVM drops where there are none.
void BodyLowerer::closeGap(Type element, llvm::Value* gap, llvm::Value* after) {
    llvm::Type* inMemory = parts.types.inMemory(element);
    const llvm::DataLayout& layout = target->getDataLayout();
    const llvm::Align alignment = layout.getABITypeAlign(inMemory);
    llvm::Value* bytes = builder.CreateNUWMul(after, builder.getInt64(layout.getTypeAllocSize(inMemory)));
    builder.CreateMemMove(gap, alignment, builder.CreateConstInBoundsGEP1_64(inMemory, gap, 1), alignment, bytes, false,
                          parts.types.promise(element));
}

// The last of the `after` elements past the gap goes in it; with none, the last is the one taken out, put where it was
// without asking (LLVM allows a `memcpy` onto the same place).
void BodyLowerer::fillGap(Type element, llvm::Value* gap, llvm::Value* after) {
    llvm::Value* last = builder.CreateInBoundsGEP(parts.types.inMemory(element), gap, after);
    store(parts.types.isLarge(element) ? last : load(element, last), element, gap);
}

// The element lying there, in a place of its own if it is large, before another is written over it.
llvm::Value* BodyLowerer::movedOut(Type element, llvm::Value* place) {
    if (!parts.types.isLarge(element)) {
        return load(element, place);
    }
    llvm::Value* own = newPlace(element);
    store(place, element, own);
    return own;
}

// Where an element of the list in a local lies, its position known to be one.
llvm::Value* BodyLowerer::placeInList(std::uint32_t local, std::uint32_t position) {
    const Type listType = function.locals[program::LocalId{.value = local}].type;
    llvm::Value* elements = loadListPart(listType, slotOf(local), 0);
    return builder.CreateInBoundsGEP(parts.types.inMemory(parts.program.types.shape(listType).element), elements,
                                     valueOf(position));
}

llvm::Value* BodyLowerer::liftFromList(const program::Instruction& instruction) {
    return movedOut(instruction.type, placeInList(instruction.first, instruction.second));
}

// Often onto itself, without asking (LLVM allows a `memcpy` onto the same place).
void BodyLowerer::moveElementDown(const program::Instruction& instruction) {
    const Type listType = function.locals[program::LocalId{.value = instruction.first}].type;
    const Type element = parts.program.types.shape(listType).element;
    llvm::Value* from = placeInList(instruction.first, instruction.second);
    store(parts.types.isLarge(element) ? from : load(element, from), element,
          placeInList(instruction.first, instruction.third));
}

llvm::Value* BodyLowerer::cutList(const program::Instruction& instruction) {
    const Type listType = function.locals[program::LocalId{.value = instruction.first}].type;
    storeListPart(valueOf(instruction.second), listType, slotOf(instruction.first), 1);
    return instruction.type == Type::nothing ? nullptr : taken(instruction.type, slotOf(instruction.third));
}

// The element read before another is written over it; a bool known here makes only the way it asks for.
llvm::Value* BodyLowerer::removeFromList(const program::Instruction& instruction) {
    const Type listType = function.locals[program::LocalId{.value = instruction.first}].type;
    const Type element = instruction.type;
    llvm::Value* slot = slotOf(instruction.first);
    llvm::Value* list = load(listType, slot);
    llvm::Value* place = elementIn(list, listType, instruction.second, instruction.at);
    llvm::Value* taken = movedOut(element, place);
    llvm::Value* left = builder.CreateNUWSub(builder.CreateExtractValue(list, 1), builder.getInt64(1));
    llvm::Value* position = widened(valueOf(instruction.second), typeOfValue(instruction.second));
    llvm::Value* after = builder.CreateNUWSub(left, position);
    llvm::Value* keepOrder = valueOf(instruction.third);
    if (const auto* known = llvm::dyn_cast<llvm::ConstantInt>(keepOrder)) {
        if (known->isOne()) {
            closeGap(element, place, after);
        } else {
            fillGap(element, place, after);
        }
    } else {
        llvm::BasicBlock* close = newBlock("closeGap");
        llvm::BasicBlock* fill = newBlock("fillGap");
        llvm::BasicBlock* removed = newBlock("removed");
        builder.CreateCondBr(keepOrder, close, fill);
        enter(close);
        closeGap(element, place, after);
        builder.CreateBr(removed);
        enter(fill);
        fillGap(element, place, after);
        builder.CreateBr(removed);
        enter(removed);
    }
    storeListPart(left, listType, slot, 1);
    return taken;
}

// What a call on the list in the local `first` tells the heap: its type, its element's size and the call's place.
llvm::Constant* BodyLowerer::listNote(const program::Instruction& instruction) {
    return listNote(function.locals[program::LocalId{.value = instruction.first}].type, instruction.at);
}

llvm::Constant* BodyLowerer::listNote(Type listType, base::Position at) {
    const Type element = parts.program.types.shape(listType).element;
    return parts.runtime.listNote(parts.program.types.name(listType, parts.names), parts.types.bytes(element),
                                  place(at));
}

// `xs.reserve(n)`: a signed count below 0 stops the program, off the usual path; the runtime does the rest.
void BodyLowerer::reserveList(const program::Instruction& instruction) {
    const Type countType = typeOfValue(instruction.second);
    const bool isSigned = !program::isUnsigned(countType);
    llvm::Value* count = valueOf(instruction.second);
    count =
        isSigned ? builder.CreateSExt(count, builder.getInt64Ty()) : builder.CreateZExt(count, builder.getInt64Ty());
    if (isSigned) {
        llvm::BasicBlock* negative = newBlock("negativeCount");
        llvm::BasicBlock* fine = newBlock("count");
        llvm::MDBuilder weights(builder.getContext());
        builder.CreateCondBr(builder.CreateICmpSLT(count, builder.getInt64(0)), negative, fine,
                             weights.createUnlikelyBranchWeights());
        enter(negative);
        parts.runtime.negativeCount(builder, count, place(instruction.at));
        enter(fine);
    }
    parts.runtime.reserveList(builder, slotOf(instruction.first), count, listNote(instruction));
}

const program::Function& BodyLowerer::calledBy(const program::Instruction& call) const {
    return parts.program.functions[program::FunctionId{.value = call.first}];
}

bool BodyLowerer::callGivesPlace(std::uint32_t instruction) const {
    const program::Instruction& made = function.instructions[program::InstructionId{.value = instruction}];
    return made.op == Op::call && program::givesPlace(parts.program, calledBy(made));
}

// Where a value lies, read from a variable, a part of one or a list: never a copy, as a look at it must see what
// changes there later.
llvm::Value* BodyLowerer::lyingWhere(std::uint32_t value) {
    const program::Instruction& read = function.instructions[program::InstructionId{.value = value}];
    switch (read.op) {
    case Op::addressOf:
        return valueOf(value);
    case Op::readLocal:
        return slotOf(read.first);
    case Op::readPlace:
        return placeOf(read.first, read.second);
    case Op::listElement:
        return elementAddress(read.first, read.second, read.at);
    case Op::tuplePart:
        return parts.types.partAt(builder, typeOfValue(read.first), lyingWhere(read.first), read.second);
    default:
        throw std::logic_error("a value a function may give back lies nowhere");
    }
}

// Where the function's own result goes: the caller's place, or for a small one given back as a value, its own.
llvm::Value* BodyLowerer::resultPlace() {
    if (firstParameter == 1) {
        return target->getArg(0);
    }
    if (ownResultPlace == nullptr) {
        llvm::BasicBlock& entry = target->getEntryBlock();
        llvm::IRBuilder<> atEntry(&entry, entry.begin());
        ownResultPlace = atEntry.CreateAlloca(parts.types.inMemory(function.returnType));
    }
    return ownResultPlace;
}

// Where what a return gives lies: one it was given, where the caller has it; a new one, moved to the result's place.
llvm::Value* BodyLowerer::placeToReturn(std::uint32_t value) {
    const Op op = function.instructions[program::InstructionId{.value = value}].op;
    if (op == Op::addressOf || op == Op::handOver) {
        return valueOf(value);
    }
    if (callGivesPlace(value)) {
        return handOverPlace(givenPlaces.at(value), namelessSlots.at(value), typeOfValue(value));
    }
    store(valueOf(value), typeOfValue(value), resultPlace());
    return resultPlace();
}

// The value a return gives, where the function gives back no input: one only known by its place has been moved to the
// result's.
llvm::Value* BodyLowerer::valueToReturn(std::uint32_t value) {
    const program::Instruction& given = function.instructions[program::InstructionId{.value = value}];
    const bool isPlace = given.op == Op::handOver && !parts.program.types.isList(given.type);
    return isPlace ? lyingAt(valueOf(value), given.type) : valueOf(value);
}

// If what is given back is the function's own, it is moved to the result's place and its lists left empty here.
llvm::Value* BodyLowerer::handOverPlace(llvm::Value* given, llvm::Value* own, Type type) {
    llvm::BasicBlock* before = builder.GetInsertBlock();
    llvm::BasicBlock* move = newBlock("handOver");
    llvm::BasicBlock* end = newBlock("handedOver");
    llvm::Value* result = resultPlace();
    builder.CreateCondBr(builder.CreateICmpEQ(given, own), move, end);
    enter(move);
    store(lyingAt(own, type), type, result);
    emptyLists(own, type);
    builder.CreateBr(end);
    enter(end);
    llvm::PHINode* place = builder.CreatePHI(builder.getPtrTy(), 2);
    place->addIncoming(given, before);
    place->addIncoming(result, move);
    return place;
}

// Two lists share a block only where one is a look at the other, which has no room. So if the result lies in the
// local's block, the room it takes is the local's.
llvm::Value* BodyLowerer::handOver(const program::Instruction& instruction) {
    // Of what a call gave, only a new one is the function's own.
    const auto call = resultOf.find(instruction.second);
    llvm::Value* whole = call == resultOf.end() ? slotOf(instruction.second) : namelessSlots.at(call->second);
    llvm::Value* place = partPlace(whole, instruction.second, instruction.third);
    if (!parts.program.types.isList(instruction.type) || function.givesPlaces) {
        return handOverPlace(placeToReturn(instruction.first), place, instruction.type);
    }
    llvm::Value* result = valueOf(instruction.first);
    llvm::Value* own = load(instruction.type, place);
    llvm::Value* room = builder.CreateExtractValue(own, 2);
    llvm::Value* isOwn =
        builder.CreateICmpEQ(builder.CreateExtractValue(result, 0), builder.CreateExtractValue(own, 0));
    storeListPart(builder.CreateSelect(isOwn, builder.getInt64(0), room), instruction.type, place, 2);
    llvm::Value* taken = builder.CreateSelect(isOwn, room, builder.getInt64(0));
    return builder.CreateInsertValue(result, builder.CreateOr(builder.CreateExtractValue(result, 2), taken), 2);
}

// `xs.clear()`: the length is 0, the room kept, and the lists inside a list of lists freed.
void BodyLowerer::clearList(const program::Instruction& instruction) {
    const Type listType = function.locals[program::LocalId{.value = instruction.first}].type;
    parts.listFreeing.freeInside(builder, load(listType, slotOf(instruction.first)), listType);
    storeListPart(builder.getInt64(0), listType, slotOf(instruction.first), 1);
}

bool BodyLowerer::freesWhenSkipped(std::uint32_t at) const {
    return std::ranges::binary_search(lastUses.whenSkipped, at, {},
                                      [](const program::LastUse& last) { return last.at.value; });
}

void BodyLowerer::freeLists(const std::vector<program::LastUse>& uses, std::uint32_t at) {
    for (const program::LastUse& last :
         std::ranges::equal_range(uses, at, {}, [](const program::LastUse& use) { return use.at.value; })) {
        freeList(last.owner);
    }
}

void BodyLowerer::freeList(const program::ListOwner& owner) {
    const Type type = owner.local ? function.locals[*owner.local].type : typeOfValue(owner.made.value);
    llvm::Value* place = slotOfList(owner);
    parts.listFreeing.free(builder, place ? lyingAt(place, type) : valueOf(owner.made.value), type);
}

// Where the list is kept, none for a nameless one that is only a value.
llvm::Value* BodyLowerer::slotOfList(const program::ListOwner& owner) {
    if (owner.local) {
        return slotOf(owner.local->value);
    }
    const auto kept = namelessSlots.find(owner.made.value);
    return kept == namelessSlots.end() ? nullptr : kept->second;
}

void BodyLowerer::keepNameless() {
    // A call giving a place has written it there itself.
    if (const auto kept = namelessSlots.find(current); kept != namelessSlots.end() && !callGivesPlace(current)) {
        store(valueOf(current), typeOfValue(current), kept->second);
    }
}

// The current instruction starts a way that doesn't make these lists.
void BodyLowerer::leaveEmpty() {
    for (const program::LastUse& empty : std::ranges::equal_range(
             lastUses.empty, current, {}, [](const program::LastUse& use) { return use.at.value; })) {
        const program::ListOwner& owner = empty.owner;
        emptyLists(slotOfList(owner), owner.local ? function.locals[*owner.local].type : typeOfValue(owner.made.value));
    }
}

// A number as docs/design/numbers.md writes it; a tuple or struct as it is written, `(low := 2.0, high := 9.5)` or
// `Vec2(x = 1.0, y = 2.0)`, each part in turn (docs/design/tuples.md, structs.md). The checker lets through only what
// prints. A list, or a tuple or struct holding one, by the runtime, its text gathered and written in chunks
// (docs/design/list-printing.md).
void BodyLowerer::print(llvm::Value* value, Type type, const PrintedAs& layout) {
    if (parts.program.types.isList(type)) {
        const Type element = parts.program.types.shape(type).element;
        const Runtime::PrintedList list = {.elements = builder.CreateExtractValue(value, 0),
                                           .length = builder.CreateExtractValue(value, 1),
                                           .elementBytes = parts.types.bytes(element),
                                           .decimals = layout.decimals,
                                           .all = layout.all,
                                           .ending = layout.ending};
        if (layout.aligned && parts.program.types.isGrid(type)) {
            parts.runtime.printAligned(builder, list, layout.aligned,
                                       parts.elementPrinters.of(element, layout.decimals != nullptr));
        } else if (parts.program.types.hasParts(element) || parts.program.types.isList(element)) {
            parts.runtime.printRows(builder, list, parts.elementPrinters.of(element, layout.decimals != nullptr));
        } else {
            parts.runtime.printList(builder, list, element);
        }
        return;
    }
    if (parts.program.types.holdsList(type)) {
        llvm::Value* address = value;
        if (!parts.types.isLarge(type)) {
            llvm::BasicBlock& entry = target->getEntryBlock();
            llvm::IRBuilder<> atEntry(&entry, entry.begin());
            address = atEntry.CreateAlloca(parts.types.of(type));
            builder.CreateStore(value, address);
        }
        parts.runtime.printGathered(builder, address, parts.elementPrinters.of(type, layout.decimals != nullptr),
                                    {.decimals = layout.decimals, .all = layout.all, .ending = layout.ending});
        return;
    }
    const bool lineEnd = layout.ending == '\n';
    const bool plain = !layout.decimals && !layout.width && layout.ending != ' ';
    if (!plain && !parts.program.types.hasParts(type)) {
        parts.runtime.printCell(builder, isWhole(type) ? widened(value, type) : value, type, layout.decimals,
                                layout.width, layout.ending);
        return;
    }
    if (isDecimal(type)) {
        parts.runtime.printDecimal(builder, value, type, lineEnd);
        return;
    }
    if (type == Type::boolean) {
        parts.runtime.printBool(builder, value, lineEnd);
        return;
    }
    if (!parts.program.types.hasParts(type)) {
        parts.runtime.printInteger(builder, widened(value, type), !isUnsigned(type), lineEnd);
        return;
    }
    const program::BuiltType& shape = parts.program.types.shape(type);
    for (std::size_t part = 0; part < shape.parts.size(); ++part) {
        parts.runtime.printText(builder, textBeforePart(shape, parts.names, part));
        print(partOf(value, type, static_cast<std::uint32_t>(part)), shape.parts[part],
              {.decimals = layout.decimals, .ending = 0});
    }
    parts.runtime.printText(builder, layout.ending == 0 ? std::string(")") : std::string(")") + layout.ending);
}

BodyLowerer::PrintedAs BodyLowerer::printedAs(const program::Instruction& instruction) {
    if (instruction.second == 0) {
        return {};
    }
    const program::PrintStyle& style = parts.program.printStyles[instruction.second - 1];
    return {.decimals = style.decimals ? valueOf(style.decimals->value) : nullptr,
            .width = style.width ? valueOf(style.width->value) : nullptr,
            .all = style.all ? valueOf(style.all->value) : nullptr,
            .aligned = style.aligned ? valueOf(style.aligned->value) : nullptr,
            .ending = style.ending};
}

// One unsigned comparison: a negative number's bits, read unsigned, are past any limit.
llvm::Value* BodyLowerer::printOption(const program::Instruction& instruction) {
    const Type type = typeOfValue(instruction.first);
    const auto option = static_cast<program::PrintOption>(instruction.second);
    llvm::Value* value = widened(valueOf(instruction.first), type);
    llvm::Value* most = builder.getInt64(static_cast<std::uint64_t>(program::mostOf(option)));
    locate(instruction.at);
    llvm::BasicBlock* fine = startFailure(builder.CreateICmpUGT(value, most));
    parts.runtime.printOptionOutside(builder, value, !isUnsigned(type), option, place(instruction.at));
    enter(fine);
    return value;
}

BodyLowerer::Step BodyLowerer::stepOf(llvm::Value* step, Type stepType) {
    if (isUnsigned(stepType)) {
        return {.size = builder.CreateZExt(step, builder.getInt64Ty()), .down = builder.getFalse()};
    }
    llvm::Value* wide = builder.CreateSExt(step, builder.getInt64Ty());
    llvm::Value* down = builder.CreateICmpSLT(wide, builder.getInt64(0));
    // The smallest i64's size, 2^63, is right as a u64.
    return {.size = builder.CreateSelect(down, builder.CreateNeg(wide), wide), .down = down};
}

/*
 * `a .. b by c`: the points start + k·step between the ends worked out once, as first, last and the step's size
 * (Kotlin's and Julia's way, docs/research/RANGES.md), so `in` and loops never look at a `<` again. Distances and
 * sizes are u64s, which hold any two ends' distance; the points reached are inside the ends, so wrapping arithmetic
 * in the element's type gives them exactly.
 */
llvm::Value* BodyLowerer::makeRange(const program::Instruction& instruction) {
    llvm::Value* step = valueOf(instruction.second);
    llvm::BasicBlock* fine = startFailure(builder.CreateICmpEQ(step, llvm::ConstantInt::get(step->getType(), 0)));
    parts.runtime.zeroStep(builder, place(instruction.at));
    enter(fine);
    const auto [size, down] = stepOf(step, typeOfValue(instruction.second));
    llvm::Value* interval = valueOf(instruction.first);
    const bool isSigned = !isUnsigned(parts.program.types.shape(typeOfValue(instruction.first)).element);
    llvm::Value* start = builder.CreateExtractValue(interval, 0);
    llvm::Value* end = builder.CreateExtractValue(interval, 1);
    llvm::Value* openStart = flagOf(interval, 2);
    llvm::Value* openEnd = flagOf(interval, 3);
    llvm::Type* elementType = start->getType();
    llvm::Type* i64 = builder.getInt64Ty();
    llvm::Value* rightWay =
        builder.CreateSelect(down, builder.CreateICmp(predicateOf(Op::lessEqual, false, isSigned), end, start),
                             builder.CreateICmp(predicateOf(Op::lessEqual, false, isSigned), start, end));
    llvm::Value* distance = builder.CreateZExt(
        builder.CreateSelect(down, builder.CreateSub(start, end), builder.CreateSub(end, start)), i64);
    llvm::Value* steps = builder.CreateUDiv(distance, size);
    llvm::Value* onEnd = builder.CreateICmpEQ(builder.CreateMul(steps, size), distance);
    llvm::Value* firstStep = builder.CreateZExt(openStart, i64);
    llvm::Value* dropLast = builder.CreateZExt(builder.CreateAnd(openEnd, onEnd), i64);
    llvm::Value* empty = builder.CreateOr(builder.CreateNot(rightWay),
                                          builder.CreateICmpULT(steps, builder.CreateAdd(firstStep, dropLast)));
    llvm::Value* firstOffset = builder.CreateTrunc(builder.CreateMul(firstStep, size), elementType);
    llvm::Value* lastOffset =
        builder.CreateTrunc(builder.CreateMul(builder.CreateSub(steps, dropLast), size), elementType);
    llvm::Value* first =
        builder.CreateSelect(down, builder.CreateSub(start, firstOffset), builder.CreateAdd(start, firstOffset));
    llvm::Value* last =
        builder.CreateSelect(down, builder.CreateSub(start, lastOffset), builder.CreateAdd(start, lastOffset));
    llvm::Value* range = llvm::PoisonValue::get(parts.types.of(instruction.type));
    range = builder.CreateInsertValue(range, first, 0);
    range = builder.CreateInsertValue(range, last, 1);
    range = builder.CreateInsertValue(range, builder.CreateTrunc(size, elementType), 2);
    range = builder.CreateInsertValue(range, toMemory(down, Type::boolean), 3);
    return builder.CreateInsertValue(range, toMemory(empty, Type::boolean), 4);
}

/*
 * `for i in r`: the interval's first and last whole numbers are worked out once, before the loop; a left-out end at
 * its type's edge (`top <.. top` for the largest) leaves none, so nothing wraps. Each round tests before it steps,
 * leaving after the round where i is the last, so i never steps past the type's largest (Julia's way,
 * docs/research/LOWERING.md). A range has its first and last points already, and steps by its step's size.
 */
void BodyLowerer::startFor(const program::Instruction& instruction) {
    const Type element = instruction.type;
    const bool isSigned = !isUnsigned(element);
    if (parts.program.types.isList(typeOfValue(instruction.second))) {
        startListFor(instruction);
        return;
    }
    if (parts.program.types.shape(typeOfValue(instruction.second)).kind == program::BuiltKind::range) {
        startRangeFor(instruction, isSigned);
        return;
    }
    const unsigned bits = program::bitsOf(element);
    llvm::Value* interval = valueOf(instruction.second);
    llvm::Value* start = builder.CreateExtractValue(interval, 0);
    llvm::Value* end = builder.CreateExtractValue(interval, 1);
    llvm::Value* openStart = flagOf(interval, 2);
    llvm::Value* openEnd = flagOf(interval, 3);
    llvm::Value* largest =
        builder.getInt(isSigned ? llvm::APInt::getSignedMaxValue(bits) : llvm::APInt::getMaxValue(bits));
    llvm::Value* smallest =
        builder.getInt(isSigned ? llvm::APInt::getSignedMinValue(bits) : llvm::APInt::getMinValue(bits));
    llvm::Value* none = builder.CreateOr(builder.CreateAnd(openStart, builder.CreateICmpEQ(start, largest)),
                                         builder.CreateAnd(openEnd, builder.CreateICmpEQ(end, smallest)));
    // Wrapping at the edge is harmless: `none` skips the loop then.
    llvm::Value* one = llvm::ConstantInt::get(start->getType(), 1);
    llvm::Value* first = builder.CreateSelect(openStart, builder.CreateAdd(start, one), start);
    llvm::Value* last = builder.CreateSelect(openEnd, builder.CreateSub(end, one), end);
    llvm::Value* variable = slotOf(instruction.first);
    builder.CreateStore(first, variable);
    llvm::BasicBlock* header = newBlock("for");
    loops.push_back({.next = newBlock("step"),
                     .exit = newBlock("endFor"),
                     .header = header,
                     .isFor = true,
                     .isSigned = isSigned,
                     .forVariable = variable,
                     .variableType = start->getType(),
                     .last = last});
    builder.CreateCondBr(none, loops.back().exit, header);
    enter(header);
    llvm::Value* current = builder.CreateLoad(start->getType(), variable);
    llvm::Value* inside = isSigned ? builder.CreateICmpSLE(current, last) : builder.CreateICmpULE(current, last);
    llvm::BasicBlock* body = newBlock("body");
    builder.CreateCondBr(inside, body, loops.back().exit);
    enter(body);
}

// Every point from the first to the last: none if the range is empty, else at least one, so no test before a round.
void BodyLowerer::startRangeFor(const program::Instruction& instruction, bool isSigned) {
    llvm::Value* range = valueOf(instruction.second);
    llvm::Value* first = builder.CreateExtractValue(range, 0);
    llvm::Value* variable = slotOf(instruction.first);
    builder.CreateStore(first, variable);
    llvm::BasicBlock* body = newBlock("body");
    loops.push_back({.next = newBlock("step"),
                     .exit = newBlock("endFor"),
                     .header = body,
                     .isFor = true,
                     .isRange = true,
                     .isSigned = isSigned,
                     .forVariable = variable,
                     .variableType = first->getType(),
                     .last = builder.CreateExtractValue(range, 1),
                     .stepSize = builder.CreateExtractValue(range, 2),
                     .down = flagOf(range, 3)});
    builder.CreateCondBr(flagOf(range, 4), loops.back().exit, body);
    enter(body);
}

// `for x in xs`: where the elements are and how many are read once, as the list can't change size inside the loop
// (docs/design/lists.md); each round reads the element at the counter, which never reaches the length, so no check.
void BodyLowerer::startListFor(const program::Instruction& instruction) {
    llvm::Value* list = valueOf(instruction.second);
    llvm::Value* elements = builder.CreateExtractValue(list, 0);
    llvm::Value* length = builder.CreateExtractValue(list, 1);
    llvm::Value* counter = slotOf(instruction.third);
    builder.CreateStore(builder.getInt64(0), counter);
    llvm::BasicBlock* header = newBlock("for");
    loops.push_back({.next = newBlock("step"),
                     .exit = newBlock("endFor"),
                     .header = header,
                     .isFor = true,
                     .isList = true,
                     .forVariable = counter,
                     .variableType = builder.getInt64Ty(),
                     .last = length});
    builder.CreateBr(header);
    enter(header);
    llvm::Value* position = builder.CreateLoad(builder.getInt64Ty(), counter);
    llvm::BasicBlock* body = newBlock("body");
    builder.CreateCondBr(builder.CreateICmpULT(position, length), body, loops.back().exit);
    enter(body);
    llvm::Value* address = builder.CreateInBoundsGEP(parts.types.inMemory(instruction.type), elements, position);
    if (function.locals[program::LocalId{.value = instruction.first}].isLook) {
        slots[instruction.first] = address;
        return;
    }
    llvm::Value* element = parts.types.isLarge(instruction.type) ? address : load(instruction.type, address);
    store(element, instruction.type, slotOf(instruction.first));
}

// The next whole number or point: short of the last, so it fits. A range's step size may read as negative in a signed
// type, so its sum only wraps, giving the point exactly.
llvm::Value* BodyLowerer::stepOn(const OpenLoop& open, llvm::Value* current) {
    if (open.isRange) {
        return builder.CreateSelect(open.down, builder.CreateSub(current, open.stepSize),
                                    builder.CreateAdd(current, open.stepSize));
    }
    llvm::Value* one = llvm::ConstantInt::get(open.variableType, 1);
    return open.isSigned ? builder.CreateNSWAdd(current, one) : builder.CreateNUWAdd(current, one);
}

void BodyLowerer::endLoop() {
    const OpenLoop open = loops.back();
    loops.pop_back();
    builder.CreateBr(open.next);
    if (open.isList) {
        enter(open.next);
        llvm::Value* position = builder.CreateLoad(open.variableType, open.forVariable);
        builder.CreateStore(builder.CreateNUWAdd(position, builder.getInt64(1)), open.forVariable);
        builder.CreateBr(open.header);
    } else if (open.isFor) {
        enter(open.next);
        llvm::Value* current = builder.CreateLoad(open.variableType, open.forVariable);
        llvm::BasicBlock* step = newBlock("stepOn");
        builder.CreateCondBr(builder.CreateICmpEQ(current, open.last), open.exit, step);
        enter(step);
        builder.CreateStore(stepOn(open, current), open.forVariable);
        builder.CreateBr(open.header);
    }
    enter(open.exit);
}

void BodyLowerer::startShortCircuit(llvm::Value* left, bool isOr) {
    llvm::BasicBlock* right = newBlock(isOr ? "orRight" : "andRight");
    shortCircuits.push_back({.decided = builder.GetInsertBlock(), .end = newBlock("endLogic"), .isOr = isOr});
    OpenShortCircuit& open = shortCircuits.back();
    // Lists only the right side uses need a block of their own to be freed in when it is skipped.
    const bool frees = freesWhenSkipped(current);
    llvm::BasicBlock* skipped = frees ? newBlock("rightSkipped") : open.end;
    builder.CreateCondBr(left, isOr ? skipped : right, isOr ? right : skipped);
    if (frees) {
        enter(skipped);
        freeLists(lastUses.whenSkipped, current);
        open.decided = builder.GetInsertBlock();
        builder.CreateBr(open.end);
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

void BodyLowerer::startChoice(llvm::Value* condition) {
    llvm::BasicBlock* first = newBlock("firstValue");
    choices.push_back({.second = newBlock("secondValue"), .end = newBlock("endChoice")});
    builder.CreateCondBr(condition, first, choices.back().second);
    enter(first);
}

void BodyLowerer::startSecondValue() {
    choices.back().firstEnd = builder.GetInsertBlock();
    enter(choices.back().second);
}

// The second value is done; the first still has to become the type they share.
void BodyLowerer::goOnWithFirstValue() {
    OpenChoice& open = choices.back();
    open.secondEnd = builder.GetInsertBlock();
    builder.CreateBr(open.end);
    builder.SetInsertPoint(open.firstEnd);
}

llvm::Value* BodyLowerer::endChoice(llvm::Value* first, llvm::Value* second) {
    const OpenChoice open = choices.back();
    choices.pop_back();
    llvm::BasicBlock* firstEnd = builder.GetInsertBlock();
    builder.CreateBr(open.end);
    enter(open.end);
    llvm::PHINode* chosen = builder.CreatePHI(first->getType(), 2);
    chosen->addIncoming(first, firstEnd);
    chosen->addIncoming(second, open.secondEnd);
    return chosen;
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
    return values[instruction];
}

llvm::Value* BodyLowerer::slotOf(std::uint32_t local) {
    llvm::Value* picked = pickedSlots[local];
    return picked ? builder.CreateLoad(builder.getPtrTy(), picked) : slots[local];
}

// Where the local lies, for the look its name is after the `if`s whose branch this is.
void BodyLowerer::pick(std::uint32_t local) {
    const auto pickedAs = [&](program::LocalId from) { return function.locals[from].pickedAs; };
    const program::LocalId storage = function.locals[program::LocalId{.value = local}].storage;
    for (std::optional<program::LocalId> into = pickedAs(storage); into; into = pickedAs(*into)) {
        builder.CreateStore(slots[local], pickedSlots[into->value]);
        if (const auto branch = pickedBranches.find(into->value); branch != pickedBranches.end()) {
            builder.CreateStore(builder.getInt32(storage.value), branch->second);
        }
    }
}

// The address of a part of a local, its path in Program::paths.
llvm::Value* BodyLowerer::placeOf(std::uint32_t local, std::uint32_t path) {
    return partPlace(slotOf(local), local, path);
}

// The same part in another place holding what the local does.
llvm::Value* BodyLowerer::partPlace(llvm::Value* place, std::uint32_t local, std::uint32_t path) {
    std::vector<llvm::Value*> steps = {builder.getInt32(0)};
    const Type whole = function.locals[program::LocalId{.value = local}].type;
    Type type = whole;
    for (std::uint32_t step = 0; step < parts.program.paths[path]; ++step) {
        const std::uint32_t part = parts.program.paths[path + 1 + step];
        steps.push_back(builder.getInt32(parts.types.field(type, part)));
        type = parts.program.types.shape(type).parts[part];
    }
    return builder.CreateInBoundsGEP(parts.types.of(whole), place, steps);
}

// The type of an instruction's first operand, which division shares with its second, and comparisons unless both are
// whole numbers.
Type BodyLowerer::operandType(const program::Instruction& instruction) const {
    return typeOfValue(instruction.first);
}

Type BodyLowerer::typeOfValue(std::uint32_t instruction) const {
    return function.instructions[program::InstructionId{.value = instruction}].type;
}

std::string BodyLowerer::place(base::Position at) const {
    const source::Location location = parts.files.locate(at);
    return std::format("{}:{}:{}", parts.files.name(location.file), location.line, location.column);
}

// Only calls and arithmetic carry a position; the code between keeps the last one, which no stack line points at.
// A filler has no place of its own: its code takes the call's once inlined.
void BodyLowerer::locate(base::Position at) {
    if (subprogram == nullptr) {
        return;
    }
    builder.SetCurrentDebugLocation(parts.debug.at(at, subprogram));
}

} // namespace lower
