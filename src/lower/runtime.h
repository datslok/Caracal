#pragma once

#include "lower/windows_calls.h"
#include "program/program.h"

#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Module.h>

#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lower {

// How a program stopped by a run-time error ends: a bug, told apart from an expected failure (the user's choice,
// docs/design/errors.md).
inline constexpr std::uint32_t runtimeErrorExitCode = 101;

// How a program that leaked ends, after its leak report: finished, but with a bug (the user's choice,
// docs/design/heap.md).
inline constexpr std::uint32_t leakExitCode = 102;

// How every run-time error's message starts (docs/design/errors.md).
inline constexpr std::string_view errorStart = "error at run time: ";

/*
 * The code every program may need beyond its own lines: printing, and stopping with a run-time error. Each piece is
 * LLVM code of our own (no C library, docs/design/building.md), defined the first time a program uses it.
 */
class Runtime {
public:
    Runtime(llvm::Module& module, WindowsCalls& windows, bool checkedHeap, bool leakStacks)
        : module(module), windows(windows), checkedHeap(checkedHeap), leakStacks(leakStacks) {}

    // Prints a whole number, widened to an i64, and a line's end if asked; unsigned, its bits read as a u64.
    void printInteger(llvm::IRBuilder<>& builder, llvm::Value* number, bool isSigned, bool lineEnd);

    // Prints an f64 or f32 as docs/design/numbers.md decides (`3.0`, `1e16`, `inf`), and a line's end if asked.
    void printDecimal(llvm::IRBuilder<>& builder, llvm::Value* number, program::Type type, bool lineEnd);

    // Prints text fixed while compiling, such as a tuple's `(` and `, `.
    void printText(llvm::IRBuilder<>& builder, std::string_view bytes);

    // Prints a bool as written, `true` or `false` (docs/design/names.md), and a line's end if asked.
    void printBool(llvm::IRBuilder<>& builder, llvm::Value* value, bool lineEnd);

    // Prints a number (a whole one widened to an i64) or a bool by `print`'s options, i64s or null for none, and the
    // ending character, 0 for none: one write (the runtime's caracalSignedCell and its kin).
    void printCell(llvm::IRBuilder<>& builder, llvm::Value* value, program::Type type, llvm::Value* decimals,
                   llvm::Value* width, char ending);

    // A list to print: its elements, `elementBytes` apart, `print`'s `decimals` (an i64) and `all` (an i1), null for
    // none, and the ending character, 0 for none.
    struct PrintedList {
        llvm::Value* elements;
        llvm::Value* length;
        std::uint64_t elementBytes;
        llvm::Value* decimals;
        llvm::Value* all;
        char ending;
    };
    // Prints a list of numbers or bools (src/runtime/print_list.h).
    void printList(llvm::IRBuilder<>& builder, const PrintedList& list, program::Type elementType);
    // Prints a list of tuples or structs, each gathered by the function (src/runtime/print_rows.h).
    void printRows(llvm::IRBuilder<>& builder, const PrintedList& list, llvm::Function* gatherElement);
    // Prints one tuple or struct holding a list, gathered by the function (src/runtime/print_rows.h).
    struct PrintedWhole {
        llvm::Value* decimals;
        llvm::Value* all;
        char ending;
    };
    void printGathered(llvm::IRBuilder<>& builder, llvm::Value* address, llvm::Function* gather,
                       const PrintedWhole& printed);
    // Prints a list of lists of numbers, its columns lined up if `aligned`, an i1 (src/runtime/print_aligned.h).
    void printAligned(llvm::IRBuilder<>& builder, const PrintedList& list, llvm::Value* aligned,
                      llvm::Function* gatherRow);
    // Gathers a list inside a printed one, on one line.
    void gatherList(llvm::IRBuilder<>& builder, llvm::Value* gathered, const PrintedList& list,
                    llvm::Function* gatherElement);
    // Gathers text fixed while compiling, or a number (a whole one widened to an i64) or a bool as a byte, into a
    // printed list's text; `decimals` an i32, or null for none.
    void gatherText(llvm::IRBuilder<>& builder, llvm::Value* gathered, std::string_view bytes);
    void gatherValue(llvm::IRBuilder<>& builder, llvm::Value* gathered, llvm::Value* value, program::Type type,
                     llvm::Value* decimals);

    // Python's `//` and `%` on decimals, from the runtime's C++ (docs/architecture/runtime.md).
    llvm::Value* floorDivideDecimal(llvm::IRBuilder<>& builder, llvm::Value* left, llvm::Value* right);
    llvm::Value* remainderDecimal(llvm::IRBuilder<>& builder, llvm::Value* left, llvm::Value* right);

    // A whole number to a whole power, both widened to an i64, the exponent at least 0 (docs/design/powers.md): the
    // power, and an i1 saying whether it fits the type. Merged as bitcode, so LLVM may inline it where it's used.
    std::pair<llvm::Value*, llvm::Value*> wholePower(llvm::IRBuilder<>& builder, llvm::Value* number,
                                                     llvm::Value* exponent, program::Type type);

    // The same inside `wrap(...)`: the power mod 2^64, an i64.
    llvm::Value* wrappedPower(llvm::IRBuilder<>& builder, llvm::Value* number, llvm::Value* exponent);

    // A decimal to a decimal power of its type, correctly rounded by LLVM libc (docs/design/powers.md).
    llvm::Value* decimalPower(llvm::IRBuilder<>& builder, llvm::Value* number, llvm::Value* exponent);
    // A decimal to a whole power widened to an i64, read as unsigned or signed: an odd one past what the decimal
    // holds exactly still gives a negative base its sign (the user's rule).
    llvm::Value* wholeExponentPower(llvm::IRBuilder<>& builder, llvm::Value* number, llvm::Value* exponent,
                                    bool unsignedExponent);
    // The same by repeated squaring, quick but maybe a few last digits off (`fastPower`, docs/design/maths.md).
    llvm::Value* fastPower(llvm::IRBuilder<>& builder, llvm::Value* number, llvm::Value* exponent,
                           bool unsignedExponent);

    // A 64-bit whole number against an f64 by their true values: an i32 holding one of runtime.h's orders.
    llvm::Value* compareWholeDecimal(llvm::IRBuilder<>& builder, llvm::Value* whole, llvm::Value* decimal,
                                     bool isUnsigned);

    // Whether `op`, sameNumbers, lessNumbers or lessEqualNumbers, holds for every pair of two lists' `count` elements
    // at `left` and `right`, of the type `element`: a number, or for sameNumbers a bool.
    llvm::Value* compareNumbers(llvm::IRBuilder<>& builder, program::Op op, program::Type element, llvm::Value* left,
                                llvm::Value* right, llvm::Value* count);

    // desktop_window.cpp: a call of a program::windowFunctions row; and Windows' calls for it, as the runtime's
    // DesktopCalls (src/runtime/desktop_window.h).
    llvm::Value* callWindowFunction(llvm::IRBuilder<>& builder, const std::string& name, llvm::Type* gives,
                                    const std::vector<llvm::Value*>& arguments);
    llvm::Value* desktopCalls(llvm::IRBuilder<>& builder);
    // Says that an animation was closed before its end, and ends the program: no error, so exit code 0. It ends the
    // block it is called in.
    void stopClosed(llvm::IRBuilder<>& builder);

    // Merges in the runtime's C++ functions the program calls, once every body is lowered. Only those and what they
    // use come in, so a program pays for what it calls.
    void mergeLibrary();

    // Stop the program: "error at run time: …", the place (`file:line:column`) and the call stack, exit code 101.
    // Each ends the block it is called in. Numbers come widened to an i64, as printInteger takes them.
    void overflow(llvm::IRBuilder<>& builder, llvm::Value* left, std::string_view operatorText, llvm::Value* right,
                  program::Type type, std::string_view place);
    // "… 3 ^ 40 doesn't fit in i64", the exponent read with its own type's sign.
    void powerOverflow(llvm::IRBuilder<>& builder, llvm::Value* number, llvm::Value* exponent, bool exponentIsSigned,
                       program::Type type, std::string_view place);
    // "… 2 ^ -3 isn't a whole number; make the base a decimal".
    void printOptionOutside(llvm::IRBuilder<>& builder, llvm::Value* value, bool isSigned, program::PrintOption option,
                            std::string_view place);
    void negativePower(llvm::IRBuilder<>& builder, llvm::Value* number, llvm::Value* exponent, program::Type type,
                       std::string_view place);
    void negationOverflow(llvm::IRBuilder<>& builder, llvm::Value* number, program::Type type, std::string_view place);
    // "… 300 doesn't fit in u8", a conversion's value read with its own type's sign.
    void conversionOverflow(llvm::IRBuilder<>& builder, llvm::Value* number, bool isSigned, program::Type type,
                            std::string_view place);
    // Correctly rounded by LLVM libc (docs/design/maths.md), in the decimal's own type.
    llvm::Value* sine(llvm::IRBuilder<>& builder, llvm::Value* number);
    llvm::Value* cosine(llvm::IRBuilder<>& builder, llvm::Value* number);
    // "… 1e30 doesn't fit in i64", a decimal of its own type made whole (docs/design/maths.md).
    void decimalDoesntFit(llvm::IRBuilder<>& builder, llvm::Value* number, program::Type decimalType,
                          program::Type type, std::string_view place);
    // "… can't clamp to an empty interval, 10 .. 3", each end in its own type, a whole one widened to an i64; the
    // interval's form from its two flags.
    void emptyClamp(llvm::IRBuilder<>& builder, llvm::Value* start, llvm::Value* end, program::Type element,
                    llvm::Value* openStart, llvm::Value* openEnd, std::string_view place);
    void divisionByZero(llvm::IRBuilder<>& builder, std::string_view place);
    // "… a range's step can't be 0".
    void zeroStep(llvm::IRBuilder<>& builder, std::string_view place);
    // "… index 5 is out of range for a list of length 3", the index widened to an i64 and read with its own sign.
    void indexOutOfRange(llvm::IRBuilder<>& builder, llvm::Value* index, bool isSigned, llvm::Value* length,
                         std::string_view place);
    // "… slice 7 .. 6 is out of range for a list of length 5", the ends widened to i64s and read with their sign.
    void windowOutOfRange(llvm::IRBuilder<>& builder, llvm::Value* start, llvm::Value* end, bool isSigned,
                          llvm::Value* openStart, llvm::Value* openEnd, llvm::Value* length, std::string_view place);
    // "… the slice holds 3 elements, but the list written in has 2", both i64s.
    void windowLengthMismatch(llvm::IRBuilder<>& builder, llvm::Value* windowLength, llvm::Value* givenLength,
                              std::string_view place);
    // "… `xs` has 2 elements, but `ys` has 3", both i64s, the texts around them as the check says.
    void lengthsDiffer(llvm::IRBuilder<>& builder, std::string_view before, llvm::Value* left, std::string_view between,
                       llvm::Value* right, std::string_view place);
    // "… the animation's `plot` gave 3 points, then 2", both i64s.
    void pointsDiffer(llvm::IRBuilder<>& builder, llvm::Value* before, llvm::Value* now, std::string_view place);
    // "… `xs` and `ys` are both empty, so `<` has nothing to compare".
    void nothingToCompare(llvm::IRBuilder<>& builder, std::string_view message, std::string_view place);
    // "… `a[1]` has 2 elements, but `b[1]` has 1", and "… `a[1]` and `b[1]` are both empty, so `<` has nothing to
    // compare": the steps to the rows and the lengths, each an i64, -1 a step past the last.
    void rowLengthsDiffer(llvm::IRBuilder<>& builder, const program::RowCheck& told,
                          const std::vector<llvm::Value*>& steps, llvm::Value* left, llvm::Value* right,
                          std::string_view place);
    void rowsEmpty(llvm::IRBuilder<>& builder, const program::RowCheck& told, const std::vector<llvm::Value*>& steps,
                   std::string_view place);
    // "… `reserve` takes how many elements, 0 or more, but this is -3", the count an i64.
    void negativeCount(llvm::IRBuilder<>& builder, llvm::Value* count, std::string_view place);
    // "… check failed: low <= high", the struct's condition as written (docs/design/checks.md).
    void checkFailed(llvm::IRBuilder<>& builder, std::string_view condition, std::string_view place);
    // A call changing one place twice (docs/design/parameters.md), told by a whole message, or by one with an element's
    // position in it, an i64.
    void samePlace(llvm::IRBuilder<>& builder, std::string_view message, std::string_view place);
    void sameElement(llvm::IRBuilder<>& builder, std::string_view before, llvm::Value* position, std::string_view after,
                     std::string_view place);

    // At the program's start: keeps the bytes of stack back and sets up the handler that, when the stack runs out,
    // prints the run-time error and the call stack from where it broke in them (docs/design/errors.md).
    void setUpStackOverflow(llvm::IRBuilder<>& start, std::uint32_t roomBytes);

    // At the program's start, for a program with lists: its heap on ntdll's calls (heap.cpp,
    // docs/architecture/allocator.md), checked or plain as the setting says.
    void startHeap(llvm::IRBuilder<>& start);
    // A block of `bytes`, an i64, from the heap. A checked heap also gets the place that made it, for the leak report:
    // where in the source, and what is made with where, "a List[f64] made at sim.car:3:11".
    llvm::Value* allocate(llvm::IRBuilder<>& builder, llvm::Value* bytes, base::Position at,
                          const std::string& madeWhat);
    // Gives a block back with the size it was asked for with, an i64.
    void freeBlock(llvm::IRBuilder<>& builder, llvm::Value* block, llvm::Value* bytes);
    // An empty list's pointer, as it has no block: null, or for a checked heap the number of the place that made it,
    // which its first block is recorded with (runtime::emptyListPlace).
    llvm::Value* emptyListPointer(llvm::IRBuilder<>& builder, base::Position at, const std::string& madeWhat);
    // What a list's call at `place` tells the heap, for the out-of-memory message: one constant per list type and
    // place (runtime::ListNote).
    llvm::Constant* listNote(const std::string& listType, std::uint64_t elementBytes, std::string_view place);
    // Doubles the room of the full list whose three numbers are at `list`, or gives an empty one its first; a checked
    // heap's new block keeps the list's place (runtime/lists.h).
    void growList(llvm::IRBuilder<>& builder, llvm::Value* list, llvm::Constant* note);
    // Room for `count` elements in all, an i64 of 0 or more, or the smallest block holding the elements
    // (runtime/lists.h).
    void reserveList(llvm::IRBuilder<>& builder, llvm::Value* list, llvm::Value* count, llvm::Constant* note);
    void shrinkList(llvm::IRBuilder<>& builder, llvm::Value* list, llvm::Constant* note);
    // Gives the copied three numbers at `list` a block of their own, recorded by a checked heap as allocate's is.
    void copyList(llvm::IRBuilder<>& builder, llvm::Value* list, llvm::Constant* note, base::Position at,
                  const std::string& madeWhat);
    // At the program's end, for a program with lists: a checked heap's leak report. The exit code: leakExitCode if
    // anything leaked, else 0.
    llvm::Value* endHeap(llvm::IRBuilder<>& end);

private:
    // A whole number widened to an i64, with how to read it.
    struct SignedNumber {
        llvm::Value* number;
        bool isSigned;
    };
    // "… left op right" and the ending, each number read with its own sign.
    void binaryError(llvm::IRBuilder<>& builder, SignedNumber left, std::string_view operatorText, SignedNumber right,
                     std::string_view ending, std::string_view place);
    // A function of the runtime's C++, declared here and defined when the library is merged.
    llvm::Function* libraryFunction(const char* name, llvm::FunctionType* type);
    // The same for a number worked out from numbers alone, as bitcode or as machine code, which lld links.
    llvm::Function* pureFunction(const std::string& name, llvm::FunctionType* type);
    llvm::Value* decimalCall(llvm::IRBuilder<>& builder, const char* name, llvm::Value* left, llvm::Value* right);
    llvm::Value* decimalCall(llvm::IRBuilder<>& builder, const char* name, llvm::Value* number);
    llvm::Value* wholeExponentCall(llvm::IRBuilder<>& builder, const char* name, llvm::Value* number,
                                   llvm::Value* exponent);
    llvm::Function* writeInteger();
    llvm::Function* writeDecimal(program::Type type);
    llvm::Function* defineWriteInteger();
    // A run-time error whose message holds no numbers, its function made on first use into `function`.
    // name(text, textLength, place, placeLength), the text this error's own.
    void textError(llvm::IRBuilder<>& builder, llvm::Function*& function, const char* name, std::string_view start,
                   std::string_view message, std::string_view place);
    void plainError(llvm::IRBuilder<>& builder, llvm::Function*& function, const char* name, std::string_view message,
                    std::string_view place);
    // caracal.write and the runtime function's kind: a buffer it lays the cell out in, then one write.
    llvm::Function* cellWriter(const std::string& kind, llvm::ArrayRef<llvm::Type*> parameters);
    // A run-time error's function: cold, never returning, defined by its body.
    llvm::Function* errorFunction(const char* name, llvm::ArrayRef<llvm::Type*> parameters);
    std::pair<llvm::Value*, llvm::Value*> intervalForm(llvm::IRBuilder<>& builder, llvm::Value* openStart,
                                                       llvm::Value* openEnd);
    // Text kept in the program, each distinct text once.
    llvm::Constant* text(std::string_view bytes);
    void writeText(llvm::IRBuilder<>& builder, std::string_view bytes);
    void writeText(llvm::IRBuilder<>& builder, llvm::Value* bytes, llvm::Value* length);
    void stop(llvm::IRBuilder<>& builder);
    // " --> " and the place, then the call stack, by the runtime's C++ from the program's stack table.
    void printStack(llvm::IRBuilder<>& builder, llvm::Value* place, llvm::Value* placeLength);
    // What the printer needs in either case: the table, the image's base, Windows' walking calls and the writer.
    std::vector<llvm::Value*> stackPrinting(llvm::IRBuilder<>& builder);
    // A function of the runtime's machine code, declared here and linked by lld (docs/architecture/runtime.md).
    llvm::Function* machineCodeFunction(const char* name, llvm::FunctionType* type);
    // A call of one giving nothing back, its parameters the arguments' types.
    void callMachineCode(llvm::IRBuilder<>& builder, const std::string& name,
                         const std::vector<llvm::Value*>& arguments);
    // caracal.stackOverflow(exceptionPointers): Windows' vectored handler, the error for a stack overflow, any other
    // exception passed on.
    llvm::Function* defineStackOverflowHandler();
    // caracal.writeError(bytes, length): to standard error, for the runtime's C++ to call.
    llvm::Function* errorWriter();
    void writeSteps(llvm::IRBuilder<>& builder, std::string_view before, const std::vector<llvm::Value*>& steps);
    void writeCount(llvm::IRBuilder<>& builder, llvm::Value* count, std::string_view counted);
    // caracal.writeOutput(bytes, length): to standard output, for the runtime's C++ to call.
    llvm::Function* outputWriter();
    void callError(llvm::IRBuilder<>& builder, llvm::Function* function, std::vector<llvm::Value*> arguments,
                   std::string_view place);

    // heap.cpp: caracal.heap, the program's one Heap; and what the heap calls when the system has no more memory, or
    // when its checks find a bug in Caracal.
    llvm::GlobalVariable* heap();
    llvm::Function* defineOutOfMemory();
    llvm::Function* defineHeapBroken();
    // With leakStacks: from the start, each block the heap makes keeps the calls that made it.
    void traceStacks(llvm::IRBuilder<>& start);
    // caracal.leakPlaces: every place's number and text in the report's order (src/runtime/leak_report.h).
    llvm::GlobalVariable* defineLeakPlaces();
    // The number of the place that made a block, given the first time the place is asked for.
    std::uint32_t leakPlace(base::Position at, const std::string& madeWhat);

    llvm::Module& module;
    WindowsCalls& windows;
    bool checkedHeap;
    // With checkedHeap: each block keeps the calls that made it, for the leak report.
    bool leakStacks;
    bool usesLibrary = false;
    llvm::Function* integerWriter = nullptr;
    llvm::Function* decimalWriter = nullptr;
    llvm::Function* f32Writer = nullptr;
    llvm::Function* binaryErrorFunction = nullptr;
    llvm::Function* negationError = nullptr;
    llvm::Function* conversionError = nullptr;
    // caracal.decimalDoesntFit, one for each decimal type, as its writer is.
    llvm::Function* decimalError = nullptr;
    llvm::Function* f32Error = nullptr;
    // caracal.emptyClamp, one for whole ends and one for each decimal type.
    llvm::Function* emptyClampWhole = nullptr;
    llvm::Function* emptyClampDecimal = nullptr;
    llvm::Function* emptyClampF32 = nullptr;
    llvm::Function* divisionError = nullptr;
    llvm::Function* zeroStepError = nullptr;
    llvm::Function* checkError = nullptr;
    llvm::Function* placeError = nullptr;
    llvm::Function* elementError = nullptr;
    llvm::Function* indexError = nullptr;
    llvm::Function* windowError = nullptr;
    llvm::Function* windowLengthError = nullptr;
    llvm::Function* lengthsError = nullptr;
    llvm::Function* pointsError = nullptr;
    llvm::Function* emptyError = nullptr;
    llvm::Function* stepWriter = nullptr;
    llvm::Function* rowLengthsEnd = nullptr;
    llvm::Function* rowsEmptyEnd = nullptr;
    llvm::Function* countError = nullptr;
    llvm::Function* errorTextWriter = nullptr;
    llvm::Function* outputTextWriter = nullptr;
    // By the runtime function's kind, `SignedCell`; only looked up, as the texts are.
    std::map<std::string, llvm::Function*> cellWriters;
    // Ordered by text, but only looked up: the program's layout follows the order of first use (rule 9).
    std::map<std::string, llvm::GlobalVariable*, std::less<>> texts;
    // The places that make a checked heap's blocks, each numbered on first use; ordered by where in the source, then
    // by what is made there, which is the leak report's order (docs/design/heap.md).
    std::map<std::pair<base::Position, std::string>, std::uint32_t> leakPlaces;
    // Each list note made, by list type and place.
    std::map<std::pair<std::string, std::string>, llvm::Constant*> listNotes;
};

} // namespace lower
