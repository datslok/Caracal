#include "check/scopes.h"

namespace check {

void Scopes::addGlobal(base::NameId name, std::optional<source::FileId> seenFrom, Binding binding) {
    std::optional<std::uint32_t>& latest = latestGlobals[name.value];
    globals.push_back({.name = name, .file = seenFrom, .binding = binding, .before = latest});
    latest = static_cast<std::uint32_t>(globals.size() - 1);
}

void Scopes::defineGlobal(base::NameId name, Binding binding) {
    addGlobal(name, file, binding);
}

void Scopes::defineEverywhere(base::NameId name, Binding binding) {
    addGlobal(name, std::nullopt, binding);
}

const Binding& Scopes::findGlobal(base::NameId name, source::FileId from) const {
    static const Binding none;
    const Binding* everywhere = &none;
    for (std::optional<std::uint32_t> at = latestGlobals[name.value]; at; at = globals[*at].before) {
        if (globals[*at].file == from) {
            return globals[*at].binding;
        }
        if (!globals[*at].file) {
            everywhere = &globals[*at].binding;
        }
    }
    return *everywhere;
}

const Binding& Scopes::findTaken(base::NameId name) const {
    static const Binding none;
    const Binding& found = find(name);
    return found.yields ? none : found;
}

void Scopes::open() {
    blockStarts.push_back(defined.size());
}

std::vector<std::pair<base::NameId, Binding>> Scopes::close() {
    std::vector<std::pair<base::NameId, Binding>> closed;
    for (std::size_t index = blockStarts.back(); index < defined.size(); ++index) {
        const base::NameId name = defined[index];
        // A name defined twice in one block, once partial then for real, is undone once.
        if (bindings[name.value].kind != BindingKind::none) {
            closed.emplace_back(name, bindings[name.value]);
            bindings[name.value] = {};
        }
    }
    defined.resize(blockStarts.back());
    blockStarts.pop_back();
    return closed;
}

void Scopes::define(base::NameId name, Binding binding) {
    bindings[name.value] = binding;
    defined.push_back(name);
}

Scopes::Hidden Scopes::hide() {
    Hidden hidden = {.bindings = {}, .blockStarts = std::move(blockStarts), .file = file};
    for (const base::NameId name : defined) {
        hidden.bindings.emplace_back(name, bindings[name.value]);
    }
    // Cleared after all are kept: a name defined twice, once partial then for real, keeps its last binding twice.
    for (const base::NameId name : defined) {
        bindings[name.value] = {};
    }
    defined.clear();
    blockStarts.clear();
    return hidden;
}

void Scopes::show(Hidden hidden) {
    for (const auto& [name, binding] : hidden.bindings) {
        bindings[name.value] = binding;
        defined.push_back(name);
    }
    blockStarts = std::move(hidden.blockStarts);
    file = hidden.file;
}

std::vector<base::NameId> Scopes::namesInReach() const {
    std::vector<base::NameId> names;
    for (const Global& global : globals) {
        if (!global.file || *global.file == file) {
            names.push_back(global.name);
        }
    }
    for (const base::NameId name : defined) {
        const BindingKind kind = bindings[name.value].kind;
        if (kind != BindingKind::none && kind != BindingKind::partial) {
            names.push_back(name);
        }
    }
    return names;
}

} // namespace check
