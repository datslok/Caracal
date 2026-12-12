#include "program/last_uses.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <utility>

namespace program {

namespace {

// A list's number in its body, counted in the order the lists are made.
using Item = std::uint32_t;
constexpr Item noItem = ~Item{0};

// A set of lists as bits, so the sets two paths need are joined 64 lists at a time.
class ItemSet {
public:
    explicit ItemSet(std::size_t items) : words((items + 63) / 64) {}

    bool has(Item item) const {
        return (words[item / 64] >> (item % 64) & 1) != 0;
    }

    void add(Item item) {
        words[item / 64] |= std::uint64_t{1} << (item % 64);
    }

    void remove(Item item) {
        words[item / 64] &= ~(std::uint64_t{1} << (item % 64));
    }

    void addAll(const ItemSet& other) {
        for (std::size_t word = 0; word < words.size(); ++word) {
            words[word] |= other.words[word];
        }
    }

    // Calls `visit` with each list in this set and not in the other.
    template <typename Visit>
    void eachNotIn(const ItemSet& other, Visit visit) const {
        for (std::size_t word = 0; word < words.size(); ++word) {
            for (std::uint64_t left = words[word] & ~other.words[word]; left != 0; left &= left - 1) {
                visit(static_cast<Item>(word * 64 + static_cast<std::size_t>(__builtin_ctzll(left))));
            }
        }
    }

private:
    std::vector<std::uint64_t> words;
};

/*
 * A walk forward names the lists and notes which each loop uses; a walk back keeps the set of lists used later. A list
 * that leaves the set on a path is used last there. One used in a loop it was made outside of is used later everywhere
 * in that loop, as another round may come, so one walk back is enough however deep the loops are.
 */
class Finder {
public:
    Finder(const Program& program, const Function& function)
        : program(program), function(function), count(static_cast<std::uint32_t>(function.instructions.size())),
          live(0) {}

    LastUses find() {
        const bool any = std::ranges::any_of(
            function.instructions, [](const Instruction& instruction) { return instruction.op == Op::makeList; });
        if (!any) {
            return {};
        }
        nameLists();
        noteLoops();
        live = ItemSet(owners.size());
        for (std::uint32_t index = count; index-- > 0;) {
            stepBack(index);
        }
        sort(found.after);
        sort(found.whenSkipped);
        return inOrder();
    }

private:
    struct Found {
        std::uint32_t at;
        Item item;
    };
    // An `if`, a choice or a right side being walked back through: the lists used after it, and, once its other branch
    // has been walked, the ones used from that branch's start on.
    struct OpenBranch {
        std::uint32_t end;
        ItemSet after;
        std::optional<ItemSet> other = std::nullopt;
        std::uint32_t otherStart = 0;
        // A choice's: what turning its first value into the shared type uses.
        std::optional<ItemSet> firstEnd = std::nullopt;
    };

    const Instruction& at(std::uint32_t index) const {
        return function.instructions[InstructionId{.value = index}];
    }

    bool isList(Type type) const {
        return program.types.isList(type);
    }

    // Each list gets its number where it is first made: a variable's where it is first written, the branches of an
    // `if` that define one variable sharing it.
    void nameLists() {
        std::vector<bool> hasVariable(count);
        for (std::uint32_t index = 0; index < count; ++index) {
            if (at(index).op == Op::writeLocal) {
                hasVariable[at(index).second] = true;
            }
        }
        itemOfLocal.assign(function.locals.size(), noItem);
        itemOfValue.assign(count, noItem);
        for (std::uint32_t index = 0; index < count; ++index) {
            const Instruction& instruction = at(index);
            if (instruction.op == Op::makeList && !hasVariable[index]) {
                itemOfValue[index] = newItem({.made = {.value = index}}, index);
            } else if (instruction.op == Op::writeLocal && isList(at(instruction.second).type)) {
                const LocalId storage = function.locals[LocalId{.value = instruction.first}].storage;
                if (itemOfLocal[storage.value] == noItem) {
                    itemOfLocal[storage.value] = newItem({.local = storage}, index);
                }
            } else if (instruction.op == Op::readLocal && isList(instruction.type)) {
                itemOfValue[index] = ofLocal(instruction.first);
            }
        }
    }

    Item newItem(const ListOwner& owner, std::uint32_t index) {
        owners.push_back(owner);
        madeAt.push_back(index);
        return static_cast<Item>(owners.size() - 1);
    }

    Item ofLocal(std::uint32_t local) const {
        return itemOfLocal[function.locals[LocalId{.value = local}].storage.value];
    }

    // The list an instruction uses, if any. Every Op is named, so a new one can't be left out in silence: its list
    // would be freed while still used.
    Item usedBy(std::uint32_t index) const {
        const Instruction& instruction = at(index);
        switch (instruction.op) {
        case Op::readLocal:
            return itemOfValue[index];
        case Op::listLength:
        case Op::listElement:
        case Op::setListElement:
        case Op::print:
            return itemOfValue[instruction.first];
        case Op::forStart:
            return itemOfValue[instruction.second];
        case Op::appendToList:
        case Op::reserveList:
        case Op::clearList:
        case Op::shrinkList:
            return ofLocal(instruction.first);
        // Take no list, as the checker doesn't let one go there yet (`listNotBuiltYet`).
        case Op::integer:
        case Op::decimal:
        case Op::writeLocal:
        case Op::readPlace:
        case Op::writePlace:
        case Op::addressOf:
        case Op::add:
        case Op::subtract:
        case Op::multiply:
        case Op::divide:
        case Op::floorDivide:
        case Op::remainder:
        case Op::power:
        case Op::negate:
        case Op::convert:
        case Op::equal:
        case Op::notEqual:
        case Op::less:
        case Op::lessEqual:
        case Op::greater:
        case Op::greaterEqual:
        case Op::logicalNot:
        case Op::andStart:
        case Op::orStart:
        case Op::shortCircuitEnd:
        case Op::choiceStart:
        case Op::choiceElse:
        case Op::choiceFirst:
        case Op::choiceEnd:
        case Op::call:
        case Op::checkHolds:
        case Op::printOption:
        case Op::maths:
        case Op::makeInterval:
        case Op::inInterval:
        case Op::makeRange:
        case Op::inRange:
        case Op::makeTuple:
        case Op::tuplePart:
        case Op::makeList:
        case Op::ifStart:
        case Op::elseStart:
        case Op::ifEnd:
        case Op::loopStart:
        case Op::exitUnless:
        case Op::loopEnd:
        case Op::breakLoop:
        case Op::continueLoop:
        case Op::returnValue:
            return noItem;
        }
        return noItem;
    }

    // The lists each loop uses that were made before it, by the loop's end, a list looped over among them. A use goes
    // out through the open loops until one already has it, as that one's outer loops then have it too.
    void noteLoops() {
        struct OpenLoop {
            std::uint32_t start;
            ItemSet used;
        };
        std::vector<OpenLoop> open;
        for (std::uint32_t index = 0; index < count; ++index) {
            const Op op = at(index).op;
            if (op == Op::loopStart || op == Op::forStart) {
                open.push_back({.start = index, .used = ItemSet(owners.size())});
            }
            if (const Item item = usedBy(index); item != noItem) {
                for (std::size_t loop = open.size(); loop-- > 0;) {
                    if (madeAt[item] > open[loop].start || open[loop].used.has(item)) {
                        break;
                    }
                    open[loop].used.add(item);
                }
            }
            if (op == Op::loopEnd) {
                usedInLoop.push_back(std::move(open.back().used));
                open.pop_back();
            }
        }
    }

    void stepBack(std::uint32_t index) {
        const Instruction& instruction = at(index);
        switch (instruction.op) {
        case Op::ifEnd:
        case Op::shortCircuitEnd:
        case Op::choiceEnd:
            branches.push_back({.end = index, .after = live});
            return;
        case Op::elseStart:
        case Op::choiceElse:
            branches.back().other = live;
            branches.back().otherStart = index;
            live = instruction.op == Op::choiceElse ? *branches.back().firstEnd : branches.back().after;
            return;
        case Op::choiceFirst:
            branches.back().firstEnd = live;
            live = branches.back().after;
            return;
        case Op::ifStart:
        case Op::choiceStart:
        case Op::andStart:
        case Op::orStart:
            startBranch(index);
            return;
        case Op::loopEnd:
            endLoop(index);
            return;
        case Op::breakLoop:
        case Op::continueLoop:
            live = loops.back();
            return;
        case Op::exitUnless:
            enterBody(index);
            return;
        case Op::forStart:
            enterBody(index);
            loops.pop_back();
            return;
        case Op::loopStart:
            loops.pop_back();
            return;
        case Op::returnValue:
            live = ItemSet(owners.size());
            return;
        case Op::writeLocal:
            if (const Item item = isList(at(instruction.second).type) ? ofLocal(instruction.first) : noItem;
                item != noItem) {
                make(index, item);
            }
            return;
        case Op::makeList:
            if (itemOfValue[index] != noItem) {
                make(index, itemOfValue[index]);
            }
            return;
        default:
            if (const Item item = usedBy(index); item != noItem && !live.has(item)) {
                found.after.push_back({.at = index, .item = item});
                live.add(item);
            }
            return;
        }
    }

    // One never used is done with as soon as it is made.
    void make(std::uint32_t index, Item item) {
        if (!live.has(item)) {
            found.after.push_back({.at = index, .item = item});
        }
        live.remove(item);
    }

    // Where the two ways part, a list only one of them uses later is done with at the other's start.
    void startBranch(std::uint32_t index) {
        OpenBranch open = std::move(branches.back());
        branches.pop_back();
        const ItemSet& other = open.other ? *open.other : open.after;
        note(found.after, index, other, live);
        if (open.other) {
            note(found.after, open.otherStart, live, other);
        } else {
            note(found.whenSkipped, at(index).op == Op::ifStart ? open.end : index, live, other);
        }
        live.addAll(other);
    }

    // After the loop, what only its rounds used is done with, whether it ended by itself or at a `break`.
    void endLoop(std::uint32_t index) {
        const ItemSet& used = usedInLoop.back();
        note(found.after, index, used, live);
        live.addAll(used);
        usedInLoop.pop_back();
        loops.push_back(live);
    }

    // A body that always returns never comes round, so on the way in it is done with the lists only later rounds or
    // the code after the loop would use.
    void enterBody(std::uint32_t index) {
        note(found.after, index, loops.back(), live);
        live = loops.back();
    }

    static void note(std::vector<Found>& to, std::uint32_t index, const ItemSet& usedLater, const ItemSet& here) {
        usedLater.eachNotIn(here, [&](Item item) { to.push_back({.at = index, .item = item}); });
    }

    static void sort(std::vector<Found>& places) {
        std::ranges::sort(places, {}, [](const Found& place) { return std::tuple(place.at, place.item); });
    }

    LastUses inOrder() const {
        const auto named = [&](const std::vector<Found>& places) {
            std::vector<LastUse> result;
            result.reserve(places.size());
            for (const Found& place : places) {
                result.push_back({.at = {.value = place.at}, .owner = owners[place.item]});
            }
            return result;
        };
        return {.after = named(found.after), .whenSkipped = named(found.whenSkipped)};
    }

    const Program& program;
    const Function& function;
    const std::uint32_t count;
    std::vector<ListOwner> owners;
    std::vector<std::uint32_t> madeAt;
    std::vector<Item> itemOfLocal;
    // Of a value that is a list: the list it is.
    std::vector<Item> itemOfValue;
    // By each loop's end, in order, so the walk back takes them from the back.
    std::vector<ItemSet> usedInLoop;
    ItemSet live;
    std::vector<OpenBranch> branches;
    // The lists used later at the start of each open loop's rounds, and so at a `continue` and a `break`.
    std::vector<ItemSet> loops;
    struct {
        std::vector<Found> after;
        std::vector<Found> whenSkipped;
    } found;
};

} // namespace

LastUses findLastUses(const Program& program, const Function& function) {
    return Finder(program, function).find();
}

} // namespace program
