#include "diagnostics/kind.h"

#include <stdexcept>

namespace diagnostics {

std::string_view stableName(Kind kind) {
    switch (kind) {
#define CARACAL_DIAGNOSTIC(name, stableName, severity, lesson)                                                         \
    case Kind::name:                                                                                                   \
        return stableName;
#include "diagnostics/kinds.def"
#undef CARACAL_DIAGNOSTIC
    }
    throw std::logic_error("a diagnostic kind outside kinds.def");
}

Severity severity(Kind kind) {
    switch (kind) {
#define CARACAL_DIAGNOSTIC(name, stableName, severity, lesson)                                                         \
    case Kind::name:                                                                                                   \
        return Severity::severity;
#include "diagnostics/kinds.def"
#undef CARACAL_DIAGNOSTIC
    }
    throw std::logic_error("a diagnostic kind outside kinds.def");
}

std::string_view lesson(Kind kind) {
    switch (kind) {
#define CARACAL_DIAGNOSTIC(name, stableName, severity, lesson)                                                         \
    case Kind::name:                                                                                                   \
        return lesson;
#include "diagnostics/kinds.def"
#undef CARACAL_DIAGNOSTIC
    }
    throw std::logic_error("a diagnostic kind outside kinds.def");
}

} // namespace diagnostics
