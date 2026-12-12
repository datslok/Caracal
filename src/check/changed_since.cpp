#include "check/checker.h"
#include "check/follow.h"

#include <algorithm>
#include <format>
#include <map>
#include <set>
#include <vector>

// The warning for a variable changed after a function using it was made (the user's rule,
// docs/design/function-values.md): `scale` keeps the `k` of then, which a reader may not expect. Found by following a
// finished body's instructions, branches and loops too, so a change that can't run before the use is never told.

namespace check {

using program::Instruction;
using program::InstructionId;
using program::Op;

namespace {

// A function in a variable: what it kept, and which of those changed since, each with the instruction changing it.
struct Held {
    std::vector<KeptVariable> from;
    std::map<std::uint32_t, std::uint32_t> changed = {};

    bool operator==(const Held&) const = default;
};

// By the variable holding it.
using Functions = std::map<std::uint32_t, Held>;

// The same part, or one inside the other.
bool overlap(std::span<const std::uint32_t> left, std::span<const std::uint32_t> right) {
    const std::size_t shared = std::min(left.size(), right.size());
    return std::ranges::equal(left.first(shared), right.first(shared));
}

class Follower : public FlowFollower<Functions, Follower> {
public:
    // A use of a function: the instruction reading it, the variable that changed, the instruction that changed it.
    using Use = std::tuple<std::uint32_t, std::uint32_t, std::uint32_t>;

    Follower(const program::Program& program, const program::Function& function,
             const std::map<std::uint32_t, std::vector<KeptVariable>>& made)
        : FlowFollower(function), program(program), function(function), made(made) {}

    std::set<Use> find() {
        follow();
        return std::move(uses);
    }

    static void join(Functions& into, const Functions& other) {
        for (const auto& [local, held] : other) {
            into.try_emplace(local, held).first->second.changed.insert(held.changed.begin(), held.changed.end());
        }
    }

    void startAgain() {
        values.clear();
    }

private:
    friend class FlowFollower<Functions, Follower>;

    const Instruction& at(std::uint32_t index) const {
        return function.instructions[InstructionId{.value = index}];
    }

    std::uint32_t storage(std::uint32_t local) const {
        return function.locals[program::LocalId{.value = local}].storage.value;
    }

    std::span<const std::uint32_t> path(std::uint32_t start) const {
        return std::span(program.paths).subspan(start + 1, program.paths[start]);
    }

    void change(std::uint32_t local, std::span<const std::uint32_t> changed, std::uint32_t by) {
        for (auto& [holder, held] : now) {
            for (const KeptVariable& kept : held.from) {
                if (storage(kept.local) == storage(local) && overlap(kept.path, changed)) {
                    held.changed.try_emplace(kept.local, by);
                }
            }
        }
    }

    // What a function made here kept, and what the functions among that had kept.
    Held heldBy(std::uint32_t index, const std::vector<KeptVariable>& from) const {
        Held held = {.from = from};
        const std::size_t count = program.types.shape(at(index).type).parts.size();
        for (std::size_t part = 0; part < count; ++part) {
            const auto inner = values.find(program.arguments[at(index).first + part].value);
            if (inner != values.end()) {
                held.from.insert(held.from.end(), inner->second.from.begin(), inner->second.from.end());
            }
        }
        return held;
    }

    void read(std::uint32_t index) {
        const auto held = now.find(storage(at(index).first));
        if (held == now.end() || !reached) {
            return;
        }
        values[index] = held->second;
        for (const auto& [local, by] : held->second.changed) {
            uses.emplace(index, local, by);
        }
    }

    void write(std::uint32_t index) {
        const std::uint32_t written = at(index).first;
        change(written, {}, index);
        now.erase(storage(written));
        if (const auto value = values.find(at(index).second); value != values.end()) {
            now[storage(written)] = value->second;
        }
    }

    void visit(std::uint32_t index) {
        const Instruction& instruction = at(index);
        switch (instruction.op) {
        case Op::makeTuple:
            if (const auto found = made.find(index); found != made.end()) {
                values[index] = heldBy(index, found->second);
            }
            return;
        case Op::readLocal:
            read(index);
            return;
        case Op::writeLocal:
            write(index);
            return;
        case Op::writePlace:
            change(instruction.first, path(instruction.third), index);
            return;
        case Op::addressOf:
            change(instruction.first, path(instruction.second), index);
            return;
        case Op::forStart:
            change(instruction.first, {}, index);
            return;
        default:
            return;
        }
    }

    const program::Program& program;
    const program::Function& function;
    const std::map<std::uint32_t, std::vector<KeptVariable>>& made;
    // The functions among the instructions' values.
    std::map<std::uint32_t, Held> values;
    std::set<Use> uses;
};

} // namespace

// Each function variable and changed variable told once, at the first use after the change. Only for a body without a
// mistake, whose blocks are all closed; it costs nothing unless the body makes a function that keeps a variable.
void BodyChecker::warnOfChangesSinceMade() {
    const bool keepsAny = std::ranges::any_of(keptFrom, [](const auto& made) { return !made.second.empty(); });
    if (!keepsAny || scratch || context.errorsSoFar() > 0) {
        return;
    }
    std::set<std::pair<std::uint32_t, std::uint32_t>> told;
    const std::set<Follower::Use> uses = Follower(context.program, body(), keptFrom).find();
    for (const auto& [use, changed, by] : uses) {
        const std::uint32_t holder = body().instructions[InstructionId{.value = use}].first;
        if (!told.emplace(holder, changed).second) {
            continue;
        }
        const base::Span at = functionReads.at(use);
        const std::string_view function = context.textOf(at);
        const std::string_view variable = context.names.text(body().locals[program::LocalId{.value = changed}].name);
        context.report(diagnostics::Kind::changedSinceMade, at,
                       std::format("`{0}` keeps the `{1}` it was made with, but `{1}` changed on line {2}", function,
                                   variable, context.lineOf(changePlaces.at(by))),
                       {{.text = std::format("make `{}` after the change instead, or give it `{}` as an input",
                                             function, variable)}});
    }
}

} // namespace check
