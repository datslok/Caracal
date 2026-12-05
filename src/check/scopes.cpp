#include "check/scopes.h"

namespace check {

void Scopes::defineGlobal(base::NameId name, Binding binding) {
    bindings[name.value] = binding;
    globals.push_back(name);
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
    Hidden hidden = {.bindings = {}, .blockStarts = std::move(blockStarts)};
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
}

std::vector<base::NameId> Scopes::namesInReach() const {
    std::vector<base::NameId> names;
    for (const base::NameId name : globals) {
        if (bindings[name.value].kind != BindingKind::none) {
            names.push_back(name);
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
