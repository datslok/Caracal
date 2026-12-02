#include "diagnostics/collector.h"

#include <algorithm>

namespace diagnostics {

void Collector::report(Diagnostic diagnostic) {
    if (severity(diagnostic.kind) == Severity::error) {
        ++errors;
    }
    diagnostics.push_back(std::move(diagnostic));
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
