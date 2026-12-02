#pragma once

#include "base/interner.h"
#include "lex/token.h"

#include <vector>

namespace lex {

/*
 * Which names are keywords: every word of a decided feature (the user's rule, docs/design/names.md). Each keyword is
 * interned once, and a name's NameId indexes this table, so telling a keyword from a name is one lookup however many
 * keywords there are.
 */
class Keywords {
public:
    explicit Keywords(base::Interner& names);

    // The keyword's kind, or TokenKind::name for a name that isn't one.
    TokenKind kindOf(base::NameId name) const {
        return name.value < kinds.size() ? kinds[name.value] : TokenKind::name;
    }

private:
    std::vector<TokenKind> kinds;
};

} // namespace lex
