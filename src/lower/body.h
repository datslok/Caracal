#pragma once

#include "lower/debug_locations.h"
#include "lower/element_printers.h"
#include "lower/large_values.h"
#include "lower/list_freeing.h"
#include "lower/options.h"
#include "lower/runtime.h"
#include "lower/types.h"
#include "program/last_uses.h"
#include "program/program.h"
#include "program/window_functions.h"
#include "source/source_files.h"

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Intrinsics.h>

#include <map>
#include <string>
#include <vector>

namespace lower {

// What every body's lowering shares: the checked program and its names, the files for run-time errors' places, each
// function's LLVM function, the runtime, the printers of lists' elements, and the debug data's places.
struct ProgramParts {
    const program::Program& program;
    const base::Interner& names;
    const source::SourceFiles& files;
    const std::vector<llvm::Function*>& functions;
    Types& types;
    Runtime& runtime;
    ElementPrinters& elementPrinters;
    ListFreeing& listFreeing;
    DebugLocations& debug;
    const Options& options;
};

/*
 * One function's instructions into LLVM's code (docs/architecture/compiling.md), front to back with a stack of open
 * blocks, never recursing, as the instructions' block markers allow (docs/architecture/checker.md). Each local is a
 * slot in the frame, which LLVM's optimiser turns into registers, as Clang's code is.
 */
class BodyLowerer {
public:
    BodyLowerer(const ProgramParts& parts, program::FunctionId function);

    void lower();

private:
    // An open `if`: where the `else` goes, if it hasn't started, and where the branches meet.
    struct OpenIf {
        llvm::BasicBlock* otherwise;
        llvm::BasicBlock* merge;
        bool elseStarted = false;
    };
    // An open loop: where `continue` goes, and where it ends. A `for` loop also steps its variable.
    struct OpenLoop {
        llvm::BasicBlock* next;
        llvm::BasicBlock* exit;
        llvm::BasicBlock* header;
        bool isFor = false;
        bool isRange = false;
        // Over a list: `forVariable` is the counter of positions, `last` the length.
        bool isList = false;
        bool isSigned = true;
        llvm::Value* forVariable = nullptr;
        llvm::Type* variableType = nullptr;
        // The last whole number it takes, and how far each round steps: 1 up for an interval, a range's step.
        llvm::Value* last = nullptr;
        llvm::Value* stepSize = nullptr;
        llvm::Value* down = nullptr;
    };
    // An open `and` or `or`: the block that decided on the left value alone, and where the result is chosen.
    // An `if c then a else b`: where its second value starts and where the two meet; once known, the block each value's
    // code has got to.
    struct OpenChoice {
        llvm::BasicBlock* second;
        llvm::BasicBlock* end;
        llvm::BasicBlock* firstEnd = nullptr;
        llvm::BasicBlock* secondEnd = nullptr;
    };
    struct OpenShortCircuit {
        llvm::BasicBlock* decided;
        llvm::BasicBlock* end;
        bool isOr;
    };

    llvm::Value* lowerInstruction(const program::Instruction& instruction);
    llvm::Value* arithmetic(const program::Instruction& instruction);
    llvm::Value* wholeArithmetic(const program::Instruction& instruction, llvm::Value* left, llvm::Value* right);
    llvm::Value* checked(llvm::Intrinsic::ID operation, llvm::Value* left, llvm::Value* right, program::Type type,
                         std::string_view operatorText, base::Position at);
    llvm::Value* widened(llvm::Value* value, program::Type type);
    llvm::Value* wrappedFloorDivide(llvm::Value* left, llvm::Value* right, base::Position at);
    llvm::Value* roundedDown(llvm::Value* left, llvm::Value* right);
    llvm::Value* floorDivide(llvm::Value* left, llvm::Value* right, program::Type type, base::Position at);
    llvm::Value* remainder(llvm::Value* left, llvm::Value* right, base::Position at);
    llvm::Value* divide(const program::Instruction& instruction, llvm::Value* left, llvm::Value* right);
    llvm::Value* power(const program::Instruction& instruction);
    llvm::Value* decimalPower(const program::Instruction& instruction);
    // x^2, x^-1, x^0.5, x^0 and x^1 for an exponent written in the code, each equal to the correctly rounded power;
    // null for any other exponent.
    llvm::Value* exactShortcut(llvm::Value* number, llvm::Value* exponent, bool unsignedExponent);
    llvm::Value* negate(const program::Instruction& instruction);
    // A built-in maths function (lower/maths.cpp).
    llvm::Value* maths(const program::Instruction& instruction);
    // desktop_window.cpp.
    llvm::Value* windowFunction(const program::Instruction& instruction);
    // Stops the program if the instruction's one bool says so (WindowFunction::stopIfClosed, clockMoved).
    void stopAnimation(program::WindowFunction function, const program::Instruction& instruction);
    // Stops it if the instruction's two numbers of points differ (WindowFunction::samePoints).
    void stopIfPointsDiffer(const program::Instruction& instruction);
    llvm::Value* madeWhole(const program::Instruction& instruction, llvm::Value* value,
                           program::MathsFunction function);
    // The lowest and highest numbers of a type inside an interval's ends, and whether there are none.
    struct Limits {
        llvm::Value* low;
        llvm::Value* high;
        llvm::Value* empty;
    };
    llvm::Value* fastPower(llvm::Value* number, llvm::Value* exponent, program::Type exponentType);
    llvm::Value* clamp(const program::Instruction& instruction, llvm::Value* number);
    Limits wholeLimits(llvm::Value* start, llvm::Value* end, llvm::Value* openStart, llvm::Value* openEnd,
                       program::Type type);
    Limits decimalLimits(llvm::Value* start, llvm::Value* end, llvm::Value* openStart, llvm::Value* openEnd);
    // The next decimal above the value, or below it; an infinity past which there is none stays as it is.
    llvm::Value* nextDecimal(llvm::Value* value, bool up);
    llvm::Value* convert(const program::Instruction& instruction);
    llvm::Value* convertWhole(llvm::Value* value, program::Type from, program::Type to, base::Position at);
    llvm::Value* compare(const program::Instruction& instruction);
    llvm::Value* compareValues(program::Op comparison, llvm::Value* left, llvm::Value* right, program::Type leftType,
                               program::Type rightType);
    llvm::Value* inInterval(const program::Instruction& instruction);
    llvm::Value* inRange(const program::Instruction& instruction);
    static llvm::CmpInst::Predicate predicateOf(program::Op comparison, bool decimal, bool isSigned);
    llvm::Value* wholeAgainstDecimal(program::Op comparison, llvm::Value* left, llvm::Value* right,
                                     program::Type leftType, program::Type rightType);
    struct Widened {
        llvm::Value* left;
        llvm::Value* right;
        bool isSigned;
    };
    Widened widenedToHoldBoth(llvm::Value* left, llvm::Value* right, program::Type leftType, program::Type rightType);
    llvm::Value* call(const program::Instruction& instruction);
    void failIfZero(llvm::Value* divisor, base::Position at);
    // Starts the block the error's code goes in when the condition holds, and returns where to go on otherwise.
    llvm::BasicBlock* startFailure(llvm::Value* failed);
    void checkApart(const program::Instruction& instruction);
    void checkNameKept(const program::Instruction& instruction);
    // A first position and one past the last.
    struct PositionSpan {
        llvm::Value* first;
        llvm::Value* past;
    };
    PositionSpan windowSpan(std::uint32_t interval);
    llvm::Value* countIn(const PositionSpan& window);
    PositionSpan spanOf(const program::ElementsAt& at);
    llvm::Value* sharePosition(const program::ElementsAt& one, const program::ElementsAt& other);
    llvm::Value* liesThere(const program::GivenLiesAt& given, base::Position at);
    llvm::Value* sideRan(const program::SideRan& ran);
    void stopWhere(llvm::Value* meet, const program::ApartCheck& check, base::Position at);
    void checkWindowsApart(const program::Instruction& instruction);
    void tradePlaces(const program::Trade& trade);
    void tradeWindows(const program::Instruction& instruction);
    void tradeElements(const program::Trade& trade, const std::vector<std::uint32_t>& windows, llvm::Value* from,
                       llvm::Value* length);
    void exchange(const std::vector<llvm::Value*>& places, const std::vector<program::Type>& types,
                  const std::vector<std::uint32_t>& takes);
    using ArePlacesOne = llvm::function_ref<llvm::Value*(std::uint32_t, std::uint32_t)>;
    void stopWhereTradeMeets(const program::Trade& trade, ArePlacesOne areOne);
    // Where a block of elements starts, and one past its end.
    using Block = std::pair<llvm::Value*, llvm::Value*>;
    Block blockOf(std::uint32_t list);
    Block blockIn(llvm::Value* list, program::Type type, const program::ElementsAt& at);
    llvm::Value* shareElements(const Block& one, const Block& other);

    void startIf(llvm::Value* condition);
    void startElse();
    void endIf();
    void startLoop();
    void exitUnless(llvm::Value* condition);
    llvm::Value* makeInterval(const program::Instruction& instruction);
    llvm::Value* makeTuple(const program::Instruction& instruction);
    llvm::Value* makeList(const program::Instruction& instruction);
    llvm::Value* copyList(const program::Instruction& instruction);
    llvm::Value* taken(program::Type type, llvm::Value* place);
    void emptyLists(llvm::Value* place, program::Type type);
    void storeKept(std::uint32_t value, llvm::Value* place);
    llvm::Value* lyingAt(llvm::Value* place, program::Type type);
    void copyListsAt(llvm::Value* place, program::Type type, const program::Instruction& copying);
    std::string madeWhat(program::Type type, base::Position at);
    llvm::Value* elementAddress(std::uint32_t list, std::uint32_t position, base::Position at);
    llvm::Value* elementIn(llvm::Value* list, program::Type listType, std::uint32_t position, base::Position at);
    llvm::Value* listWindow(const program::Instruction& instruction);
    llvm::Value* windowOf(llvm::Value* list, program::Type listType, const PositionSpan& span);
    void writeWindow(const program::Instruction& instruction);
    void fillWindow(const program::Instruction& instruction);
    llvm::Value* compareNumbers(const program::Instruction& instruction);
    void checkLengthsMatch(const program::Instruction& instruction);
    void checkRowsMatch(const program::Instruction& instruction);
    void appendToList(const program::Instruction& instruction);
    llvm::Value* removeFromList(const program::Instruction& instruction);
    llvm::Value* movedOut(program::Type element, llvm::Value* place);
    llvm::Value* placeInList(std::uint32_t local, std::uint32_t position);
    llvm::Value* liftFromList(const program::Instruction& instruction);
    void moveElementDown(const program::Instruction& instruction);
    llvm::Value* cutList(const program::Instruction& instruction);
    void closeGap(program::Type element, llvm::Value* gap, llvm::Value* after);
    void fillGap(program::Type element, llvm::Value* gap, llvm::Value* after);
    llvm::Constant* listNote(const program::Instruction& instruction);
    llvm::Constant* listNote(program::Type listType, base::Position at);
    void reserveList(const program::Instruction& instruction);
    void clearList(const program::Instruction& instruction);
    llvm::Value* handOver(const program::Instruction& instruction);
    // Frees the lists among `uses` whose last use is the current instruction, or the one given.
    void freeLists(const std::vector<program::LastUse>& uses, std::uint32_t at);
    void freeList(const program::ListOwner& owner);
    llvm::Value* slotOfList(const program::ListOwner& owner);
    void leaveEmpty();
    void keepNameless();
    bool freesWhenSkipped(std::uint32_t at) const;
    // A value's layout: the options' values, null for one not given, and the character after it, 0 for none.
    struct PrintedAs {
        llvm::Value* decimals = nullptr;
        llvm::Value* width = nullptr;
        llvm::Value* all = nullptr;
        llvm::Value* aligned = nullptr;
        char ending = '\n';
    };
    PrintedAs printedAs(const program::Instruction& instruction);
    void print(llvm::Value* value, program::Type type, const PrintedAs& layout);
    llvm::Value* printOption(const program::Instruction& instruction);
    llvm::Value* makeRange(const program::Instruction& instruction);
    // A range's step, a whole number of any type by its true value: its size as a u64, and whether it counts down.
    struct Step {
        llvm::Value* size;
        llvm::Value* down;
    };
    Step stepOf(llvm::Value* step, program::Type stepType);
    void startFor(const program::Instruction& instruction);
    void startListFor(const program::Instruction& instruction);
    void startRangeFor(const program::Instruction& instruction, bool isSigned);
    llvm::Value* stepOn(const OpenLoop& open, llvm::Value* current);
    void endLoop();
    void startShortCircuit(llvm::Value* left, bool isOr);
    llvm::Value* endShortCircuit(llvm::Value* right);
    void startChoice(llvm::Value* condition);
    void startSecondValue();
    void goOnWithFirstValue();
    llvm::Value* endChoice(llvm::Value* first, llvm::Value* second);
    // Ends the block with a jump, a return or an error; what follows is unreachable and goes in a block of its own.
    void afterJump();
    void finish();

    // A struct or tuple holding lists that a function gives back by where it lies (program::givesPlace).
    const program::Function& calledBy(const program::Instruction& call) const;
    bool callGivesPlace(std::uint32_t instruction) const;
    llvm::Value* lyingWhere(std::uint32_t instruction);
    llvm::Value* resultPlace();
    llvm::Value* placeToReturn(std::uint32_t instruction);
    llvm::Value* valueToReturn(std::uint32_t instruction);
    llvm::Value* handOverPlace(llvm::Value* given, llvm::Value* own, program::Type type);
    // told_holders.cpp: the structs with checks around a window given back (program::Function::toldHolders).
    llvm::Value* placeForTold(const program::Function& called);
    llvm::Value* toldPart(llvm::Value* place, const program::Function& teller, program::Type holder);
    void tellInput(const program::Instruction& instruction);
    void tellHolder(const program::Instruction& instruction);
    void tellAsCall(const program::Instruction& instruction);
    llvm::Value* lookAtHolder(const program::Instruction& instruction);
    llvm::Value* liesInInput(const program::Instruction& instruction);

    bool givenByAddress(std::uint32_t local) const;
    llvm::Value* newPlace(program::Type type);
    void endPlaces();
    void store(llvm::Value* value, program::Type type, llvm::Value* address);
    llvm::Value* load(program::Type type, llvm::Value* address);
    llvm::Value* loadListPart(program::Type listType, llvm::Value* list, unsigned part);
    void storeListPart(llvm::Value* value, program::Type listType, llvm::Value* list, unsigned part);
    llvm::Value* toMemory(llvm::Value* value, program::Type type);
    llvm::Value* fromMemory(llvm::Value* value, program::Type type);
    llvm::Value* flagOf(llvm::Value* whole, unsigned index);
    llvm::Value* read(program::Type type, llvm::Value* address);
    llvm::Value* partOf(llvm::Value* whole, program::Type type, std::uint32_t part);

    llvm::BasicBlock* newBlock(const char* name);
    // Puts the block at the function's end and continues there.
    void enter(llvm::BasicBlock* block);
    llvm::Value* valueOf(std::uint32_t instruction) const;
    llvm::Value* slotOf(std::uint32_t local);
    void pick(std::uint32_t local);
    void keepForAfterBranches();
    llvm::Value* placeOf(std::uint32_t local, std::uint32_t path);
    llvm::Value* partPlace(llvm::Value* place, std::uint32_t local, std::uint32_t path);
    program::Type operandType(const program::Instruction& instruction) const;
    program::Type typeOfValue(std::uint32_t instruction) const;
    // "file:line:column", for a run-time error at the position.
    std::string place(base::Position at) const;
    // The code made from here on is at the position, in LLVM's debug data: what the call stack is named from.
    void locate(base::Position at);

    const ProgramParts& parts;
    const program::Function& function;
    llvm::Function* target;
    llvm::DISubprogram* subprogram;
    llvm::IRBuilder<> builder;
    std::vector<llvm::Value*> values;
    std::vector<llvm::Value*> slots;
    // Of a look picked by an `if` (Local::pickedAs): where its address is kept, which each branch stores.
    std::vector<llvm::Value*> pickedSlots;
    // Of one that an Op::isPicked or an Op::checkNameKept asks about: where the branch's look it lies at is kept, by
    // its local's number.
    std::map<std::uint32_t, llvm::Value*> pickedBranches;
    // Of a nameless list made on one way only and freed where both have met (LastUses::empty), by the instruction
    // making it: where it is kept, as its value isn't there on the other way.
    std::map<std::uint32_t, llvm::Value*> namelessSlots;
    // Where what a call gave lies, by the call (program::givesPlace): an argument, or the new one in its namelessSlots.
    std::map<std::uint32_t, llvm::Value*> givenPlaces;
    // Where a call told of the structs around what it gave, by the call.
    std::map<std::uint32_t, llvm::Value*> toldPlaces;
    // The call a look is the result of, by the look's local (Op::lookAtResult).
    std::map<std::uint32_t, std::uint32_t> resultOf;
    // Where a small result is kept whose place is all that is known, made when first asked for.
    llvm::Value* ownResultPlace = nullptr;
    LargeValues largeValues;
    program::LastUses lastUses;
    // 1 when a large result's place comes before the parameters.
    unsigned firstParameter;
    // The instruction being lowered.
    std::uint32_t current = 0;
    // Large values' places, by the instruction that uses each last.
    std::map<std::uint32_t, std::vector<llvm::Value*>> openPlaces;
    std::vector<OpenIf> ifs;
    std::vector<OpenLoop> loops;
    std::vector<OpenShortCircuit> shortCircuits;
    std::vector<OpenChoice> choices;
};

} // namespace lower
