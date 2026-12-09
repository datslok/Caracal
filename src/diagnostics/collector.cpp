#include "diagnostics/collector.h"

#include <algorithm>
#include <cassert>

namespace diagnostics {

std::optional<Reported> Collector::report(Diagnostic diagnostic) {
    const bool error = severity(diagnostic.kind) == Severity::error;
    diagnostics.push_back(std::move(diagnostic));
    if (!error) {
        return std::nullopt;
    }
    ++errors;
    return Reported();
}

Held Collector::hold() {
    promised.push_back(true);
    return {.promise = {.index = promised.size() - 1}, .receipt = Reported()};
}

void Collector::keep(Promise promise, Diagnostic diagnostic) {
    assert(promised.at(promise.index) && severity(diagnostic.kind) == Severity::error);
    promised[promise.index] = false;
    report(std::move(diagnostic));
}

void Collector::drop(Promise promise, Reported) {
    assert(promised.at(promise.index));
    promised[promise.index] = false;
}

std::vector<Diagnostic> Collector::sorted() const {
    std::vector<Diagnostic> result = diagnostics;
    std::ranges::stable_sort(result, [](const Diagnostic& left, const Diagnostic& right) {
        if (!left.span || !right.span) {
            return !left.span && right.span;
        }
        return left.span->start < right.span->start;
    });
    return result;
}

} // namespace diagnostics
