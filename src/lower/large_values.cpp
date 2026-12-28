#include "lower/large_values.h"

#include "program/operands.h"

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
        noteLooks();
        changes.resize(function.locals.size());
        for (std::uint32_t index = 0; index < count; ++index) {
            noteChanges(index);
        }
        for (std::uint32_t index = 0; index < count; ++index) {
            const Instruction& instruction = at(index);
            const bool reads =
                instruction.op == Op::readLocal || instruction.op == Op::readPlace || instruction.op == Op::listElement;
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

    // A large part or chosen value is an address inside what it came from, which must last as long.
    void noteUses(std::uint32_t index) {
        const Instruction& instruction = at(index);
        const bool handsOn = instruction.op == Op::tuplePart || instruction.op == Op::choiceEnd;
        const std::uint32_t until = handsOn && types.isLarge(instruction.type) ? found.lastUse[index] : index;
        eachOperand(program, instruction, [&](std::uint32_t operand) { use(operand, until); });
    }

    const program::Function& called(const Instruction& call) const {
        return program.functions[program::FunctionId{.value = call.first}];
    }

    // Joins each look with the variable it lies in, and a look picked by an `if` with every branch's, so a change by
    // any of their names is found by the others. All before the changes, as a later `if` may join two variables.
    void noteLooks() {
        joinedTo.resize(function.locals.size());
        std::ranges::iota(joinedTo, 0U);
        isInside.assign(function.locals.size(), false);
        for (std::uint32_t index = 0; index < function.instructions.size(); ++index) {
            const Instruction& instruction = at(index);
            if (instruction.op == Op::lookAtResult || instruction.op == Op::lookAtHolder) {
                noteGiven(instruction);
                continue;
            }
            if (namesWindow(instruction)) {
                if (at(instruction.second).op == Op::call) {
                    noteGiven(instruction);
                    continue;
                }
                if (const std::optional<std::uint32_t> list = variableOf(instruction.second)) {
                    join(instruction.first, *list);
                    isInside[instruction.first] = true;
                }
                continue;
            }
            const bool isElement = instruction.op == Op::lookAtElement ||
                                   (instruction.op == Op::forStart &&
                                    function.locals[program::LocalId{.value = instruction.first}].isLook);
            if (!isElement && instruction.op != Op::lookAtPart) {
                continue;
            }
            const std::optional<std::uint32_t> variable =
                isElement ? variableOf(instruction.second) : std::optional(storageOf(instruction.second));
            if (variable) {
                join(instruction.first, *variable);
                isInside[instruction.first] = true;
            }
        }
        for (std::uint32_t index = 0; index < function.locals.size(); ++index) {
            if (const auto picked = function.locals[program::LocalId{.value = index}].pickedAs) {
                join(index, picked->value);
                isInside[picked->value] = true;
            }
        }
    }

    // A window's three numbers kept, or those of a list a call may have been given, which changes no element; its
    // elements lie in its list. A list read by its name is only looked at: one moved is a `takeLocal`.
    bool namesWindow(const Instruction& instruction) const {
        if (instruction.op != Op::writeLocal) {
            return false;
        }
        const Instruction& value = at(instruction.second);
        return value.op == Op::listWindow ||
               (program.types.isList(value.type) &&
                (value.op == Op::readLocal || (value.op == Op::call && !called(value).looksInto.empty())));
    }

    // What a call gave back may be any argument its function gives back.
    void noteGiven(const Instruction& look) {
        const Instruction& call = at(look.second);
        for (const std::uint32_t parameter : called(call).looksInto) {
            const std::uint32_t argument = program.arguments[call.second + parameter].value;
            const std::optional<std::uint32_t> variable =
                at(argument).op == Op::addressOf ? std::optional(storageOf(at(argument).first)) : variableOf(argument);
            if (variable) {
                join(look.first, *variable);
            }
        }
        isInside[look.first] = true;
    }

    std::uint32_t joined(std::uint32_t storage) {
        while (joinedTo[storage] != storage) {
            // Halved on the way, so a long chain is walked once.
            joinedTo[storage] = joinedTo[joinedTo[storage]];
            storage = joinedTo[storage];
        }
        return storage;
    }

    void join(std::uint32_t one, std::uint32_t other) {
        joinedTo[joined(one)] = joined(other);
    }

    void noteChanges(std::uint32_t index) {
        const Instruction& instruction = at(index);
        if (namesWindow(instruction)) {
            return;
        }
        if (instruction.op == Op::takePlace) {
            noteChange(instruction.first, path(instruction.second), index, false);
        } else if (instruction.op == Op::writeLocal || instruction.op == Op::takeLocal) {
            // A list moved away may be freed by its new variable before an element read from it is stored.
            noteChange(instruction.first, {}, index, false);
        } else if (instruction.op == Op::writePlace) {
            noteChange(instruction.first, path(instruction.third), index, false);
        } else if (instruction.op == Op::setListElement || instruction.op == Op::writeWindow ||
                   instruction.op == Op::fillWindow) {
            if (const std::optional<std::uint32_t> list = variableOf(instruction.first)) {
                noteChange(*list, {}, index, false);
            }
        } else if (instruction.op == Op::removeFromList || instruction.op == Op::moveElementDown ||
                   instruction.op == Op::cutList) {
            noteChange(instruction.first, {}, index, false);
        } else if (instruction.op == Op::appendToList) {
            // A full list moves before the new element is written, so one read from it must be a copy by then.
            noteChange(instruction.first, {}, index, true);
        } else if (instruction.op == Op::tradeWindows) {
            for (const program::InstructionId window : program.trades[instruction.first].places) {
                if (const std::optional<std::uint32_t> list = variableOf(window.value)) {
                    noteChange(*list, {}, index, false);
                }
            }
        } else if (instruction.op == Op::tradePlaces) {
            for (const program::InstructionId place : program.trades[instruction.first].places) {
                noteChange(at(place.value).first, path(at(place.value).second), index, false);
            }
        } else if (instruction.op == Op::call) {
            for (std::uint32_t argument = 0; argument < called(instruction).parameterCount; ++argument) {
                const Instruction& given = at(program.arguments[instruction.second + argument].value);
                if (given.op == Op::addressOf) {
                    noteChange(given.first, path(given.second), index, true);
                }
            }
        }
    }

    std::uint32_t storageOf(std::uint32_t local) const {
        return function.locals[program::LocalId{.value = local}].storage.value;
    }

    // The storage of the variable a list was read from, itself or as one inside it, `grid[1][0]` or `ship.points`: a
    // change anywhere in what the variable holds counts as one of it all.
    std::optional<std::uint32_t> variableOf(std::uint32_t list) const {
        while (at(list).op == Op::listElement || at(list).op == Op::tuplePart || at(list).op == Op::listWindow) {
            list = at(list).first;
        }
        const bool isRead = at(list).op == Op::readLocal || at(list).op == Op::readPlace;
        return isRead ? std::optional(storageOf(at(list).first)) : std::nullopt;
    }

    // A change through a look is one of its list, wherever in it: which element is known only as the program runs.
    void noteChange(std::uint32_t local, std::span<const std::uint32_t> path, std::uint32_t index, bool byCall) {
        const std::uint32_t storage = storageOf(local);
        changes[joined(storage)].push_back(
            {.at = index, .path = isInside[storage] ? std::span<const std::uint32_t>() : path, .byCall = byCall});
    }

    std::span<const std::uint32_t> path(std::uint32_t start) const {
        return std::span(program.paths).subspan(start + 1, program.paths[start]);
    }

    // A value is never used in an earlier round of a loop than it was made in, so the instructions between, in order,
    // are all that can run between. A store at the last use itself has read the value first.
    bool changesBeforeLastUse(std::uint32_t read) {
        const Instruction& instruction = at(read);
        const std::uint32_t last = found.lastUse[read];
        // Through a look, its path starts inside the variable, where isn't known: any change there may be one of it.
        const bool namesPath = instruction.op == Op::readPlace && !isInside[storageOf(instruction.first)];
        const std::span<const std::uint32_t> readPath =
            namesPath ? path(instruction.second) : std::span<const std::uint32_t>();
        const std::optional<std::uint32_t> variable =
            instruction.op == Op::listElement ? variableOf(read) : std::optional(storageOf(instruction.first));
        if (!variable) {
            return false;
        }
        const std::vector<Change>& all = changes[joined(*variable)];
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
    // By the one local that those joined lead to.
    std::vector<std::vector<Change>> changes;
    // By a local's storage: another it is joined with, or itself.
    std::vector<std::uint32_t> joinedTo;
    // Whether it lies inside another variable, a look.
    std::vector<bool> isInside;
};

} // namespace

LargeValues findLargeValues(const program::Program& program, const program::Function& function, Types& types) {
    return Finder(program, function, types).find();
}

} // namespace lower
