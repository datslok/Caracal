#include "program/last_uses.h"

#include "program/operands.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <utility>

namespace program {

namespace {

// A list's number in its body, counted in the order the lists are made. A tuple or struct holding lists counts as one,
// its lists made, moved and freed with it (TypeTable::holdsList).
using Item = std::uint32_t;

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

    // Takes out the lists from `first` up to but not `end`, calling `visit` with each that was in.
    template <typename Visit>
    void takeOut(Item first, Item end, Visit visit) {
        for (std::size_t word = first / 64; word * 64 < end; ++word) {
            for (std::uint64_t left = words[word]; left != 0; left &= left - 1) {
                const Item item = static_cast<Item>(word * 64 + static_cast<std::size_t>(__builtin_ctzll(left)));
                if (item >= first && item < end) {
                    remove(item);
                    visit(item);
                }
            }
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
 * A walk forward names the lists, a variable one name whatever list it holds; a walk back keeps the set of those whose
 * list is used later. A list that leaves the set on a path is used last there, and `=` gives its variable a new one, so
 * before it the old one is in no set. What a loop's next round needs is found by a walk back of its own before
 * (noteLoops), so two are enough however deep the loops are.
 */
class Finder {
public:
    Finder(const Program& program, const Function& function)
        : program(program), function(function), count(static_cast<std::uint32_t>(function.instructions.size())),
          live(0) {}

    LastUses find() {
        // A list kept from the caller is the function's own as if made here.
        const bool any = std::ranges::contains(function.keeps, true) ||
                         std::ranges::any_of(function.instructions,
                                             [this](const Instruction& instruction) { return makes(instruction); });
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
        sort(found.empty);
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

    bool holdsList(Type type) const {
        return program.types.holdsList(type);
    }

    // Whether the instruction's value is a new list, or holds some, which nothing owns yet.
    bool makes(const Instruction& instruction) const {
        switch (instruction.op) {
        case Op::makeList:
        case Op::copyList:
        case Op::removeFromList:
        case Op::liftFromList:
        case Op::cutList:
        case Op::call:
            return holdsList(instruction.type);
        case Op::makeTuple:
            return !onlyLooks(instruction) && holdsList(instruction.type);
        default:
            return false;
        }
    }

    // A tuple made to look at another's lists.
    static bool onlyLooks(const Instruction& instruction) {
        return instruction.op == Op::makeTuple && instruction.second != 0;
    }

    bool isLook(std::uint32_t local) const {
        return function.locals[LocalId{.value = local}].isLook;
    }

    // `xs := ...` or `xs = ...` of a list; one changed through a look or a `mut` parameter has its owner elsewhere.
    bool givesVariableList(const Instruction& instruction) const {
        return instruction.op == Op::writeLocal && holdsList(at(instruction.second).type) &&
               !function.locals[LocalId{.value = instruction.first}].holdsAnothers();
    }

    // Calls `visit` with each value an instruction keeps or gives away, a list among them then belonging to a variable,
    // to what it is put in or to the caller, not to its own value. A filler puts what it is given in the struct it
    // builds.
    template <typename Visit>
    void eachKept(const Instruction& instruction, Visit visit) const {
        switch (instruction.op) {
        case Op::writeLocal:
        case Op::writePlace:
        case Op::appendToList:
            visit(instruction.second);
            return;
        case Op::setListElement:
            visit(instruction.third);
            return;
        case Op::writeWindow:
            visit(instruction.second);
            return;
        case Op::handOver:
            // A new list straight from a call goes on to the caller.
            visit(instruction.first);
            return;
        case Op::makeTuple:
            if (!onlyLooks(instruction)) {
                eachOperand(program, instruction, visit);
            }
            return;
        case Op::makeList:
        case Op::returnValue:
            eachOperand(program, instruction, visit);
            return;
        case Op::call: {
            const Function& called = program.functions[FunctionId{.value = instruction.first}];
            if (called.keepsGiven) {
                eachOperand(program, instruction, visit);
                return;
            }
            for (std::uint32_t parameter = 0; parameter < called.keeps.size(); ++parameter) {
                if (called.keeps[parameter]) {
                    visit(program.arguments[instruction.second + parameter].value);
                }
            }
            return;
        }
        default:
            return;
        }
    }

    // Each list gets its number where it is first made: a variable's where it is first written, the branches of an
    // `if` that define one variable, and each `=`, sharing it.
    void nameLists() {
        std::vector<bool> isKept(count);
        for (std::uint32_t index = 0; index < count; ++index) {
            eachKept(at(index), [&](std::uint32_t value) { isKept[value] = true; });
        }
        itemsOfLocal.assign(function.locals.size(), {});
        itemsOfValue.assign(count, {});
        madeBefore.assign(count, 0);
        for (std::uint32_t index = 0; index < count; ++index) {
            const Instruction& instruction = at(index);
            madeBefore[index] = static_cast<Item>(owners.size());
            if (makes(instruction) && !isKept[index]) {
                itemsOfValue[index] = {newItem({.made = {.value = index}})};
                itemsOfValue[index].append_range(lyingIn(instruction));
            } else if (givesVariableList(instruction)) {
                const LocalId storage = function.locals[LocalId{.value = instruction.first}].storage;
                if (itemsOfLocal[storage.value].empty()) {
                    itemsOfLocal[storage.value] = {newItem({.local = storage})};
                    // A call may have given back what it was given.
                    itemsOfLocal[storage.value].append_range(itemsOfValue[instruction.second]);
                    noteInPicked(storage.value);
                }
            } else if (instruction.op == Op::lookAtElement) {
                itemsOfLocal[instruction.first] = itemsOfValue[instruction.second];
            } else if (instruction.op == Op::lookAtPart) {
                itemsOfLocal[instruction.first] = ofLocal(instruction.second);
            } else if (instruction.op == Op::lookAtResult || instruction.op == Op::lookAtHolder) {
                // An argument's, or the new one the call made.
                itemsOfLocal[instruction.first] = itemsOfValue[instruction.second];
            } else if (instruction.op == Op::forStart && isLook(instruction.first)) {
                itemsOfLocal[instruction.first] = itemsOfValue[instruction.second];
            } else {
                itemsOfValue[index] = lyingIn(instruction);
            }
            if (instruction.op == Op::lookAtElement || instruction.op == Op::lookAtPart ||
                instruction.op == Op::lookAtResult) {
                noteInPicked(instruction.first);
            }
        }
    }

    // The look after an `if` may lie in any list its branches' looks lie in, or be a branch's own.
    void noteInPicked(std::uint32_t look) {
        for (auto into = function.locals[LocalId{.value = look}].pickedAs; into;
             into = function.locals[*into].pickedAs) {
            std::vector<Item>& items = itemsOfLocal[into->value];
            for (const Item item : itemsOfLocal[look]) {
                if (!std::ranges::contains(items, item)) {
                    items.push_back(item);
                }
            }
        }
    }

    // The lists a value is, or may lie in: a tuple or struct read from a list is the place in its block where it is
    // large (docs/architecture/large-structs.md), so the list lasts until the value's last use. Whether it is large is
    // lowering's to know; a small one only keeps its list a little longer.
    std::vector<Item> lyingIn(const Instruction& instruction) const {
        // A `mut` parameter is given a place whatever its type, and a call may give one back.
        const bool isPlace = holdsList(instruction.type) || program.types.hasParts(instruction.type) ||
                             instruction.op == Op::addressOf || instruction.op == Op::call;
        if (!isPlace) {
            return {};
        }
        switch (instruction.op) {
        case Op::readLocal:
        case Op::readPlace:
        case Op::addressOf:
            return ofLocal(instruction.first);
        case Op::listElement:
        case Op::listWindow:
        case Op::tuplePart:
            return itemsOfValue[instruction.first];
        case Op::makeTuple: {
            std::vector<Item> lookedAt;
            if (onlyLooks(instruction)) {
                eachOperand(program, instruction,
                            [&](std::uint32_t part) { lookedAt.append_range(itemsOfValue[part]); });
            }
            return lookedAt;
        }
        case Op::choiceEnd: {
            std::vector<Item> either = itemsOfValue[instruction.first];
            const std::vector<Item>& second = itemsOfValue[instruction.second];
            either.insert(either.end(), second.begin(), second.end());
            return either;
        }
        case Op::call: {
            std::vector<Item> given;
            for (const std::uint32_t parameter : program.functions[FunctionId{.value = instruction.first}].looksInto) {
                given.append_range(itemsOfValue[program.arguments[instruction.second + parameter].value]);
            }
            return given;
        }
        default:
            return {};
        }
    }

    Item newItem(const ListOwner& owner) {
        owners.push_back(owner);
        return static_cast<Item>(owners.size() - 1);
    }

    // A list variable's list, or the one a look lies in.
    const std::vector<Item>& ofLocal(std::uint32_t local) const {
        return itemsOfLocal[function.locals[LocalId{.value = local}].storage.value];
    }

    // Calls `visit` with each list an instruction uses: those its operands are or lie in, and the one it names by its
    // local.
    template <typename Visit>
    void eachUsed(std::uint32_t index, Visit visit) const {
        const Instruction& instruction = at(index);
        eachOperand(program, instruction, [&](std::uint32_t operand) {
            for (const Item item : itemsOfValue[operand]) {
                visit(item);
            }
        });
        // Written whole, a look changes its element in the list; any other variable gets a list of its own.
        if (instruction.op == Op::writeLocal && !isLook(instruction.first)) {
            return;
        }
        switch (instruction.op) {
        case Op::handOver:
            for (const Item item : ofLocal(instruction.second)) {
                visit(item);
            }
            return;
        case Op::readLocal:
        case Op::takeLocal:
        case Op::takePlace:
        case Op::readPlace:
        case Op::addressOf:
        case Op::writeLocal:
        case Op::writePlace:
        case Op::appendToList:
        case Op::removeFromList:
        case Op::liftFromList:
        case Op::moveElementDown:
        case Op::reserveList:
        case Op::clearList:
        case Op::shrinkList:
            for (const Item item : ofLocal(instruction.first)) {
                visit(item);
            }
            return;
        case Op::cutList:
            for (const Item item : ofLocal(instruction.first)) {
                visit(item);
            }
            if (instruction.type != Type::nothing) {
                for (const Item item : ofLocal(instruction.third)) {
                    visit(item);
                }
            }
            return;
        case Op::lookAtPart:
            for (const Item item : ofLocal(instruction.second)) {
                visit(item);
            }
            return;
        default:
            return;
        }
    }

    // The lists a round of each loop reads before it gives their variable a new one, a list looped over among them:
    // what the round before must leave. A walk back over each body as if nothing came after it, so a list read only
    // after the body's own `=` isn't needed. The frees it would place are dropped.
    void noteLoops() {
        struct OpenLoop {
            std::size_t number;
            ItemSet after;
        };
        std::vector<OpenLoop> open;
        const ItemSet none(owners.size());
        live = none;
        for (std::uint32_t index = count; index-- > 0;) {
            switch (at(index).op) {
            case Op::loopEnd:
                open.push_back({.number = neededByRound.size(), .after = std::move(live)});
                neededByRound.push_back(none);
                live = none;
                break;
            case Op::breakLoop:
            case Op::continueLoop:
                live = none;
                break;
            case Op::exitUnless:
                break;
            case Op::loopStart:
            case Op::forStart:
                use(index);
                neededByRound[open.back().number] = live;
                live.addAll(open.back().after);
                open.pop_back();
                break;
            default:
                stepBack(index);
                break;
            }
        }
        found = {};
    }

    void stepBack(std::uint32_t index) {
        const Instruction& instruction = at(index);
        switch (instruction.op) {
        case Op::ifEnd:
        case Op::shortCircuitEnd:
        case Op::choiceEnd:
            use(index);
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
            use(index);
            return;
        case Op::writeLocal:
            if (givesVariableList(instruction)) {
                make(index, ofLocal(instruction.first).front());
            }
            use(index);
            return;
        default:
            if (ownsItem(index)) {
                make(index, itemsOfValue[index].front());
            }
            use(index);
            return;
        }
    }

    // Whether the instruction's value is a new list no variable has: its own comes before any it was given.
    bool ownsItem(std::uint32_t index) const {
        const std::vector<Item>& items = itemsOfValue[index];
        return makes(at(index)) && !items.empty() && !owners[items.front()].local &&
               owners[items.front()].made.value == index;
    }

    void use(std::uint32_t index) {
        eachUsed(index, [&](Item item) {
            if (!live.has(item)) {
                found.after.push_back({.at = index, .item = item});
                live.add(item);
            }
        });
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
        ItemSet& other = open.other ? *open.other : open.after;
        // Used after both ways have met, but made inside one: at the other's start it isn't there yet, nor before both.
        const auto leaveEmpty = [&](ItemSet& set, std::uint32_t start) {
            set.takeOut(madeBefore[index], madeBefore[open.end],
                        [&](Item item) { found.empty.push_back({.at = start, .item = item}); });
        };
        leaveEmpty(live, index);
        if (open.other) {
            leaveEmpty(other, open.otherStart);
        }
        note(found.after, index, other, live);
        if (open.other) {
            note(found.after, open.otherStart, live, other);
        } else {
            note(found.whenSkipped, at(index).op == Op::ifStart ? open.end : index, live, other);
        }
        live.addAll(other);
    }

    // After the loop, what only its rounds needed is done with, whether it ended by itself or at a `break`.
    void endLoop(std::uint32_t index) {
        const ItemSet& needed = neededByRound[loopsMet++];
        note(found.after, index, needed, live);
        live.addAll(needed);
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
        return {.after = named(found.after), .whenSkipped = named(found.whenSkipped), .empty = named(found.empty)};
    }

    const Program& program;
    const Function& function;
    const std::uint32_t count;
    std::vector<ListOwner> owners;
    std::vector<std::vector<Item>> itemsOfLocal;
    // Of a value that is a list or lies in one: which; two when a choice decides.
    std::vector<std::vector<Item>> itemsOfValue;
    // How many lists have their number before each instruction: those made between two are numbered between them.
    std::vector<Item> madeBefore;
    // What each loop's round needs from before it, the last loop's first, as the walks back meet them.
    std::vector<ItemSet> neededByRound;
    std::size_t loopsMet = 0;
    ItemSet live;
    std::vector<OpenBranch> branches;
    // The lists used later at the start of each open loop's rounds, and so at a `continue` and a `break`.
    std::vector<ItemSet> loops;
    struct {
        std::vector<Found> after;
        std::vector<Found> whenSkipped;
        std::vector<Found> empty;
    } found;
};

} // namespace

LastUses findLastUses(const Program& program, const Function& function) {
    return Finder(program, function).find();
}

} // namespace program
