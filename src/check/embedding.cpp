#include "check/checker.h"

#include <algorithm>
#include <format>
#include <vector>

// Embedding (docs/design/embedding.md): a field written `use motion: Body` lends its struct what `b.motion.x` reaches,
// read as `b.x` when the struct has no `x` of its own. Finding a name looks through the parts, then their parts, so
// its cost grows with the parts a struct holds, never with the program.

namespace check {

using program::Type;

// The struct's `use` fields that reach the name, in file order: more than one, and it is reached only through each.
std::vector<std::uint32_t> BodyChecker::partsLending(Type type, base::NameId name) const {
    std::vector<std::uint32_t> lenders;
    const std::vector<Type>& parts = context.program.types.shape(type).parts;
    for (const std::uint32_t part : structInfo(type).lends) {
        if (reaches(parts[part], name)) {
            lenders.push_back(part);
        }
    }
    return lenders;
}

// Whether `x.name` means something for a struct of this type: its own field or method, or a part's.
bool BodyChecker::reaches(Type type, base::NameId name) const {
    if (!context.program.types.isStruct(type)) {
        return false;
    }
    if (std::ranges::contains(context.program.types.shape(type).names, name) || methodNamed(type, name)) {
        return true;
    }
    return !partsLending(type, name).empty();
}

// The struct whose own field or method `x.name` is: this one, or the part's that lends it. Itself when nothing reaches
// it, or two parts lend it, so the caller finds it missing.
Type BodyChecker::holderOf(Type type, base::NameId name) const {
    if (!context.program.types.isStruct(type) || std::ranges::contains(context.program.types.shape(type).names, name) ||
        methodNamed(type, name)) {
        return type;
    }
    const std::vector<std::uint32_t> lenders = partsLending(type, name);
    return lenders.size() == 1 ? holderOf(context.program.types.shape(type).parts[lenders.front()], name) : type;
}

// An interface asks for a name two parts lend: the struct doesn't fit, as `b.position` alone is an error.
bool BodyChecker::lentByTwo(Type type, const FunctionInfo& asked, Fit& fit) const {
    if (!context.program.types.isStruct(type)) {
        return false;
    }
    const std::vector<std::uint32_t> lenders = partsLending(type, asked.name);
    if (lenders.size() < 2) {
        return false;
    }
    std::vector<std::string_view> parts;
    for (const std::uint32_t part : lenders) {
        parts.push_back(context.names.text(context.program.types.shape(type).names[part]));
    }
    fit.misfits.push_back({.asked = &asked,
                           .why = std::format("its `{}` is lent by {}{}", context.names.text(asked.name),
                                              parts.size() == 2 ? "both " : "", listed(parts))});
    return true;
}

// Every name the struct's parts lend, for a misspelt one's closest.
void BodyChecker::addLentNames(Type type, std::vector<std::string_view>& names) const {
    const program::BuiltType& shape = context.program.types.shape(type);
    for (const std::uint32_t part : structInfo(type).lends) {
        const Type held = shape.parts[part];
        if (!context.program.types.isStruct(held)) {
            continue;
        }
        for (const base::NameId name : context.program.types.shape(held).names) {
            names.push_back(context.names.text(name));
        }
        for (const std::uint32_t method : structInfo(held).methods) {
            names.push_back(context.names.text(context.functions[method].name));
        }
        addLentNames(held, names);
    }
}

// `b.position` when `motion` and `shape` both lend one: each is written through its part.
void BodyChecker::reportLentByTwo(const Operand& whole, const std::vector<std::uint32_t>& lenders, std::uint32_t node) {
    const std::vector<base::NameId>& names = context.program.types.shape(whole.type).names;
    const std::string_view wanted = context.names.text(context.nameAt(node));
    const std::string_view written = context.textOf(whole.span);
    std::vector<std::string_view> parts;
    std::vector<std::string> throughEach;
    for (const std::uint32_t part : lenders) {
        parts.push_back(context.names.text(names[part]));
        throughEach.push_back(std::format("{}.{}.{}", written, parts.back(), wanted));
    }
    std::string help = "write it through its part:";
    for (std::size_t index = 0; index < throughEach.size(); ++index) {
        help += std::format("{} `{}`",
                            index == 0                        ? ""
                            : index + 1 == throughEach.size() ? " or"
                                                              : ",",
                            throughEach[index]);
    }
    context.report(diagnostics::Kind::lentByTwo, context.nodeSpan(node),
                   std::format("`{}` is lent by {}{}", wanted, parts.size() == 2 ? "both " : "", listed(parts)),
                   {{.text = help}});
}

} // namespace check
