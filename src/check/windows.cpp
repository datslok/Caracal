#include "check/checker.h"

#include <algorithm>
#include <format>

// Windows into a list, `u[1 .. 3]` (docs/design/intervals.md, memory.md): no number copied. A window is a look at its
// list as a call's result is one at an argument (docs/architecture/returned-lists.md), so what keeps a list alive and
// its size fixed while a look is used keeps it for a window too.

namespace check {

using program::Op;
using program::Type;

// Only a list has slices.
std::optional<ErrorCause> refuseSliceOf(Context& context, Type type, base::Span written) {
    if (context.program.types.isList(type)) {
        return std::nullopt;
    }
    return context.reportError(diagnostics::Kind::misplacedSlice, written,
                               std::format("only a list has slices, and `{}` is none", context.textOf(written)),
                               {{.text = "take out the `slice`"}});
}

// `u[1 .. 3]`: its ends whole numbers of any type, checked against the length when the program runs. Unnamed in a
// change, `u[1 .. 3][0] = 99`, it may change its list.
Operand BodyChecker::window(const Operand& list, const Operand& ends, base::Position at, base::Span span) {
    const program::BuiltType& shape = context.program.types.shape(ends.type);
    if (shape.kind == program::BuiltKind::range) {
        return Operand::broken(context.reportError(diagnostics::Kind::notBuiltYet, ends.span,
                                                   "a slice with a step, as in `u[0 .. 4 by 2]`, isn't built yet"),
                               span);
    }
    if (!program::isWhole(shape.element)) {
        return Operand::broken(
            context.reportError(diagnostics::Kind::mismatchedTypes, ends.span,
                                std::format("a slice's ends are whole numbers, but this is {}", describe(ends.type)),
                                {{.text = "make them whole with `floor`, `round` or `trunc`"}}),
            span);
    }
    const program::InstructionId interval = materialize(ends, ends.type);
    std::vector<Operand> passed = {list};
    const std::vector<ListPlace> given = {{.variable = 0}};
    keepForResult(given, false, {list.type}, passed);
    const program::InstructionId listValue = materialize(passed.front(), list.type);
    const program::InstructionId made =
        emit({.op = Op::listWindow, .type = list.type, .first = listValue.value, .second = interval.value, .at = at});
    Operand look = lookAtGiven(given, false, made, list.type, passed, span);
    GivenLook& windowed = givenLooks.at(look.id);
    windowed.isWindow = true;
    windowed.list = list;
    windowed.ends = interval;
    lookedParts.at(look.id).holder = changeableHolder(list);
    noteWaitingWindow(look, list, made);
    return look;
}

// `mut xs: slice List[f64]` (docs/design/slices-as-inputs.md): in the body `xs` is `mut given[0 ..]`, a window over all
// the function was given, so every rule of a named window holds. Parameters are the first locals, so these come after.
void BodyChecker::defineSliceInputs() {
    for (std::uint32_t index = 0; index < info->parameterNames.size(); ++index) {
        if (!info->sliceOf(index) || roles[index] != LocalRole::variable) {
            continue;
        }
        const base::Span span = info->parameterSpans[index];
        const Operand given = {.kind = OperandKind::local,
                               .span = span,
                               .type = body().locals[program::LocalId{.value = index}].type,
                               .id = index};
        const Operand look = windowOverAll(given, span, *info->sliceOf(index));
        givenLooks.at(look.id).changes = true;
        lookedParts.at(look.id).mutAt = span.start;
        nameGivenLook({.kind = OperandKind::binding, .span = span, .id = info->parameterNames[index].value}, look,
                      std::nullopt);
    }
}

// `given[0 ..]`, as the `slice` at `word` asks for.
Operand BodyChecker::windowOverAll(const Operand& given, base::Span span, lex::TokenIndex word) {
    const Type interval = context.program.types.intern({.kind = program::BuiltKind::interval, .element = Type::i64});
    const program::InstructionId start =
        emit({.op = Op::integer, .type = Type::i64, .first = context.program.integers.push(0).value});
    const program::InstructionId end = listLength(given);
    const program::InstructionId all =
        emit({.op = Op::makeInterval, .type = interval, .openEnd = true, .first = start.value, .second = end.value});
    const Operand look = window(given, valueOperand(all, interval, span), span.start, span);
    givenLooks.at(look.id).word = word;
    return look;
}

// What `row: slice List[f64] = mut grid[0]` names: a slice as it is, a whole list as `grid[0][0 ..]`. What `mut` can't
// name stays, for `defineLook` to tell.
Operand BodyChecker::asSlice(const Operand& value, lex::TokenIndex word) {
    if (GivenLook* window = windowLook(value); window != nullptr && unnamedChoices.contains(value.id)) {
        if (window->isWhole) {
            window->isWhole = false;
            window->word = word;
        }
        return value;
    }
    const bool isNamed = value.kind == OperandKind::local && !value.placeLocal && !unnamedChoices.contains(value.id);
    if (isNamed || (!elementPlace(value) && !value.placeLocal && givenLook(value) == nullptr)) {
        return value;
    }
    return windowOverAll(value, value.span, word);
}

// `part: slice List[f64] = xs[1 ..]`: without `mut` a name only looks, or has a list of its own, so nothing is left for
// the word to say.
void BodyChecker::refuseSliceUnneeded(const Operand& binding, const Operand& value, const Operand& declared) {
    statementReturns(false);
    const base::NameId name{.value = binding.id};
    if (!mayDefine(name, binding.span, nullptr)) {
        return;
    }
    if (value.kind == OperandKind::error) {
        newBrokenLocal(name, Type::nothing, binding.span.start, causeOf(value));
        return;
    }
    const std::string_view text = context.names.text(name);
    const std::string_view written = context.textOf(value.span);
    const bool isGiven = givenLook(value) != nullptr && unnamedChoices.contains(value.id);
    const bool looks = onlyLooks(value);
    const std::optional<std::uint32_t> holder = isGiven ? lookedParts.at(value.id).holder
                                                : looks ? changeableHolder(value)
                                                        : std::nullopt;
    std::vector<diagnostics::Help> help;
    if (holder) {
        help.push_back(
            {.text = std::format("to change `{0}` itself, write `mut {0}`", written),
             .fix = diagnostics::Fix{.edits = {{.span = {.start = value.span.start, .length = 0}, .text = "mut "}}}});
    }
    const base::Position start = context.spanOf(*declared.slice).start;
    const base::Span upToType = {.start = start, .length = declared.span.start.value - start.value};
    help.push_back({.text = looks ? "for a name that only looks, write `look` instead" : "take out the `slice`",
                    .fix = diagnostics::Fix{.edits = {{.span = upToType, .text = looks ? "look " : ""}}}});
    const std::string why = looks ? std::format("only looks at `{}`", written) : "is a list of its own, never a slice";
    const ErrorCause told =
        context.reportError(diagnostics::Kind::misplacedSlice, context.spanOf(*declared.slice),
                            std::format("`{}` {}, so its type needs no `slice`", text, why), std::move(help));
    newBrokenLocal(name, Type::nothing, binding.span.start, told);
}

// The window a value is, if it is one.
BodyChecker::GivenLook* BodyChecker::windowLook(const Operand& value) {
    const auto found = value.kind == OperandKind::local ? givenLooks.find(value.id) : givenLooks.end();
    return found != givenLooks.end() && found->second.isWindow ? &found->second : nullptr;
}

// A window, or one an `if` picked on every side, holding no lists: a function it is given can't move its elements, as
// one that would grow it is refused (window_calls.cpp).
bool BodyChecker::isWindowOfNumbers(const Operand& value) {
    return !windowsOf(value).empty() &&
           !context.program.types.holdsList(context.program.types.shape(value.type).element);
}

// Where what a value holds lies: a window's elements lie in its list's block, which moves when the list grows, and are
// all a function changing the window may resize, as one growing it is refused. Any other value's, its own place.
std::optional<ListPlace> BodyChecker::placeOfContents(const Operand& value) {
    std::optional<ListPlace> place = placeOfList(value);
    if (place && !windowsOf(value).empty()) {
        place->path.push_back(ListPlace::anElement);
    }
    return place;
}

// Whether changing `changed` may change the size of `list` or of one it lies in: a window can't change size, so only
// a list among its elements may, none in a window of numbers.
bool BodyChecker::mayResizeAround(const Operand& changed, const Operand& list) {
    if (windowsOf(changed).empty()) {
        return true;
    }
    const std::optional<ListPlace> contents = placeOfContents(changed);
    const std::optional<ListPlace> place = placeOfList(list);
    return !isWindowOfNumbers(changed) && contents && place && mayHold(*contents, *place);
}

// The window a value is, or the one of each side when an `if` picked a window on every side; none otherwise.
std::vector<const BodyChecker::GivenLook*> BodyChecker::windowsOf(const Operand& value) {
    if (value.kind != OperandKind::local) {
        return {};
    }
    std::vector<const GivenLook*> windows;
    for (const std::uint32_t branch : pickedFrom(value.id)) {
        const auto found = givenLooks.find(branch);
        if (found == givenLooks.end() || !found->second.isWindow) {
            return {};
        }
        windows.push_back(&found->second);
    }
    return windows;
}

// `part = [7, 8]` and `part = 0`, where an `if` picked `part`, write into the window of the side that ran; a whole
// list on some side is refused, as `=` would overwrite one and replace the other (the user's rule, intervals.md).
bool BodyChecker::refuseMixedPick(const Operand& target, const Operand& value) {
    if (isOnlyRead(target) || (!windowsOf(target).empty() && !mayBeWhole(target))) {
        return false;
    }
    const std::string_view name = context.textOf(target.span);
    const base::Span after = {.start = {.value = target.span.start.value + target.span.length}, .length = 0};
    context.reportError(
        diagnostics::Kind::sliceCantResize, target.span,
        std::format("`{}` may be a slice or a whole list, so `=` would overwrite one and replace the other", name),
        {{.text = std::format("to overwrite either, write into all of it: `{}[0 ..] = {}`", name,
                              context.textOf(value.span)),
          .fix = diagnostics::Fix{.edits = {{.span = after, .text = "[0 ..]"}}}}});
    return true;
}

// The list a window changes, standing where the change is written; none if it only reads. One with no name is only
// ever changed where it is written, `u[1 .. 3][0] = 99`.
std::optional<Operand> BodyChecker::windowChanging(std::uint32_t local, base::Span span) {
    const auto found = givenLooks.find(local);
    const bool changes = found != givenLooks.end() && (found->second.changes || unnamedChoices.contains(local));
    if (!changes || !found->second.isWindow) {
        return std::nullopt;
    }
    Operand list = found->second.list;
    list.span = span;
    return list;
}

// `part := mut u[1 .. 3]`: the window changes `u`, if `u` may change (the user's rule, docs/design/intervals.md).
// False if the value is no window. `mutAt`, where `mut` is written, is for a fix leaving it out.
bool BodyChecker::nameChangingWindow(const Operand& binding, const Operand& value, base::Position mutAt) {
    GivenLook* window = windowLook(value);
    if (window == nullptr || !unnamedChoices.contains(value.id)) {
        return false;
    }
    Operand list = window->list;
    list.span = value.span;
    if (const std::expected<std::uint32_t, ErrorCause> changed = changeableLocal(list, false); !changed) {
        newBrokenLocal({.value = binding.id}, Type::nothing, binding.span.start, changed.error());
        return true;
    }
    window->changes = true;
    lookedParts.at(value.id).mutAt = mutAt;
    nameGivenLook(binding, value, std::nullopt);
    return true;
}

// Whether the target is a name without `mut` for whole lists calls gave back, which can't change for that reason, told
// where it is changed.
bool BodyChecker::isOnlyRead(const Operand& target) {
    return target.kind == OperandKind::local && !unnamedChoices.contains(target.id) && mayBeWhole(target) &&
           windowAmong(target) == nullptr && !changesItsPlace(target);
}

// The first window the value may be, a whole list a call gave back being none; none if it is no window.
const BodyChecker::GivenLook* BodyChecker::windowAmong(const Operand& value) {
    if (value.kind != OperandKind::local) {
        return nullptr;
    }
    for (const std::uint32_t branch : pickedFrom(value.id)) {
        const auto found = givenLooks.find(branch);
        if (found != givenLooks.end() && found->second.isWindow && (!found->second.isWhole || found->second.isMixed)) {
            return &found->second;
        }
    }
    return nullptr;
}

// The first side of an `if` that picked a window; none if no side is one.
const BodyChecker::GivenLook* BodyChecker::pickedWindow(const Operand& value) {
    if (value.kind != OperandKind::local || !pickedLooks.contains(value.id)) {
        return nullptr;
    }
    for (const std::uint32_t branch : pickedFrom(value.id)) {
        if (const auto found = givenLooks.find(branch); found != givenLooks.end() && found->second.isWindow) {
            return &found->second;
        }
    }
    return nullptr;
}

// A window never changes size, nor what an `if` picked with a window on one side. None if the target is neither.
std::optional<ErrorCause> BodyChecker::refuseWindowResized(const Operand& target) {
    const GivenLook* among = windowAmong(target);
    if (among == nullptr) {
        if (mayBeWhole(target) && !isOnlyRead(target)) {
            throw std::logic_error("a whole list to change was given back as its three numbers");
        }
        return std::nullopt;
    }
    const std::string_view name = context.textOf(target.span);
    if (among->word) {
        const base::Span word = context.spanOf(*among->word);
        const base::Span type = context.spanOf({.value = among->word->value + 1});
        const base::Span upToType = {.start = word.start, .length = type.start.value - word.start.value};
        std::vector<diagnostics::Help> help;
        // Beside a slice, on the other side of an `if`, the list still couldn't grow.
        if (std::ranges::all_of(windowsOf(target), [](const GivenLook* window) { return window->word.has_value(); })) {
            help.push_back({.text = "for a whole list only, which can grow, take out the `slice`",
                            .fix = diagnostics::Fix{.edits = {{.span = upToType, .text = ""}}}});
        }
        return context.reportError(diagnostics::Kind::sliceCantResize, target.span,
                                   std::format("`{}` may be a slice, as its type says, so it can't change size", name),
                                   std::move(help));
    }
    return context.reportError(
        diagnostics::Kind::sliceCantResize, target.span,
        windowLook(target) != nullptr && !among->isWhole
            ? std::format("`{}` is a slice of {}, so it can't change size", name, describeWindowed(*among))
            : std::format("`{}` may be a slice of {}, so it can't change size", name, describeWindowed(*among)));
}

// `u[1 .. 3] = [7, 8, 9]` and `part = [7, 8, 9]` overwrite the window's elements, the list keeping its size; one value
// of its element type, `u[1 .. 3] = 0`, fills it (the user's rules, docs/design/intervals.md).
void BodyChecker::writeIntoWindow(std::uint32_t node, const Operand& target, Operand value) {
    if (refuseMixedPick(target, value)) {
        return;
    }
    if (const std::optional<WindowWrite> write = windowWrite(target, std::move(value))) {
        noteChangedUnderNames(target, target.span);
        writeWindow(target, *write, context.nodeSpan(node).start);
        checkHolder(target, target.span);
    }
}

// What the window is to hold, worked out and checked but not written, so a line may change other places beside it;
// none after a mistake.
std::optional<BodyChecker::WindowWrite> BodyChecker::windowWrite(const Operand& target, Operand value) {
    if (!changeableLocal(target, false)) {
        return std::nullopt;
    }
    const bool givesList = value.kind == OperandKind::writtenList ||
                           (typeOf(value) && context.program.types.isList(value.type) && meets(value, target.type));
    return givesList ? listWrite(target, std::move(value)) : fillWrite(target, value);
}

// Lengths only the running program knows are compared at `at`. The rows overwritten are freed, so the looks into them
// end here.
void BodyChecker::writeWindow(const Operand& target, const WindowWrite& write, base::Position at) {
    const program::InstructionId window = materialize(target, target.type);
    if (write.fills) {
        emit({.op = Op::fillWindow, .first = window.value, .second = write.value.value});
        return;
    }
    emit({.op = Op::writeWindow, .first = window.value, .second = write.value.value, .at = at});
    for (const ListPlace& place : write.rows) {
        cutLooksInto(place, FlowEvent::By::replaced, target.span);
    }
}

// The given list moves in, its elements the window's; a window of the same list is read in place, as if copied first
// where the two overlap. A list of lists' rows belong to it, so none is read from a window of one.
std::optional<BodyChecker::WindowWrite> BodyChecker::listWrite(const Operand& target, Operand value) {
    const std::string name(context.textOf(target.span));
    settleMeeting(target.type, value, value.span);
    const bool readsWindow = windowLook(value) != nullptr;
    // `v[0 .. 1], n = xs[0 .. 1], change(xs)`.
    if (readsWindow && refuseChangedUnread(value)) {
        return std::nullopt;
    }
    if ((!mayBecome(value, target.type) && !isValue(value)) ||
        (!readsWindow && mayOwn(value, name + " =", target.type))) {
        return std::nullopt;
    }
    if (!meets(value, target.type)) {
        reportMisfit(value, target.type, target.span,
                     std::format("`{}` is {}, but this is {}", name, describe(target.type), describeOperand(value)));
        return std::nullopt;
    }
    if (refuseWrongLength(target, value)) {
        return std::nullopt;
    }
    std::optional<std::vector<ListPlace>> rows = rowsOverwritten(target);
    if (!rows) {
        return std::nullopt;
    }
    const bool holdsRows = context.program.types.holdsList(context.program.types.shape(target.type).element);
    if (holdsRows && readsWindow) {
        const std::string_view rowsName = context.textOf(value.span);
        context.reportError(diagnostics::Kind::movedOutOfList, value.span,
                            std::format("the elements of `{}` belong to {}, so they can't be moved out", rowsName,
                                        describeWindowed(*windowLook(value))),
                            {copyInstead(std::format("copy them: `{}.copy()`", rowsName), value.span)});
        return std::nullopt;
    }
    const program::InstructionId given =
        readsWindow ? materialize(value, target.type) : own(value, target.type, MovedInto::assignment, name);
    return WindowWrite{.value = given, .fills = false, .rows = *std::move(rows)};
}

// Where the rows a write into the window overwrites lie, none for numbers; nothing where a loop runs over them, told.
std::optional<std::vector<ListPlace>> BodyChecker::rowsOverwritten(const Operand& target) {
    std::vector<ListPlace> rows;
    if (!context.program.types.holdsList(context.program.types.shape(target.type).element)) {
        return rows;
    }
    for (const GivenLook* window : windowsOf(target)) {
        std::optional<ListPlace> place = placeOfList(window->list);
        if (!place) {
            continue;
        }
        place->path.push_back(ListPlace::anElement);
        if (refuseIfReplacedInLoop(*place, target.span)) {
            return std::nullopt;
        }
        rows.push_back(std::move(*place));
    }
    return rows;
}

// A list whose length the line writes, written into windows whose lengths it writes too, matching none of them: told
// while compiling, as it would stop the program whichever side of an `if` ran.
bool BodyChecker::refuseWrongLength(const Operand& target, const Operand& value) {
    const std::optional<std::int64_t> given = writtenLength(value);
    std::vector<std::int64_t> lengths;
    for (const GivenLook* window : windowsOf(target)) {
        const std::optional<std::int64_t> length = windowLength(*window);
        if (!length || *length == given) {
            return false;
        }
        lengths.push_back(*length);
    }
    if (!given || lengths.empty()) {
        return false;
    }
    std::ranges::sort(lengths);
    const auto [repeated, end] = std::ranges::unique(lengths);
    lengths.erase(repeated, end);
    std::string held = std::to_string(lengths.front());
    for (std::size_t index = 1; index < lengths.size(); ++index) {
        held += " or " + std::to_string(lengths[index]);
    }
    context.reportError(diagnostics::Kind::sliceLengthMismatch, value.span,
                        std::format("the slice holds {} elements, but the list written in has {}", held, *given));
    return true;
}

// One value written into each element; one holding a list would be copied into each, which only `.copy()` does.
std::optional<BodyChecker::WindowWrite> BodyChecker::fillWrite(const Operand& target, const Operand& value) {
    const Type element = context.program.types.shape(target.type).element;
    const std::string_view name = context.textOf(target.span);
    if (!isValue(value) && !mayBecome(value, element)) {
        return std::nullopt;
    }
    if (!meets(value, element)) {
        reportMisfit(value, element, target.span,
                     std::format("`{}` holds {}, but this is {}", name, describe(element), describeOperand(value)));
        return std::nullopt;
    }
    if (context.program.types.holdsList(element)) {
        const std::string_view given = context.textOf(value.span);
        context.reportError(
            diagnostics::Kind::sliceFillCopies, value.span,
            std::format(
                "filling `{}` with `{}` would copy it into each place, but a big value is copied only by `.copy()`",
                name, given),
            {{.text = std::format("write a list of them, or fill it in a loop: `for x in mut {} do x = {}.copy()`",
                                  name, given)}});
        return std::nullopt;
    }
    return WindowWrite{.value = widened(value, element, value.span), .fills = true};
}

// A window's length or a list's, where the line writes it.
std::optional<std::int64_t> BodyChecker::writtenLength(const Operand& value) {
    if (value.kind == OperandKind::writtenList) {
        return static_cast<std::int64_t>(value.writtenParts.size());
    }
    if (const GivenLook* window = windowLook(value)) {
        return windowLength(*window);
    }
    if (value.kind != OperandKind::value) {
        return std::nullopt;
    }
    const program::Instruction& made = body().instructions[program::InstructionId{.value = value.id}];
    return made.op == Op::makeList ? std::optional<std::int64_t>(made.second) : std::nullopt;
}

// A window's length, where the line writes both its ends.
std::optional<std::int64_t> BodyChecker::windowLength(const GivenLook& window) {
    const WrittenWindowEnds ends = writtenEndsOf(window.ends);
    if (!ends.first || !ends.last) {
        return std::nullopt;
    }
    return std::max<std::int64_t>(*ends.last - *ends.first + 1, 0);
}

// Whether `[ ]` holds an interval or a range, a window's ends, rather than a position.
bool BodyChecker::isWindowEnds(const std::vector<Operand>& inside) const {
    if (inside.size() != 1 || inside.front().kind == OperandKind::error || !program::isBuilt(inside.front().type)) {
        return false;
    }
    const program::BuiltKind kind = context.program.types.shape(inside.front().type).kind;
    return kind == program::BuiltKind::interval || kind == program::BuiltKind::range;
}

} // namespace check
