#include "check/checker.h"

#include "check/suggest.h"
#include "program/joined_files.h"

#include <algorithm>
#include <cassert>
#include <format>
#include <utility>

namespace check {

base::Span Context::spanOf(lex::TokenIndex token) const {
    return {.start = files.position(tokens.file, tokens.tokens[token].offset()), .length = tokens.lengths[token]};
}

std::uint32_t Context::lineOf(base::Position position) const {
    return files.locate(position).line;
}

bool Context::isGivenToProgram(base::NameId name, base::Position definedAt) const {
    const std::string_view text = names.text(name);
    return files.fileAt(definedAt) != tokens.file && (text == program::windowName || program::isAnimationName(text));
}

bool Context::isBuiltIn(const Binding& binding) const {
    return binding.builtIn || files.fileAt(binding.definedAt) != tokens.file;
}

std::string Context::takenBy(base::NameId name, const Binding& existing) const {
    return isBuiltIn(existing)
               ? std::format("`{}` is built in", names.text(name))
               : std::format("`{}` is already defined on line {}", names.text(name), lineOf(existing.definedAt));
}

diagnostics::Reported Context::reportTaken(base::NameId name, base::Span span, const Binding& existing) {
    std::vector<diagnostics::Help> help;
    if (isBuiltIn(existing)) {
        help.push_back({.text = "pick another name"});
    }
    return reportError(diagnostics::Kind::alreadyDefined, span, takenBy(name, existing), std::move(help));
}

std::string_view Context::textOf(base::Span span) const {
    return files.textAt(span);
}

// The depth a new copy of the definition, made in `caller`, would have: one more than the nearest copy of the same
// definition among the copies whose calls led here, or 1. The walk grows with that chain, which the limit bounds. An
// unnamed function with other types put in counts as the one it is made from.
std::uint32_t Context::copyDepth(std::uint32_t definition, std::optional<std::uint32_t> caller) const {
    const auto originOf = [&](std::uint32_t id) { return functions[id].madeFrom.value_or(id); };
    for (std::optional<std::uint32_t> at = caller; at; at = copies[*at].madeIn) {
        if (originOf(copies[*at].definition) == originOf(definition) && copies[*at].given.empty()) {
            return copies[*at].depth + 1;
        }
    }
    return 1;
}

std::uint32_t Context::makeCheckCopy(std::uint32_t definition, std::vector<program::Type> fieldTypes,
                                     std::optional<base::Span> madeBy, std::optional<std::uint32_t> madeIn) {
    FunctionInfo& info = functions[definition];
    program::FunctionId function;
    if (!checkingWritten) {
        function = program.functions.push({.name = names.find("check").value(),
                                           .structName = info.name,
                                           .at = info.nameSpan.start,
                                           .parameterCount = static_cast<std::uint32_t>(info.parameterNames.size())});
    }
    const auto id = static_cast<std::uint32_t>(copies.size());
    copies.push_back({.definition = definition,
                      .scratch = checkingWritten,
                      .function = function,
                      .parameterTypes = std::move(fieldTypes),
                      .returnType = program::Type::nothing,
                      .checks = true,
                      .madeBy = madeBy,
                      .madeIn = madeIn});
    (checkingWritten ? info.writtenCopy : info.checkCopy) = id;
    return id;
}

namespace {

// Which of a copy's parameters say `keep`; a filler's, of those its call gives, in their order.
std::vector<bool> givenKeeps(const FunctionInfo& info, const std::vector<bool>& given) {
    std::vector<bool> keeps;
    for (std::size_t index = 0; index < info.parameterKeeps.size(); ++index) {
        if (given.empty() || given[index]) {
            keeps.push_back(info.parameterKeeps[index]);
        }
    }
    return std::ranges::contains(keeps, true) ? keeps : std::vector<bool>{};
}

} // namespace

// Found among the definition's own copies, or its fillers, so the search grows with how many types and shapes it is
// called with, not with the program.
std::optional<std::uint32_t> Context::copyFor(std::uint32_t definition,
                                              const std::vector<program::Type>& parameterTypes,
                                              std::optional<base::Span> call, std::optional<std::uint32_t> caller,
                                              const std::vector<bool>& given, bool givesPlaces, bool forConst) {
    // A filler is never seen: a copy it calls counts as made by the filler's own call.
    if (caller && !copies[*caller].given.empty()) {
        call = copies[*caller].madeBy;
        caller = copies[*caller].madeIn;
    }
    FunctionInfo& info = functions[definition];
    const bool filler = !given.empty();
    // A function with every type or interface written is checked where it is written, for every call at once.
    if (checkingWritten && !filler && !givesPlaces && info.writtenCopy &&
        !std::ranges::contains(info.standIns, program::Type::nothing)) {
        return info.writtenCopy;
    }
    for (const std::uint32_t id : filler ? info.fillers : info.copies) {
        // One made early to check a function where it is written is none of the program's.
        const bool usable = checkingWritten || !copies[id].scratch;
        if (usable && copies[id].parameterTypes == parameterTypes && copies[id].given == given &&
            copies[id].givesPlaces == givesPlaces && copies[id].forConst == forConst) {
            return id;
        }
    }
    const bool namedByTypes = std::ranges::any_of(
        info.parameterTypes, [](const std::optional<program::Type>& type) { return !type.has_value(); });
    // An unnamed function has the types of the body it is made in, even `() => x`, which has no inputs.
    const bool dependsOnCall = namedByTypes || info.isUnnamed;
    // A filler's depth is its copy's, checked when the filler calls it.
    const std::uint32_t depth = dependsOnCall && !filler ? copyDepth(definition, caller) : 1;
    if (depth > static_cast<std::uint64_t>(checkOptions.maxCopyDepth)) {
        return std::nullopt;
    }
    const std::optional<base::NameId> structName =
        info.methodOf ? std::optional(program.types.shape(*info.methodOf).structName) : std::nullopt;
    program::FunctionId function;
    if (!checkingWritten) {
        function = program.functions.push({.name = info.name,
                                           .structName = structName,
                                           .symbol = info.symbol ? lex::spelling(*info.symbol) : "",
                                           .written = info.written,
                                           .at = info.nameSpan.start,
                                           .namedByTypes = namedByTypes && !filler,
                                           .fillsDefaults = filler,
                                           .keepsGiven = filler && info.builds,
                                           .keeps = givenKeeps(info, given),
                                           .givesPlaces = givesPlaces});
    }
    const auto id = static_cast<std::uint32_t>(copies.size());
    // A filler's mistakes, in a default, are held with a note naming its call even with every type written.
    const bool held = dependsOnCall || filler;
    copies.push_back({.definition = definition,
                      .scratch = checkingWritten,
                      .function = function,
                      .parameterTypes = parameterTypes,
                      .returnType = writtenReturn(info, parameterTypes, given),
                      .madeBy = held ? call : std::nullopt,
                      .madeIn = held ? caller : std::nullopt,
                      .depth = depth,
                      .given = given,
                      .forConst = forConst,
                      .givesPlaces = givesPlaces});
    checksLists = checksLists || (givesPlaces && anyChecks);
    if (info.returnsLook) {
        copies[id].looksInto = looksAllowed(parameterTypes, *copies[id].returnType);
        copies[id].givesNew = true;
    }
    // A small one is a value of the caller's own but in the copy giving back places (numbers_given_back.cpp).
    if (info.returnsMut && (givesPlaces || program.types.holdsList(*copies[id].returnType))) {
        copies[id].looksInto = changesAllowed(info, parameterTypes, given, *copies[id].returnType);
        copies[id].givesWholes = !info.returnsSlice;
        copies[id].givesWindows = info.returnsSlice;
        copies[id].mayGiveWindow = info.returnsSlice;
    }
    (filler ? info.fillers : info.copies).push_back(id);
    return id;
}

std::uint32_t Context::copyWhereWritten(std::uint32_t definition) {
    if (!functions[definition].writtenCopy) {
        const bool outer = std::exchange(checkingWritten, true);
        const std::vector<program::Type> standIns = functions[definition].standIns;
        functions[definition].writtenCopy = copyFor(definition, standIns);
        checkingWritten = outer;
    }
    return functions[definition].writtenCopy.value();
}

namespace {

// A warning whose truth depends on the type, so a copy alone can't say the line is wrong: "always true" for a u8 is a
// real test for an i64 (docs/design/comparisons.md).
bool holdsOnlyIfEveryCopy(diagnostics::Kind kind) {
    return kind == diagnostics::Kind::alwaysTrueOrFalse;
}

// The parameter whose default holds the place, if any: after its name, before the next one's or the `:=`.
std::optional<std::size_t> defaultAt(const FunctionInfo& info, base::Position at) {
    for (std::size_t index = 0; index < info.defaults.size(); ++index) {
        const base::Position end =
            index + 1 < info.defaults.size() ? info.parameterSpans[index + 1].start : info.bodyStart;
        if (info.defaults[index] && at > info.parameterSpans[index].start && at < end) {
            return index;
        }
    }
    return std::nullopt;
}

// Checked where its function is written, so what it tells holds for every call.
bool isWrittenCopy(const CopyInfo& copy) {
    return copy.scratch && !copy.madeBy;
}

// The receipt of the mistake told where a function is written that this copy's mistake comes of, if any: on the way
// out to the script there is a call of that function, and it, or a helper below it, failed there.
std::optional<diagnostics::Reported> toldWhereWritten(const Context& context, std::uint32_t failing) {
    std::optional<diagnostics::Reported> failed = std::nullopt;
    for (std::optional<std::uint32_t> at = failing; at; at = context.copies[*at].madeIn) {
        const FunctionInfo& own = context.functions[context.copies[*at].definition];
        // A kind's checks, `Pair[f64]`'s, are its struct's, checked where written.
        const FunctionInfo& definition =
            context.copies[*at].checks && own.oneKindOf ? context.functions[*own.oneKindOf] : own;
        failed = failed ? failed : definition.failedWhereWritten;
        const auto unnamed = context.unnamedFailedWhereWritten.find(definition.nodes.begin);
        if (definition.isUnnamed && unnamed != context.unnamedFailedWhereWritten.end()) {
            return unnamed->second;
        }
        if (failed && definition.writtenCopy && !isWrittenCopy(context.copies[*at])) {
            return failed;
        }
    }
    return std::nullopt;
}

} // namespace

diagnostics::Reported Context::reportError(diagnostics::Kind kind, base::Span span, std::string message,
                                           std::vector<diagnostics::Help> help) {
    assert(diagnostics::severity(kind) == diagnostics::Severity::error);
    return report(kind, span, std::move(message), std::move(help)).value();
}

std::optional<diagnostics::Reported> Context::report(diagnostics::Kind kind, base::Span span, std::string message,
                                                     std::vector<diagnostics::Help> help) {
    diagnostics::Diagnostic diagnostic = {
        .kind = kind, .span = span, .message = std::move(message), .help = std::move(help)};
    const bool error = diagnostics::severity(kind) == diagnostics::Severity::error;
    if (!error && !openBodies.empty() && copies[openBodies.back()].givesPlaces) {
        // Told by the copy with the same body.
        return std::nullopt;
    }
    const std::optional<diagnostics::Reported> told = reportIn(std::move(diagnostic), error);
    if (error && !openBodies.empty()) {
        copies[openBodies.back()].failed = told;
    }
    return told;
}

// Told now, or held where the body being checked is one of several copies.
std::optional<diagnostics::Reported> Context::reportIn(diagnostics::Diagnostic diagnostic, bool error) {
    const diagnostics::Kind kind = diagnostic.kind;
    const base::Span span = *diagnostic.span;
    if (openBodies.empty() || (!copies[openBodies.back()].madeBy && !copies[openBodies.back()].scratch)) {
        const std::optional<diagnostics::Reported> told = collector.report(std::move(diagnostic));
        latestTold = told ? told : latestTold;
        return told;
    }
    const std::uint32_t copy = openBodies.back();
    if (copies[copy].scratch) {
        const FunctionInfo& definition = functions[copies[copy].definition];
        // A default's own mistakes were told when the defaults were checked: that message's receipt covers this one.
        // One that check didn't tell is told here, so no mistake goes untold.
        const std::optional<std::size_t> inDefault = defaultAt(definition, span.start);
        if (!copies[copy].madeBy && inDefault) {
            const std::optional<diagnostics::Reported> toldThere = definition.brokenDefaults[*inDefault];
            if (toldThere || !error) {
                return toldThere;
            }
            return collector.report(std::move(diagnostic));
        }
        // What depends on one copy's types is the program's copies' to tell; only warnings are such.
        if (copies[copy].madeBy && holdsOnlyIfEveryCopy(kind)) {
            assert(!error);
            return std::nullopt;
        }
    }
    const std::optional<diagnostics::Reported> receipt = holdCopyMessage(copy, std::move(diagnostic));
    if (copies[copy].scratch && error) {
        FunctionInfo& definition = functions[copies[copy].definition];
        // An uncalled unnamed function of the program's own bodies is told of here too, but not where it is written.
        const std::optional<std::uint32_t> maker = definition.madeInCopy;
        const bool whereWritten = !copies[copy].inputsUnknown || (maker && copies[*maker].scratch);
        if (whereWritten) {
            definition.failedWhereWritten = receipt;
            if (copies[copy].inputsUnknown && !copies[copy].madeBy) {
                unnamedFailedWhereWritten.try_emplace(definition.nodes.begin, *receipt);
            }
        }
    }
    return receipt;
}

std::optional<diagnostics::Reported> Context::holdCopyMessage(std::uint32_t copy, diagnostics::Diagnostic diagnostic) {
    const base::Span span = *diagnostic.span;
    const auto [at, added] = copyMessageAt.try_emplace(
        {span.start.value, span.length, diagnostic.kind, diagnostic.message}, copyMessages.size());
    if (added) {
        const bool error = diagnostics::severity(diagnostic.kind) == diagnostics::Severity::error;
        copyMessages.push_back({.message = std::move(diagnostic),
                                .copies = {copy},
                                .held = error ? std::optional(collector.hold()) : std::nullopt});
    } else if (std::ranges::find(copyMessages[at->second].copies, copy) == copyMessages[at->second].copies.end()) {
        copyMessages[at->second].copies.push_back(copy);
    }
    const std::optional<diagnostics::Held>& held = copyMessages[at->second].held;
    return held ? std::optional(held->receipt) : std::nullopt;
}

namespace {

// "x is an i64 and y is a bool": each parameter whose type was left out, as this copy has it; a filler's given
// ones only.
std::string untypedParameters(const Context& context, const CopyInfo& copy) {
    const FunctionInfo& info = context.functions[copy.definition];
    std::vector<std::string> parts;
    std::size_t next = 0;
    for (std::size_t index = 0; index < info.parameterTypes.size(); ++index) {
        if (!copy.given.empty() && !copy.given[index]) {
            continue;
        }
        const program::Type type = copy.parameterTypes[next++];
        // Nothing for an input of an unnamed function no call gave one.
        if (!info.parameterTypes[index] && type != program::Type::nothing) {
            parts.push_back(
                std::format("{} is {}", context.names.text(info.parameterNames[index]), context.describe(type)));
        }
    }
    std::string text;
    for (std::size_t index = 0; index < parts.size(); ++index) {
        const bool last = index + 1 == parts.size();
        text += index == 0 ? "" : (last ? " and " : ", ");
        text += parts[index];
    }
    return text;
}

// "x is an f64 where the call leaves out `y`": a filler's note, its given parameters' types left out named.
std::string fillerNote(const Context& context, const CopyInfo& filler) {
    const FunctionInfo& info = context.functions[filler.definition];
    std::vector<std::string_view> leftOut;
    for (std::size_t index = 0; index < filler.given.size(); ++index) {
        if (!filler.given[index]) {
            leftOut.push_back(context.names.text(info.parameterNames[index]));
        }
    }
    const std::string untyped = untypedParameters(context, filler);
    const std::string leaves = std::format("the call leaves out {}", listed(leftOut));
    return untyped.empty() ? leaves : std::format("{} where {}", untyped, leaves);
}

// A note for each call from the copy out to the script, nearest first; past the limit, the nearest half and the
// furthest half with a note counting those between, as Clang's (docs/design/functions.md).
std::vector<diagnostics::Note> callNotes(const Context& context, std::uint32_t failing) {
    std::vector<diagnostics::Note> chain;
    for (std::optional<std::uint32_t> at = failing; at && context.copies[*at].madeBy; at = context.copies[*at].madeIn) {
        const CopyInfo& copy = context.copies[*at];
        if (!copy.given.empty()) {
            chain.push_back({.text = fillerNote(context, copy), .span = copy.madeBy});
            continue;
        }
        const std::string untyped = untypedParameters(context, copy);
        if (untyped.empty()) {
            // `() => x` has no types of its own to tell.
            continue;
        }
        const std::string which =
            at == failing ? "this copy"
                          : std::format("this copy of `{}`", context.nameOf(context.functions[copy.definition]));
        chain.push_back({.text = std::format("{} in {}, made by the call", untyped, which), .span = copy.madeBy});
    }
    const auto limit = static_cast<std::size_t>(context.checkOptions.maxCallNotes);
    if (limit == 0 || chain.size() <= limit) {
        return chain;
    }
    const std::size_t nearest = (limit + 1) / 2;
    const std::size_t furthest = limit / 2;
    const std::size_t skipped = chain.size() - nearest - furthest;
    std::vector<diagnostics::Note> shown(chain.begin(), chain.begin() + static_cast<std::ptrdiff_t>(nearest));
    shown.push_back({.text = std::format("{} more call{} between these; `--set maxCallNotes=0` shows every one",
                                         skipped, skipped == 1 ? "" : "s")});
    shown.insert(shown.end(), chain.end() - static_cast<std::ptrdiff_t>(furthest), chain.end());
    return shown;
}

} // namespace

namespace {

// For each place a type-dependent warning was held: the copies warning there, whatever their words.
std::map<std::pair<std::uint32_t, std::uint32_t>, std::vector<std::uint32_t>>
copiesWarningAt(const std::vector<CopyMessage>& held) {
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::vector<std::uint32_t>> warning;
    for (const CopyMessage& message : held) {
        if (holdsOnlyIfEveryCopy(message.message.kind)) {
            const base::Span span = *message.message.span;
            std::ranges::copy(message.copies, std::back_inserter(warning[{span.start.value, span.length}]));
        }
    }
    return warning;
}

} // namespace

std::size_t Context::errorsSoFar() const {
    const auto held = std::ranges::count_if(copyMessages, [](const CopyMessage& message) {
        return diagnostics::severity(message.message.kind) == diagnostics::Severity::error;
    });
    return collector.errorCount() + static_cast<std::size_t>(held);
}

void Context::tellHeld(CopyMessage& held) {
    if (held.held) {
        collector.keep(held.held->promise, std::move(held.message));
        return;
    }
    collector.report(std::move(held.message));
}

void Context::reportCopyMessages() {
    const auto warning = copiesWarningAt(copyMessages);
    for (CopyMessage& held : copyMessages) {
        // Told where its function is written, it holds whatever the call: no notes.
        if (std::ranges::any_of(held.copies, [&](std::uint32_t copy) { return isWrittenCopy(copies[copy]); })) {
            tellHeld(held);
            continue;
        }
        // A copy whose mistake comes of one told where its function is written is covered by that message. A scratch
        // copy's own is that telling, never covered: else a message could be taken as covered by itself, and go untold.
        std::optional<diagnostics::Reported> cover = std::nullopt;
        std::erase_if(held.copies, [&](std::uint32_t copy) {
            if (copies[copy].scratch) {
                return false;
            }
            const std::optional<diagnostics::Reported> told = toldWhereWritten(*this, copy);
            cover = cover ? cover : told;
            return told.has_value();
        });
        if (held.copies.empty()) {
            if (held.held) {
                collector.drop(held.held->promise, *cover);
            }
            continue;
        }
        if (holdsOnlyIfEveryCopy(held.message.kind)) {
            // Warnings only, so nothing is owed for one left out.
            assert(!held.held);
            const base::Span span = *held.message.span;
            const std::size_t warned = warning.at({span.start.value, span.length}).size();
            const CopyInfo& first = copies[held.copies.front()];
            const FunctionInfo& definition = functions[first.definition];
            const auto made = std::ranges::count_if(
                first.given.empty() ? definition.copies : definition.fillers,
                [&](std::uint32_t copy) { return !copies[copy].scratch && !copies[copy].givesPlaces; });
            if (std::cmp_less(warned, made)) {
                continue;
            }
        }
        for (const std::uint32_t copy : held.copies) {
            std::ranges::move(callNotes(*this, copy), std::back_inserter(held.message.notes));
        }
        tellHeld(held);
    }
    // Every held error was told or covered: one left owing is a mistake untold.
    assert(collector.unkept() == 0);
    copyMessages.clear();
    copyMessageAt.clear();
}

std::string Context::describe(program::Type type) const {
    if (!program::isBuilt(type)) {
        return check::describe(type);
    }
    if (program.types.isFunction(type) || program.types.shape(type).kind == program::BuiltKind::signature) {
        return describeFunction(type);
    }
    if (program.types.isNothing(type)) {
        return "nothing";
    }
    const std::string name = program.types.name(type, names, static_cast<std::size_t>(checkOptions.maxTypeDepth));
    if (program.types.isTuple(type)) {
        return "a tuple " + name;
    }
    return program::withArticle(name);
}

std::optional<diagnostics::Help> Context::closeName(base::NameId name, base::Span span) const {
    if (names.text(name) == "len") {
        if (std::optional<diagnostics::Help> dotted = lengthWithADot(span)) {
            return dotted;
        }
    }
    std::vector<std::string_view> candidates;
    std::vector<std::string> where;
    for (const BuiltIn& builtIn : builtIns()) {
        candidates.push_back(builtIn.text);
        where.emplace_back("It's built in");
    }
    for (const base::NameId inReach : scopes.namesInReach()) {
        const Binding& binding = scopes.find(inReach);
        if (!binding.builtIn) {
            candidates.push_back(names.text(inReach));
            where.push_back(isBuiltIn(binding) ? "It's built in"
                                               : std::format("It's defined on line {}", lineOf(binding.definedAt)));
        }
    }
    const std::optional<std::size_t> closest = closestName(names.text(name), candidates);
    if (!closest) {
        return std::nullopt;
    }
    const std::string_view candidate = candidates[*closest];
    return diagnostics::Help{.text = std::format("did you mean `{}`? {}", candidate, where[*closest]),
                             .fix = diagnostics::Fix{.edits = {{.span = span, .text = std::string(candidate)}}}};
}

diagnostics::Reported Context::reportUnknown(base::NameId name, base::Span span) {
    return reportUnknown(name, span, closeName(name, span));
}

diagnostics::Reported Context::reportUnknown(base::NameId name, base::Span span,
                                             std::optional<diagnostics::Help> meant) {
    std::vector<diagnostics::Help> help;
    if (meant) {
        help.push_back(std::move(*meant));
    }
    return reportError(diagnostics::Kind::unknownName, span, std::format("`{}` isn't defined", names.text(name)),
                       std::move(help));
}

// From `start` to where the last of these nodes ends.
base::Span Context::spanUpTo(base::Position start, std::uint32_t begin, std::uint32_t end) const {
    std::uint32_t last = start.value;
    for (std::uint32_t node = begin; node < end; ++node) {
        const base::Span span = nodeSpan(node);
        last = std::max(last, span.start.value + span.length);
    }
    return {.start = start, .length = last - start.value};
}

std::string listed(const std::vector<std::string_view>& names) {
    std::string text;
    for (std::size_t index = 0; index < names.size(); ++index) {
        const char* before = index == 0 ? "" : index + 1 == names.size() ? " and " : ", ";
        text += std::format("{}`{}`", before, names[index]);
    }
    return text;
}

base::Span joined(base::Span first, base::Span last) {
    return {.start = first.start, .length = last.start.value + last.length - first.start.value};
}

std::string describe(program::Type type) {
    switch (type) {
    case program::Type::nothing:
        return "nothing";
    // Silent wherever met, so never in a message; said plainly if one slips through.
    case program::Type::error:
    case program::Type::unknown:
        return "an unknown type";
    case program::Type::boolean:
        return "a bool";
    default:
        break;
    }
    // "a u8" but "an i8" and "an f32": the article goes by the sound of the first letter.
    const std::string_view name = program::nameOf(type);
    return std::string(name.front() == 'u' ? "a " : "an ") + std::string(name);
}

std::vector<BuiltIn> builtIns() {
    std::vector<BuiltIn> words = {
        {.text = "print", .kind = BindingKind::print},
        {.text = "wrap", .kind = BindingKind::wrap},
        {.text = "inf", .kind = BindingKind::infinity},
        {.text = "nan", .kind = BindingKind::notANumber},
        {.text = "pi", .kind = BindingKind::pi},
        // The Greek letter: a name, not a symbol, as a longer name may hold it.
        {.text = "\U000003C0", .kind = BindingKind::pi},
    };
    for (const MathsName& maths : mathsNames()) {
        words.push_back(
            {.text = maths.text, .kind = BindingKind::maths, .id = static_cast<std::uint32_t>(maths.function)});
    }
    for (auto type = static_cast<std::uint32_t>(program::Type::i8);
         type <= static_cast<std::uint32_t>(program::Type::f64); ++type) {
        words.push_back(
            {.text = program::nameOf(static_cast<program::Type>(type)), .kind = BindingKind::type, .id = type});
    }
    words.push_back({.text = program::nameOf(program::Type::boolean),
                     .kind = BindingKind::type,
                     .id = static_cast<std::uint32_t>(program::Type::boolean)});
    words.push_back(
        {.text = "Interval", .kind = BindingKind::box, .id = static_cast<std::uint32_t>(program::BuiltKind::interval)});
    words.push_back(
        {.text = "Range", .kind = BindingKind::box, .id = static_cast<std::uint32_t>(program::BuiltKind::range)});
    words.push_back(
        {.text = "List", .kind = BindingKind::box, .id = static_cast<std::uint32_t>(program::BuiltKind::list)});
    words.push_back({.text = "Ordered", .kind = BindingKind::interface});
    return words;
}

namespace {

// "an interval's ends", "a range's points": what a box's label gives the type of.
std::string_view partsOf(program::BuiltKind kind) {
    return kind == program::BuiltKind::interval ? "an interval's ends" : "a range's points";
}

// The type a box's example label holds: `Interval[f64]`, `Range[i64]`, `List[f64]`.
std::string_view exampleLabel(program::BuiltKind kind) {
    return kind == program::BuiltKind::range ? "i64" : "f64";
}

} // namespace

TypeRead Context::boxType(program::BuiltKind kind, base::Span labelSpan, const std::vector<LabelPart>& parts) {
    const std::string_view label = textOf(labelSpan);
    const std::string example = std::format("as in `{}[{}]`", label, exampleLabel(kind));
    if (parts.size() > 1) {
        return std::unexpected(reportError(diagnostics::Kind::notAType, parts[1].span,
                                           std::format("`{}` takes one type, {}", label, example)));
    }
    const LabelPart& part = parts.front();
    if (part.brokenBy) {
        return std::unexpected(*part.brokenBy);
    }
    const bool isList = kind == program::BuiltKind::list;
    if (!part.type) {
        return std::unexpected(
            reportError(diagnostics::Kind::notAType, part.span,
                        std::format("a {}'s label is a type, {}", isList ? "list" : "box", example)));
    }
    if (isList) {
        if (const std::optional<std::string> why = notListedYet(program.types, *part.type)) {
            return std::unexpected(reportError(diagnostics::Kind::notBuiltYet, part.span, *why));
        }
        return program.types.intern({.kind = kind, .element = *part.type});
    }
    if (!program::isNumber(*part.type)) {
        return std::unexpected(
            reportError(diagnostics::Kind::notAType, part.span,
                        std::format("{} are numbers, so its label is a number type", partsOf(kind))));
    }
    return program.types.intern({.kind = kind, .element = *part.type});
}

diagnostics::Reported Context::reportBareBox(program::BuiltKind kind, base::Span span) {
    const std::string_view label = textOf(span);
    const std::string_view what = kind == program::BuiltKind::interval ? "its ends"
                                  : kind == program::BuiltKind::range  ? "its points"
                                                                       : "its elements";
    return reportError(
        diagnostics::Kind::notAType, span,
        std::format("`{}` needs the type of {}, as in `{}[{}]`", label, what, label, exampleLabel(kind)));
}

} // namespace check
