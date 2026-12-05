#pragma once

#include "base/position.h"
#include "diagnostics/kind.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace diagnostics {

// How far an agent or editor may trust a fix (docs/design/errors.md): `sure` only when the compiler itself went on as
// if it were made, so applying it brings no new error; `maybe` for a guess a person should look at first.
enum class Sureness { sure, maybe };

// Text put in place of a stretch of source; an empty stretch inserts, empty text deletes.
struct Edit {
    base::Span span;
    std::string text;
};

struct Fix {
    Sureness sureness = Sureness::maybe;
    std::vector<Edit> edits;
};

// What to do about a message, printed on its own `help:` line; a fix when it can be said as exact edits.
struct Help {
    std::string text;
    std::optional<Fix> fix = std::nullopt;
};

// Another place a message needs, shown with its line of code (docs/design/errors.md): the call that made a copy. No
// span: words alone ("2 more calls between these").
struct Note {
    std::string text;
    std::optional<base::Span> span = std::nullopt;
};

// One message about the user's code. No span: about no place in the source (a file that can't be read).
struct Diagnostic {
    Kind kind;
    std::optional<base::Span> span;
    std::string message;
    std::vector<Note> notes = {};
    std::vector<Help> help = {};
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
