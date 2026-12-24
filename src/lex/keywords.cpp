#include "lex/keywords.h"

#include <array>
#include <string_view>

namespace lex {

namespace {

struct Keyword {
    std::string_view text;
    TokenKind kind;
};

// The one home of the list; a new feature's word joins it with its decision (docs/design/names.md).
constexpr std::array keywordList{
    Keyword{.text = "if", .kind = TokenKind::ifKeyword},
    Keyword{.text = "then", .kind = TokenKind::thenKeyword},
    Keyword{.text = "elif", .kind = TokenKind::elifKeyword},
    Keyword{.text = "else", .kind = TokenKind::elseKeyword},
    Keyword{.text = "for", .kind = TokenKind::forKeyword},
    Keyword{.text = "in", .kind = TokenKind::inKeyword},
    Keyword{.text = "while", .kind = TokenKind::whileKeyword},
    Keyword{.text = "do", .kind = TokenKind::doKeyword},
    Keyword{.text = "break", .kind = TokenKind::breakKeyword},
    Keyword{.text = "continue", .kind = TokenKind::continueKeyword},
    Keyword{.text = "return", .kind = TokenKind::returnKeyword},
    Keyword{.text = "and", .kind = TokenKind::andKeyword},
    Keyword{.text = "or", .kind = TokenKind::orKeyword},
    Keyword{.text = "not", .kind = TokenKind::notKeyword},
    Keyword{.text = "true", .kind = TokenKind::trueKeyword},
    Keyword{.text = "false", .kind = TokenKind::falseKeyword},
    Keyword{.text = "const", .kind = TokenKind::constKeyword},
    Keyword{.text = "mut", .kind = TokenKind::mutKeyword},
    Keyword{.text = "struct", .kind = TokenKind::structKeyword},
    Keyword{.text = "interface", .kind = TokenKind::interfaceKeyword},
    Keyword{.text = "private", .kind = TokenKind::privateKeyword},
    Keyword{.text = "use", .kind = TokenKind::useKeyword},
    Keyword{.text = "import", .kind = TokenKind::importKeyword},
    Keyword{.text = "from", .kind = TokenKind::fromKeyword},
    Keyword{.text = "attempt", .kind = TokenKind::attemptKeyword},
    Keyword{.text = "try", .kind = TokenKind::tryKeyword},
    Keyword{.text = "except", .kind = TokenKind::exceptKeyword},
    Keyword{.text = "raises", .kind = TokenKind::raisesKeyword},
    Keyword{.text = "test", .kind = TokenKind::testKeyword},
    Keyword{.text = "shared", .kind = TokenKind::sharedKeyword},
    Keyword{.text = "weak", .kind = TokenKind::weakKeyword},
    Keyword{.text = "where", .kind = TokenKind::whereKeyword},
    Keyword{.text = "last", .kind = TokenKind::lastKeyword},
    Keyword{.text = "by", .kind = TokenKind::byKeyword},
    Keyword{.text = "keep", .kind = TokenKind::keepKeyword},
    Keyword{.text = "look", .kind = TokenKind::lookKeyword},
    Keyword{.text = "slice", .kind = TokenKind::sliceKeyword},
    Keyword{.text = "implements", .kind = TokenKind::implementsKeyword},
    Keyword{.text = "ThisType", .kind = TokenKind::thisTypeKeyword},
    Keyword{.text = "check", .kind = TokenKind::checkKeyword},
    Keyword{.text = "nothing", .kind = TokenKind::nothingKeyword},
    Keyword{.text = "each", .kind = TokenKind::eachKeyword},
};

} // namespace

Keywords::Keywords(base::Interner& names) {
    for (const Keyword& keyword : keywordList) {
        const base::NameId name = names.intern(keyword.text);
        if (name.value >= kinds.size()) {
            kinds.resize(name.value + 1, TokenKind::name);
        }
        kinds[name.value] = keyword.kind;
    }
}

} // namespace lex

namespace lex {

std::string_view keywordSpelling(TokenKind kind) {
    for (const Keyword& keyword : keywordList) {
        if (keyword.kind == kind) {
            return keyword.text;
        }
    }
    return {};
}

} // namespace lex
