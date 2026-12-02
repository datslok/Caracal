#pragma once

#include "base/position.h"
#include "diagnostics/kind.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace diagnostics {

// One message about the user's code. No span: about no place in the source (a file that can't be read).
struct Diagnostic {
    Kind kind;
    std::optional<base::Span> span;
    std::string message;
};

// Every message of a run, collected instead of thrown, so one run reports many (CLAUDE.md).
class Collector {
public:
    void report(Diagnostic diagnostic);

    // By position, those without one first; messages at one place keep the order reported. So the output never
    // depends on which phase ran first (rule 9).
    std::vector<Diagnostic> sorted() const;

    std::size_t errorCount() const {
        return errors;
    }

    bool empty() const {
        return diagnostics.empty();
    }

private:
    std::vector<Diagnostic> diagnostics;
    std::size_t errors = 0;
};

} // namespace diagnostics
