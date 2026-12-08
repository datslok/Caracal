#pragma once

#include <string_view>

namespace diagnostics {

enum class Severity { error, warning };

enum class Kind {
#define CARACAL_DIAGNOSTIC(name, stableName, severity, lesson) name,
#include "diagnostics/kinds.def"
#undef CARACAL_DIAGNOSTIC
};

// The kind's name in the JSON form: `unknown-name`, never changed once shipped.
std::string_view stableName(Kind kind);

Severity severity(Kind kind);

// The lesson that teaches what went wrong, `loops` for `caracal learn loops`; empty for none.
std::string_view lesson(Kind kind);

} // namespace diagnostics
