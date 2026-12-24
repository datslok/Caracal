// What a first line says of a part of its inputs given back: `-> look List[f64]`, only read, `-> mut List[f64]`, to
// change, and `-> mut slice List[f64]`, to change but not in size (docs/design/given-back-to-change.md). A caller goes
// by that line alone, so it is checked where it is written, and each `return` is held to it.

#include "check/checker.h"

#include <algorithm>
#include <format>

namespace check {

using program::Type;

namespace {

std::string nameOf(const Context& context, Type type) {
    return context.program.types.name(type, context.names, static_cast<std::size_t>(context.checkOptions.maxTypeDepth));
}

// The inputs that could hold what is given back, by what the function does with them.
struct Holders {
    std::vector<std::string> looked;
    std::vector<std::string> changed;
    std::vector<std::string> kept;
};

Holders holdersOf(Context& context, const FunctionInfo& info, Type returned) {
    Holders holders;
    for (std::size_t index = 0; index < info.parameterTypes.size(); ++index) {
        const Type given = *info.parameterTypes[index];
        // In an interface's line, a `ThisType` may hold anything.
        const bool holds =
            !(info.returnsLook ? context.looksAllowed({given}, returned) : context.placesAllowed({given}, returned))
                 .empty();
        const bool mayHold = holds || (info.isAsked && context.withThisType(given, Type::boolean) != given);
        if (!mayHold) {
            continue;
        }
        const bool isKept = index < info.parameterKeeps.size() && info.parameterKeeps[index];
        std::vector<std::string>& names = isKept                      ? holders.kept
                                          : info.parameterMuts[index] ? holders.changed
                                                                      : holders.looked;
        names.push_back(context.inputName(info, index));
    }
    return holders;
}

std::string listedAnd(const std::vector<std::string>& names) {
    std::string text;
    for (std::size_t index = 0; index < names.size(); ++index) {
        text += (index == 0 ? "" : index + 1 == names.size() ? " and " : ", ") + names[index];
    }
    return text;
}

// Why no input could hold it: none has one, or only a kept one, which is the function's own, so given back it is the
// caller's own too.
std::string whyNew(const Context& context, const FunctionInfo& info, Type returned, const Holders& holders) {
    return holders.kept.empty()
               ? std::format("`{}` is given no `{}`, so it gives a new one", context.nameOf(info),
                             nameOf(context, returned))
               : std::format("`{}` keeps {}, so it gives back its own", context.nameOf(info), listedAnd(holders.kept));
}

// Whether every type the line needs is known: with a blank, or a type left out, a call decides it.
bool isKnownLine(const FunctionInfo& info) {
    return info.blanks.empty() && !info.brokenSignature && !isBroken(*info.writtenReturnType) &&
           std::ranges::all_of(info.parameterTypes,
                               [](const auto& type) { return type.has_value() && !isBroken(*type); });
}

// `-> look f64`, or a look where no input holds one. In an interface's line, what fits it, as a `ThisType` may hold
// anything.
void checkWrittenLook(Context& context, FunctionInfo& info) {
    if (!isKnownLine(info)) {
        return;
    }
    const Type returned = *info.writtenReturnType;
    const bool isSmall = !context.program.types.holdsList(returned);
    const bool isOfThisType = context.withThisType(returned, Type::boolean) != returned;
    if (info.isAsked && (!isSmall || isOfThisType)) {
        return;
    }
    const Holders holders = isSmall ? Holders{} : holdersOf(context, info, returned);
    if (!holders.looked.empty() || !holders.changed.empty()) {
        return;
    }
    const std::string type = nameOf(context, returned);
    info.returnsLook = false;
    context.report(diagnostics::Kind::misplacedLook, info.returnTypeSpan,
                   "there is nothing to look at: " + (isSmall ? std::format("`{}` is small, so it is copied", type)
                                                              : whyNew(context, info, returned, holders)),
                   {{.text = std::format("write `-> {}`", type)}});
}

// The help that takes the promise back: only to look at, or, as a small one is copied, one of the caller's own.
diagnostics::Help unchangedInstead(const Context& context, Type returned) {
    const std::string type = nameOf(context, returned);
    return {.text = context.mayHoldLists(returned)
                        ? std::format("or say that it is only to look at: `-> look {}`", type)
                        : std::format("or for one of the caller's own, write `-> {}`", type)};
}

// `-> mut List[f64]` where no input given with `mut` holds one.
void checkWrittenMut(Context& context, FunctionInfo& info) {
    if (isBroken(*info.writtenReturnType)) {
        return;
    }
    const Type returned = *info.writtenReturnType;
    if (info.returnsSlice && !context.program.types.isList(returned)) {
        info.writtenReturnType = context.brokenTypes.make(
            context.reportError(diagnostics::Kind::misplacedSlice, info.returnTypeSpan,
                                std::format("only a list has slices, and `{}` is none", nameOf(context, returned)),
                                {{.text = "take out the `slice`"}}));
        return;
    }
    if (!isKnownLine(info)) {
        return;
    }
    const Holders holders = holdersOf(context, info, returned);
    if (!holders.changed.empty()) {
        return;
    }
    const std::string type = nameOf(context, returned);
    if (holders.looked.empty()) {
        info.returnsMut = false;
        context.report(diagnostics::Kind::misplacedMut, info.returnTypeSpan,
                       "there is nothing to change: " + whyNew(context, info, returned, holders),
                       {{.text = std::format("write `-> {}`", type)}});
        return;
    }
    // A function's type has inputs with no names.
    const std::string_view input = info.parameterNames.front() == base::NameId{} ? "input" : "parameter";
    info.writtenReturnType = context.brokenTypes.make(
        context.reportError(diagnostics::Kind::misplacedMut, info.returnTypeSpan,
                            std::format("`{}` only looks at {}, so nothing it gives back can be changed",
                                        context.nameOf(info), listedAnd(holders.looked)),
                            {{.text = std::format("write `mut` before the {} it is a part of", input)},
                             unchangedInstead(context, returned)}));
}

} // namespace

void checkWrittenReturn(Context& context, FunctionInfo& info) {
    if (info.returnsLook) {
        checkWrittenLook(context, info);
    } else if (info.returnsMut) {
        checkWrittenMut(context, info);
    }
}

// `f: mut List[f64] -> mut List[f64]`, a function's type, held to the same as a first line; without its `mut` where
// there is nothing to change. With a blank, a call decides.
std::expected<Type, ErrorCause> signatureMutChecked(Context& context, const FunctionInfo& info, Type signature,
                                                    base::NameId parameter, base::Span returnedSpan) {
    program::BuiltType written = context.program.types.shape(signature);
    if (!program::isToChange(written.givenBack)) {
        return signature;
    }
    FunctionInfo asked = Context::askedBy(written, parameter);
    asked.returnTypeSpan = returnedSpan;
    if (context.holdsBlank(info, signature)) {
        asked.blanks = info.blanks;
    }
    checkWrittenMut(context, asked);
    if (isBroken(*asked.writtenReturnType)) {
        return std::unexpected(context.brokenTypes.causeOf(*asked.writtenReturnType));
    }
    if (asked.returnsMut) {
        return signature;
    }
    written.givenBack = program::GivenBack::own;
    return context.program.types.intern(std::move(written));
}

// Where what `-> mut List[f64]` or `-> mut f64` gives back may lie, by the types alone: in every input given with
// `mut`. A filler's inputs are those its call gives.
std::vector<ListPlace> Context::changesAllowed(const FunctionInfo& info, const std::vector<Type>& parameterTypes,
                                               const std::vector<bool>& given, Type returned) {
    std::vector<bool> muts;
    for (std::size_t index = 0; index < info.parameterMuts.size(); ++index) {
        if (given.empty() || given[index]) {
            muts.push_back(info.parameterMuts[index]);
        }
    }
    std::vector<ListPlace> places = placesAllowed(parameterTypes, returned);
    std::erase_if(places, [&](const ListPlace& place) { return !muts[place.variable]; });
    return places;
}

// Why a value can't be given back under `-> mut List[f64]` or `-> mut slice List[f64]`, told: it is new, or only looked
// at, or a slice where a whole list is promised, which a caller may grow.
std::optional<ErrorCause> BodyChecker::refuseUnsaid(const Operand& value) {
    const Type returned = writtenReturn().value();
    const std::string type = nameOf(context, *info->writtenReturnType);
    const std::string said = std::format("`-> mut {}{}`", info->returnsSlice ? "slice " : "", type);
    const std::string_view name = context.nameOf(*info);
    const std::string_view written = context.textOf(value.span);
    const bool isList = context.program.types.isList(*info->writtenReturnType);
    const std::optional<ListPlace> place = isWaiting(value) ? std::nullopt : placeOfList(value);
    HandedOver found;
    if (place) {
        gatherHanded(*place, found);
    }
    if (place && !context.isSameButNames(value.type, returned)) {
        return context.reportError(
            diagnostics::Kind::mismatchedTypes, value.span,
            std::format("{} says `{}` gives back a part of what it was given, but `{}` is {}, so as {} it is a new one",
                        said, name, written, describeOperand(value), describe(returned)),
            {{.text = std::format("for one of the caller's own, write `-> {}`", type)}});
    }
    if (!place || !found.own.empty()) {
        std::vector<diagnostics::Help> help = {
            {.text = std::format("for {} of the caller's own, write `-> {}`", isList ? "a list" : "one", type)}};
        const bool isNamedCopy = value.kind == OperandKind::local && value.id >= parameterCount() &&
                                 roles[value.id] == LocalRole::variable && !context.program.types.holdsList(returned);
        if (isNamedCopy) {
            help.push_back(
                {.text = std::format("a name holds a copy; for the part itself, name it with `mut`: `{} := mut ...`",
                                     written)});
        }
        return context.reportError(
            diagnostics::Kind::mismatchedTypes, value.span,
            std::format("{} says `{}` gives back a part of what it was given, but `{}` {} a new {}", said, name,
                        written, found.looked.empty() ? "is" : "may be", isList ? "list" : "one"),
            std::move(help));
    }
    if (!changesItsPlace(value)) {
        return context.reportError(
            diagnostics::Kind::lookCantChange, value.span,
            std::format("{} says what `{}` gives back can be changed, but `{}` is only looked at", said, name, written),
            {{.text = "write `mut` on the parameter it is a part of, and on a name holding it"},
             unchangedInstead(context, *info->writtenReturnType)});
    }
    if (info->returnsSlice || windowAmong(value) == nullptr) {
        return std::nullopt;
    }
    const GivenLook* window = windowLook(value);
    const bool isSurely = window != nullptr && !window->word && !mayBeWhole(value);
    return context.reportError(
        diagnostics::Kind::mismatchedTypes, value.span,
        std::format("{} says `{}` gives back a whole list, which can grow, but `{}` {} a slice", said, name, written,
                    isSurely ? "is" : "may be"),
        {{.text = std::format("say so: `-> mut slice {}`", type),
          .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::maybe,
                                  .edits = {{.span = {.start = info->returnTypeSpan.start}, .text = "slice "}}}}});
}

} // namespace check
