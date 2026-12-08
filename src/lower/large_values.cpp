#include "lower/large_values.h"

#include <algorithm>
#include <optional>
#include <span>

namespace lower {

using program::Instruction;
using program::InstructionId;
using program::Op;

namespace {

// A variable, or a part of one, changed by an instruction.
struct Change {
    std::uint32_t at;
    std::span<const std::uint32_t> path;
    // A call changes it while the function runs, so one of its other arguments may still be read.
    bool byCall;
};

class Finder {
public:
    Finder(const program::Program& program, const program::Function& function, Types& types)
        : program(program), function(function), types(types) {}

    LargeValues find() {
        const std::uint32_t count = static_cast<std::uint32_t>(function.instructions.size());
        const bool any = std::ranges::any_of(
            function.instructions, [&](const Instruction& instruction) { return types.isLarge(instruction.type); });
        if (!any) {
            return {};
        }
        found.lastUse.resize(count);
        found.needsCopy.resize(count);
        for (std::uint32_t index = 0; index < count; ++index) {
            found.lastUse[index] = index;
        }
        // Back to front, so a part's last use is known when the value it lies in is reached.
        for (std::uint32_t index = count; index-- > 0;) {
            noteUses(index);
        }
        changes.resize(function.locals.size());
        for (std::uint32_t index = 0; index < count; ++index) {
            noteChanges(index);
        }
        for (std::uint32_t index = 0; index < count; ++index) {
            const Instruction& instruction = at(index);
            const bool reads = instruction.op == Op::readLocal || instruction.op == Op::readPlace;
            found.needsCopy[index] = reads && types.isLarge(instruction.type) && changesBeforeLastUse(index);
        }
        return std::move(found);
    }

private:
    const Instruction& at(std::uint32_t index) const {
        return function.instructions[InstructionId{.value = index}];
    }

    void use(std::uint32_t value, std::uint32_t by) {
        found.lastUse[value] = std::max(found.lastUse[value], by);
    }

    // Every instruction that takes a tuple or a struct; one added to program::Op must be added here.
    void noteUses(std::uint32_t index) {
        const Instruction& instruction = at(index);
        switch (instruction.op) {
        case Op::writeLocal:
        case Op::writePlace:
            use(instruction.second, index);
            break;
        case Op::print:
            use(instruction.first, index);
            break;
        case Op::returnValue:
            if (instruction.type != program::Type::nothing) {
                use(instruction.first, index);
            }
            break;
        case Op::tuplePart:
            // A large part is an address inside the whole, which must last as long.
            use(instruction.first, types.isLarge(instruction.type) ? found.lastUse[index] : index);
            break;
        case Op::choiceEnd:
            // A large one is the address of the value chosen, which must last as long.
            use(instruction.first, types.isLarge(instruction.type) ? found.lastUse[index] : index);
            use(instruction.second, types.isLarge(instruction.type) ? found.lastUse[index] : index);
            break;
        case Op::makeTuple:
            useArguments(instruction.first, program.types.shape(instruction.type).parts.size(), index);
            break;
        case Op::call:
            useArguments(instruction.second, called(instruction).parameterCount, index);
            break;
        default:
            break;
        }
    }

    void useArguments(std::uint32_t first, std::size_t count, std::uint32_t by) {
        for (std::size_t argument = 0; argument < count; ++argument) {
            use(program.arguments[first + argument].value, by);
        }
    }

    const program::Function& called(const Instruction& call) const {
        return program.functions[program::FunctionId{.value = call.first}];
    }

    void noteChanges(std::uint32_t index) {
        const Instruction& instruction = at(index);
        if (instruction.op == Op::writeLocal) {
            changesOf(instruction.first).push_back({.at = index, .path = {}, .byCall = false});
        } else if (instruction.op == Op::writePlace) {
            changesOf(instruction.first).push_back({.at = index, .path = path(instruction.third), .byCall = false});
        } else if (instruction.op == Op::call) {
            for (std::uint32_t argument = 0; argument < called(instruction).parameterCount; ++argument) {
                const Instruction& given = at(program.arguments[instruction.second + argument].value);
                if (given.op == Op::addressOf) {
                    changesOf(given.first).push_back({.at = index, .path = path(given.second), .byCall = true});
                }
            }
        }
    }

    // By the local whose storage it shares.
    std::vector<Change>& changesOf(std::uint32_t local) {
        return changes[function.locals[program::LocalId{.value = local}].storage.value];
    }

    std::span<const std::uint32_t> path(std::uint32_t start) const {
        return std::span(program.paths).subspan(start + 1, program.paths[start]);
    }

    // A value is never used in an earlier round of a loop than it was made in, so the instructions between, in order,
    // are all that can run between. A store at the last use itself has read the value first.
    bool changesBeforeLastUse(std::uint32_t read) {
        const Instruction& instruction = at(read);
        const std::uint32_t last = found.lastUse[read];
        const std::span<const std::uint32_t> readPath =
            instruction.op == Op::readPlace ? path(instruction.second) : std::span<const std::uint32_t>();
        const std::vector<Change>& all = changesOf(instruction.first);
        for (auto change = std::ranges::upper_bound(all, read, {}, &Change::at);
             change != all.end() && change->at <= last; ++change) {
            if ((change->at < last || change->byCall) && overlap(change->path, readPath)) {
                return true;
            }
        }
        return false;
    }

    // The same part, or one inside the other.
    static bool overlap(std::span<const std::uint32_t> left, std::span<const std::uint32_t> right) {
        const std::size_t shared = std::min(left.size(), right.size());
        return std::ranges::equal(left.first(shared), right.first(shared));
    }

    const program::Program& program;
    const program::Function& function;
    Types& types;
    LargeValues found;
    std::vector<std::vector<Change>> changes;
};

} // namespace

LargeValues findLargeValues(const program::Program& program, const program::Function& function, Types& types) {
    return Finder(program, function, types).find();
}

} // namespace lower
