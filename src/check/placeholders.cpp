#include "check/checker.h"
#include "check/suggest.h"

#include <algorithm>
#include <format>
#include <vector>

// A function taking an interface, or with blanks, uses only what is asked for (the user's rule,
// docs/design/interfaces.md). Its body is checked once with a placeholder for each: a type like a struct whose fields,
// methods and operators are just those asked for (docs/architecture/interface-check.md).

namespace check {

using program::Type;

// A type no value has, standing for any type that fits, as ThisType does in an interface. What it can do is given once
// every first line is read (fillPlaceholder).
Type Context::newPlaceholder(base::NameId name) {
    placeholders.push_back({.like = {.nodes = {}, .name = name, .nameSpan = {}}});
    return program.types.intern({.kind = program::BuiltKind::structure,
                                 .structName = name,
                                 .definition = noDefinition - static_cast<std::uint32_t>(placeholders.size())});
}

bool Context::isPlaceholder(Type type) const {
    if (!program.types.isStruct(type)) {
        return false;
    }
    const std::uint32_t definition = program.types.shape(type).definition;
    return definition != noDefinition && noDefinition - definition <= placeholders.size();
}

const Placeholder& Context::placeholder(Type type) const {
    return placeholders[noDefinition - program.types.shape(type).definition - 1];
}

// Whether a written number can be one: asked for by `writtenWhole -> ThisType` or `writtenDecimal -> ThisType`. What
// takes a decimal takes a whole number, as everywhere.
bool Context::takesWritten(Type type, OperandKind number) const {
    if (!isPlaceholder(type)) {
        return number == OperandKind::wholeNumber ? program::isNumber(type) : program::isDecimal(type);
    }
    const Placeholder& stands = placeholder(type);
    return stands.takesDecimal || (stands.takesWhole && number == OperandKind::wholeNumber);
}

namespace {

// What the interfaces ask for, made the placeholder's own. A thing two of them ask for is the first's.
void fillPlaceholder(Context& context, Type type, std::vector<std::uint32_t> interfaces,
                     std::optional<std::uint32_t> unnamedOf = std::nullopt, bool ofStruct = false) {
    std::vector<Type> fields;
    std::vector<base::NameId> names;
    const std::size_t at = Context::noDefinition - context.program.types.shape(type).definition - 1;
    Placeholder stands = {.like = {.nodes = {}, .name = context.placeholders[at].like.name, .nameSpan = {}}};
    for (const std::uint32_t interface : interfaces) {
        for (const FunctionInfo& line : context.interfaces[interface].asked) {
            if (line.asksWritten) {
                stands.takesWhole = stands.takesWhole || *line.asksWritten == OperandKind::wholeNumber;
                stands.takesDecimal = stands.takesDecimal || *line.asksWritten == OperandKind::decimalNumber;
                continue;
            }
            if (line.asksField) {
                if (!std::ranges::contains(names, line.name)) {
                    names.push_back(line.name);
                    fields.push_back(context.withThisType(*line.writtenReturnType, type));
                }
                continue;
            }
            FunctionInfo asked = line;
            asked.returnWritten = true;
            asked.writtenReturnType = context.withThisType(line.writtenReturnType.value_or(Type::nothing), type);
            for (std::optional<Type>& parameter : asked.parameterTypes) {
                parameter = context.withThisType(*parameter, type);
            }
            const auto id = static_cast<std::uint32_t>(context.functions.size());
            if (asked.symbol) {
                std::vector<std::uint32_t>& versions =
                    context.operators[{*asked.symbol, asked.parameterTypes.size(), type}];
                const bool known = std::ranges::any_of(versions, [&](std::uint32_t version) {
                    return context.functions[version].parameterTypes == asked.parameterTypes;
                });
                if (known) {
                    continue;
                }
                versions.push_back(id);
            } else {
                const auto known = std::ranges::find_if(stands.like.methods, [&](std::uint32_t method) {
                    return context.functions[method].name == asked.name;
                });
                if (known != stands.like.methods.end()) {
                    // What fits both takes a slice where either gives one.
                    std::vector<std::optional<lex::TokenIndex>>& slices = context.functions[*known].parameterSlices;
                    for (std::size_t index = 0; index < std::min(slices.size(), asked.parameterSlices.size());
                         ++index) {
                        slices[index] = slices[index] ? slices[index] : asked.parameterSlices[index];
                    }
                    continue;
                }
                asked.methodOf = type;
                stands.like.methods.push_back(id);
            }
            context.functions.push_back(std::move(asked));
        }
    }
    stands.interfaces = std::move(interfaces);
    stands.unnamedOf = unnamedOf;
    stands.ofStruct = ofStruct;
    context.placeholders[at] = std::move(stands);
    context.program.types.setFields(type, std::move(fields), std::move(names));
}

// The cause of the first interface among them with a mistake in its lines, if any has one.
std::optional<ErrorCause> brokenAmong(const Context& context, const std::vector<std::uint32_t>& interfaces) {
    for (const std::uint32_t interface : interfaces) {
        if (context.interfaces[interface].brokenBy) {
            return context.interfaces[interface].brokenBy;
        }
    }
    return std::nullopt;
}

// A placeholder left unfilled for a mistake told: what is asked of it is accepted in silence.
void leaveUnfilled(Context& context, Type type, ErrorCause cause) {
    context.placeholders[Context::noDefinition - context.program.types.shape(type).definition - 1].like.breakSignature(
        cause);
}

} // namespace

// A placeholder made and filled at once, once every first line is read: for a question asked while checking.
Type Context::placeholderFitting(base::NameId name, std::vector<std::uint32_t> fitted) {
    const Type type = newPlaceholder(name);
    if (const std::optional<ErrorCause> broken = brokenAmong(*this, fitted)) {
        leaveUnfilled(*this, type, *broken);
    } else {
        fillPlaceholder(*this, type, std::move(fitted));
    }
    return type;
}

/*
 * Each function to check where it is written gets its parameters' types there (FunctionInfo::standIns): the one
 * written, each blank in it its placeholder, or one for a parameter's interface. Functions share the latter, so a
 * helper they all call is checked once; two parameters of one function never do, as they may be two types. A struct
 * with blanks gets its fields' types there, for its defaults. Grows with what those functions ask for.
 */
void Context::givePlaceholders() {
    // For an interface and how many parameters before it take the same one.
    std::map<std::pair<std::uint32_t, std::size_t>, Type> shared;
    const std::size_t count = functions.size();
    for (std::size_t id = 0; id < count; ++id) {
        const std::vector<std::optional<std::uint32_t>> taken = functions[id].parameterInterfaces;
        const std::vector<Blank> blanks = functions[id].blanks;
        const std::vector<std::optional<Type>> signatures = functions[id].parameterSignatures;
        const bool asks = !blanks.empty() || std::ranges::any_of(signatures, &std::optional<Type>::has_value) ||
                          std::ranges::any_of(taken, &std::optional<std::uint32_t>::has_value);
        if (!asks) {
            continue;
        }
        std::optional<ErrorCause> broken = functions[id].brokenSignature;
        for (const Blank& blank : blanks) {
            broken = broken ? broken : brokenAmong(*this, blank.interfaces);
        }
        for (const std::optional<std::uint32_t>& interface : taken) {
            broken = broken || !interface ? broken : interfaces[*interface].brokenBy;
        }
        if (broken) {
            for (const Blank& blank : blanks) {
                leaveUnfilled(*this, blank.placeholder, *broken);
            }
            continue;
        }
        for (const Blank& blank : blanks) {
            fillPlaceholder(*this, blank.placeholder, blank.interfaces, blank.unnamedOf, blank.ofStruct);
        }
        // A copy: filling adds to `functions`.
        const std::vector<Implemented> implemented = functions[id].implemented;
        for (const Implemented& line : implemented) {
            for (const Blank& blank : line.blanks) {
                if (const std::optional<ErrorCause> brokenLine = brokenAmong(*this, blank.interfaces)) {
                    leaveUnfilled(*this, blank.placeholder, *brokenLine);
                } else {
                    fillPlaceholder(*this, blank.placeholder, blank.interfaces);
                }
            }
        }
        std::vector<Type> standIns;
        for (std::size_t index = 0; index < taken.size(); ++index) {
            if (const std::optional<Type> pattern = functions[id].parameterPatterns[index]) {
                standIns.push_back(*pattern);
                continue;
            }
            if (signatures[index]) {
                standIns.push_back(anyFunction(*signatures[index], functions[id].parameterNames[index]));
                continue;
            }
            if (!taken[index]) {
                standIns.push_back(functions[id].parameterTypes[index].value_or(Type::nothing));
                continue;
            }
            const auto before =
                std::count(taken.begin(), taken.begin() + static_cast<std::ptrdiff_t>(index), taken[index]);
            const auto [found, isNew] =
                shared.try_emplace({*taken[index], static_cast<std::size_t>(before)}, Type::nothing);
            if (isNew) {
                found->second = newPlaceholder(interfaces[*taken[index]].name);
                fillPlaceholder(*this, found->second, {*taken[index]});
            }
            standIns.push_back(found->second);
        }
        functions[id].standIns = std::move(standIns);
    }
}

// "`HasArea` doesn't ask", "`A` and `B` don't ask"; or a `T` with nothing asked of it.
std::string Context::doesntAsk(Type type, std::string_view what) const {
    const Placeholder& stands = placeholder(type);
    if (stands.interfaces.empty()) {
        const std::string owner =
            stands.unnamedOf ? std::format("the `{}`'s ", names.text(functions[*stands.unnamedOf].name)) : "";
        return std::format("{}`{}` can be any type, so it may have no {}", owner, names.text(stands.like.name), what);
    }
    std::vector<std::string_view> asking;
    for (const std::uint32_t interface : stands.interfaces) {
        asking.push_back(names.text(interfaces[interface].name));
    }
    const bool one = asking.size() == 1;
    return std::format("{} {} ask for {}, so not every type that implements {} has one", listed(asking),
                       one ? "doesn't" : "don't", what, one ? "it" : "them");
}

// Where to ask for it: the interface, one of the file's own, or a condition on a `T` that has none.
diagnostics::Help Context::askHelp(Type type, std::string_view line) const {
    const Placeholder& stands = placeholder(type);
    if (stands.interfaces.empty() && stands.unnamedOf) {
        // `p: Entry`: its blanks named, the one meant with the condition.
        const FunctionInfo& structure = functions[*stands.unnamedOf];
        std::string blanks;
        std::string conditions;
        for (const Blank& blank : structure.blanks) {
            const std::string name = (blanks.empty() ? "" : ", ") + std::string(names.text(blank.name));
            blanks += name;
            conditions += name + (blank.name == stands.like.name ? ": Asks" : "");
        }
        return {.text =
                    std::format("name it and give it a condition, as in `[{}](p: {}[{}])`, with `Asks` holding `{}`",
                                conditions, names.text(structure.name), blanks, line)};
    }
    if (stands.interfaces.empty() && stands.ofStruct) {
        return {
            .text = std::format(
                R"(give `{0}` a condition before the `:=`, as in `where {0}: Asks`, with an interface `Asks` holding `{1}`)",
                names.text(stands.like.name), line)};
    }
    if (stands.interfaces.empty()) {
        return {.text =
                    std::format("give `{0}` a condition, as in `[{0}: Asks]`, with an interface `Asks` holding `{1}`",
                                names.text(stands.like.name), line)};
    }
    const auto own = std::ranges::find_if(stands.interfaces, [&](std::uint32_t id) { return !interfaces[id].builtIn; });
    if (own == stands.interfaces.end()) {
        return {.text = std::format("`{}` is built in, so ask for it in an interface of your own, as in `{}`",
                                    names.text(interfaces[stands.interfaces.front()].name), line)};
    }
    return {.text = std::format("ask for it in `{1}`, as in `{0}`", line, names.text(interfaces[*own].name))};
}

// `x.radius` or `x.area()`, not asked for: the closest thing that is, as a fix.
diagnostics::Reported BodyChecker::reportFieldNotAsked(Type type, std::uint32_t node) {
    const base::NameId name = context.nameAt(node);
    const base::Span span = context.nodeSpan(node);
    std::vector<std::string_view> candidates;
    for (const base::NameId field : context.program.types.shape(type).names) {
        candidates.push_back(context.names.text(field));
    }
    for (const std::uint32_t method : structInfo(type).methods) {
        candidates.push_back(context.names.text(context.functions[method].name));
    }
    const std::string_view text = context.names.text(name);
    std::vector<diagnostics::Help> help;
    if (const std::optional<std::size_t> closest = closestName(text, candidates)) {
        help.push_back({.text = std::format("did you mean `{}`?", candidates[*closest]),
                        .fix = diagnostics::Fix{.edits = {{.span = span, .text = std::string(candidates[*closest])}}}});
    } else {
        const bool isCalled = context.node(node + 1).kind == parse::NodeKind::callStart;
        help.push_back(context.askHelp(type, std::format("{}{} f64", text, isCalled ? "(self) ->" : ":")));
    }
    return context.reportError(diagnostics::Kind::notAskedFor, span, context.doesntAsk(type, std::format("`{}`", text)),
                               std::move(help));
}

// The first side that is a placeholder.
std::optional<Type> BodyChecker::placeholderAmong(const std::vector<Operand>& sides) const {
    for (const Operand& side : sides) {
        if (typeOf(side) && context.isPlaceholder(side.type)) {
            return side.type;
        }
    }
    return std::nullopt;
}

// An operator not asked for between these sides, and the nearest way on.
diagnostics::Reported BodyChecker::reportOperatorNotAsked(lex::TokenKind symbol, base::Span opSpan,
                                                          const std::vector<Operand>& sides) {
    const Type type = placeholderAmong(sides).value();
    const Placeholder& stands = context.placeholder(type);
    // `a > b` asks for a `<`, but is told as written.
    const bool inOrder = symbol == lex::TokenKind::less || symbol == lex::TokenKind::lessEqual;
    const std::string_view text = inOrder ? context.textOf(opSpan) : lex::spelling(symbol);
    const std::vector<std::uint32_t>& versions = context.versionsOf(symbol, sides.size(), type);
    if (versions.empty()) {
        const std::string result = inOrder || symbol == lex::TokenKind::equalEqual ? "bool" : "ThisType";
        const std::string line =
            sides.size() == 1 ? std::format("{}(a: ThisType) -> {}", text, result)
                              : std::format("(a: ThisType) {} (b: ThisType) -> {}", lex::spelling(symbol), result);
        const diagnostics::Help help =
            inOrder && stands.interfaces.empty()
                ? diagnostics::Help{.text = std::format("give `{0}` a condition: `[{0}: Ordered]`",
                                                        context.names.text(stands.like.name))}
                : context.askHelp(type, line);
        return context.reportError(diagnostics::Kind::notAskedFor, opSpan,
                                   context.doesntAsk(type, std::format("`{}`", text)), {help});
    }
    // Two sides: with one, the one version fits.
    const std::string between =
        std::format("`{}` between {} and {}", text, describeOperand(sides[0]), describeOperand(sides[1]));
    std::vector<diagnostics::Help> help;
    const auto written = std::ranges::find_if(sides, [](const Operand& side) { return isConstant(side); });
    const bool twoTypes = typeOf(sides[0]) && typeOf(sides[1]) && sides[0].type != sides[1].type &&
                          context.isPlaceholder(sides[0].type) && context.isPlaceholder(sides[1].type);
    const std::string_view interface = context.names.text(context.interfaces[stands.interfaces.front()].name);
    if (written != sides.end() && !context.takesWritten(type, written->kind)) {
        const bool whole = written->kind == OperandKind::wholeNumber;
        help.push_back(context.askHelp(type, whole ? "writtenWhole -> ThisType" : "writtenDecimal -> ThisType"));
    } else if (twoTypes) {
        help.push_back(
            {.text = std::format("they may be two types; one type for both is `[T: {}](a: T, b: T)`", interface)});
    }
    return context.reportError(diagnostics::Kind::notAskedFor, opSpan,
                               std::format("`{}` doesn't ask for {}", interface, between), std::move(help));
}

// `x^-1` is a decimal for a whole `x`, whatever the interface says `^` gives.
std::optional<diagnostics::Reported> BodyChecker::reportedNegativePower(lex::TokenKind symbol,
                                                                        const std::vector<Operand>& sides) {
    if (symbol != lex::TokenKind::caret || !placeholderAmong({sides.front()}) ||
        sides.back().kind != OperandKind::wholeNumber || sides.back().whole >= base::BigInteger(0)) {
        return std::nullopt;
    }
    return context.reportError(diagnostics::Kind::notAskedFor, sides.back().span,
                               std::format("a whole number to a negative power is a decimal, so this may not be {}",
                                           describe(sides.front().type)));
}

// A call of what an interface asks for. The struct behind it names its parameters itself, so none is given by name.
std::optional<Operand> BodyChecker::reportedNamedForAsked(const FunctionInfo& called,
                                                          const std::vector<Operand>& arguments) {
    const auto named =
        std::ranges::find_if(arguments, [](const Operand& argument) { return argument.argumentName.has_value(); });
    if (!called.isAsked || named == arguments.end()) {
        return std::nullopt;
    }
    return Operand::broken(
        context.reportError(diagnostics::Kind::notAskedFor, named->argumentNameSpan,
                            std::format("each type names `{}`'s parameters itself, so this can't be given by name",
                                        context.names.text(called.name)),
                            {{.text = std::format("take out `{} =`", context.names.text(*named->argumentName))}}));
}

} // namespace check
