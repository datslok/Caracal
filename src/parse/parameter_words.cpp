// `mut` and `keep`, what a function does with a parameter: written before its name, `mut x: f64` and `keep mesh: Mesh`
// (docs/design/parameters.md). Written anywhere else they are told, with the fix.

#include "parse/parser.h"

#include <format>

namespace parse {

namespace {

diagnostics::Kind misplaced(lex::TokenKind word) {
    return word == lex::TokenKind::mutKeyword ? diagnostics::Kind::misplacedMut : diagnostics::Kind::misplacedKeep;
}

} // namespace

bool Parser::isParameterWord(lex::TokenKind word) {
    return word == lex::TokenKind::mutKeyword || word == lex::TokenKind::keepKeyword;
}

// A word is one only with a name or another word after it: `f(keep)` meant a name.
Parser::ParameterWords Parser::takeWordsBeforeName() {
    ParameterWords words;
    while (isParameterWord(kind())) {
        const lex::TokenKind next = kindAt(current + 1);
        std::optional<lex::TokenIndex>& said = words.of(kind());
        if (said || (next != lex::TokenKind::name && !isParameterWord(next) && next != lex::TokenKind::sliceKeyword)) {
            break;
        }
        said = here();
        ++current;
    }
    return words;
}

bool Parser::isFunctionType(std::uint32_t start) const {
    return parse::isFunctionType(tokens, start);
}

bool isFunctionType(const lex::TokenizedFile& tokens, std::uint32_t start) {
    const auto kindAt = [&](std::uint32_t index) { return tokens.tokens[lex::TokenIndex{.value = index}].kind(); };
    std::uint32_t depth = 0;
    for (std::uint32_t token = start;; ++token) {
        switch (kindAt(token)) {
        case lex::TokenKind::leftParen:
        case lex::TokenKind::leftSquare:
            ++depth;
            break;
        case lex::TokenKind::rightParen:
        case lex::TokenKind::rightSquare:
            if (depth == 0) {
                return false;
            }
            --depth;
            break;
        case lex::TokenKind::comma:
        case lex::TokenKind::equal:
            if (depth == 0) {
                return false;
            }
            break;
        case lex::TokenKind::arrow:
            if (depth == 0) {
                return true;
            }
            break;
        case lex::TokenKind::endOfLine:
        case lex::TokenKind::endOfFile:
            return false;
        default:
            break;
        }
    }
}

// At a `keep` or `mut` before an input of a function's type: `keep List[f64] -> i64`, `(mut List[f64], f64) -> i64`.
// A `mut` after a `keep` is told on its own.
bool Parser::atFunctionInput(std::uint32_t word) {
    const auto isWord = [&](std::uint32_t token) {
        return isParameterWord(kindAt(token)) || kindAt(token) == lex::TokenKind::sliceKeyword;
    };
    std::uint32_t next = word + 1;
    while (isWord(next)) {
        ++next;
    }
    // Only the first of an input's words is right before it: `mut mut` has one too many.
    if (!readingType || kindAt(next) != lex::TokenKind::name || isWord(word - 1)) {
        return false;
    }
    const bool isInput = pending.empty()
                             ? word == typeStart
                             : pending.back().kind == Pending::Kind::paren && pending.back().token.value == typeStart;
    if (!isInput) {
        return false;
    }
    if (!typeIsFunctions) {
        typeIsFunctions = isFunctionType(typeStart);
    }
    return *typeIsFunctions;
}

void Parser::failKeepInExpression() {
    if (readingType) {
        fail(diagnostics::Kind::misplacedKeep,
             "in a type, `keep` goes right before an input of a function's, as in `f: (keep List[f64], f64) -> i64`");
        return;
    }
    if (kindAt(current + 1) == lex::TokenKind::name && kindAt(current + 2) == lex::TokenKind::fatArrow) {
        const std::string why = "an unnamed function never says `keep`: the type of the parameter taking it does";
        fail(diagnostics::Kind::misplacedKeep, why + ", as in `f: keep List[f64] -> i64`");
        return;
    }
    fail(diagnostics::Kind::expectedExpression, "expected an expression, such as a name or a number");
}

// `f: mut slice List[f64] -> nothing`, at the `slice`: the checker reads it from the tokens before the input
// (docs/design/slices-as-inputs.md). One that goes elsewhere, or nowhere, is told and read as if it were right.
bool Parser::takeSliceOfFunctionInput() {
    const lex::TokenKind before = kindAt(current - 1);
    std::uint32_t first = current;
    while (isParameterWord(kindAt(first - 1))) {
        --first;
    }
    if (!atFunctionInput(first)) {
        return false;
    }
    if (kindAt(first) == lex::TokenKind::keepKeyword) {
        skipMisplaced(diagnostics::Kind::misplacedSlice,
                      "a kept input is the function's own, never a slice, so it needs no `slice`");
    } else if (before == lex::TokenKind::mutKeyword) {
        ++current;
    } else if (kindAt(current + 1) == lex::TokenKind::mutKeyword) {
        reportSliceBeforeMut();
        current += 2;
    } else {
        skipMisplaced(diagnostics::Kind::misplacedSlice,
                      "an input without `mut` is only looked at, and may be a slice as it is, so it needs no `slice`");
    }
    return true;
}

void Parser::failMutInType() {
    fail(diagnostics::Kind::misplacedMut,
         "in a type, `mut` goes right before an input of a function's, as in `f: (mut List[f64], f64) -> nothing`");
}

// `x: mut f64`, the form before Dec 15 2026: told, then read as if written before the name. In a function's type the
// word is its input's, `f: keep List[f64] -> i64` or `f: mut List[f64] -> nothing`, and stays.
void Parser::takeWordsAfterColon(ParameterWords& words, lex::TokenIndex name) {
    if (isFunctionType(current)) {
        return;
    }
    ParameterWords after;
    while (isParameterWord(kind())) {
        if (words.of(kind()) || after.of(kind())) {
            const std::string_view word = lex::spelling(kind());
            report(misplaced(kind()), here(), std::format("`{}` already says `{}`", tokenText(name), word),
                   {withoutWord(here())});
        } else {
            after.of(kind()) = here();
        }
        ++current;
    }
    words.keep = words.keep ? words.keep : after.keep;
    words.mut = words.mut ? words.mut : after.mut;
    if (after.keep) {
        reportAfterColon(*after.keep, name);
    }
    // Beside `keep`, `mut` goes away instead of moving.
    if (after.mut && !words.keep) {
        reportAfterColon(*after.mut, name);
    }
}

// `mut slice xs: List[f64]`, the order after `-> mut`: told, then read as if written before the type.
void Parser::takeSliceBeforeName() {
    if (kind() != lex::TokenKind::sliceKeyword || kindAt(current + 1) != lex::TokenKind::name ||
        kindAt(current + 2) != lex::TokenKind::colon) {
        return;
    }
    const lex::TokenIndex type = {.value = current + 3};
    report(diagnostics::Kind::misplacedSlice, here(), "`slice` goes before the type",
           {{.text = std::format("move it before `{}`", tokenText(type)),
             .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                     .edits = {{.span = spanWithSpace(here()), .text = ""},
                                               {.span = {.start = tokenSpan(type).start}, .text = "slice "}}}}});
    ++current;
}

// `mut xs: slice List[f64]`, which takes a list or a slice (docs/design/slices-as-inputs.md); the checker reads it from
// the token before the type.
void Parser::takeSliceBeforeType(const ParameterWords& words, lex::TokenIndex name) {
    // `f: slice List[f64] -> nothing`: its input's (takeSliceOfFunctionInput).
    if (isFunctionType(current)) {
        return;
    }
    if (words.keep) {
        const std::string message =
            std::format("a kept list is the function's own, never a slice, so `{}` needs no `slice`", tokenText(name));
        skipMisplaced(diagnostics::Kind::misplacedSlice, message.c_str());
        return;
    }
    if (!words.mut) {
        const std::string message = std::format(
            "a function without `mut` only looks at its input, and takes a slice as it is, so `{}` needs no `slice`",
            tokenText(name));
        skipMisplaced(diagnostics::Kind::misplacedSlice, message.c_str());
        return;
    }
    if (inside(Opened::interfaceBlock)) {
        report(diagnostics::Kind::notBuiltYet, here(),
               "`slice` before an input's type in an interface isn't built yet");
    }
    ++current;
}

void Parser::reportAfterColon(lex::TokenIndex word, lex::TokenIndex name) {
    const lex::TokenKind wordKind = tokens.tokens[word].kind();
    const std::string text(lex::spelling(wordKind));
    const base::Span beforeName = {.start = tokenSpan(name).start, .length = 0};
    report(misplaced(wordKind), word, std::format("`{}` goes before the parameter's name", text),
           {{.text = std::format("move it before `{}`", tokenText(name)),
             .fix = diagnostics::Fix{
                 .sureness = diagnostics::Sureness::sure,
                 .edits = {{.span = beforeName, .text = text + " "}, {.span = spanWithSpace(word), .text = ""}}}}});
}

void Parser::reportKeptNeedsNoMut(lex::TokenIndex mut) {
    report(diagnostics::Kind::misplacedMut, mut, "a kept parameter is the function's own, so it changes with no `mut`",
           {withoutWord(mut)});
}

diagnostics::Help Parser::withoutWord(lex::TokenIndex word) const {
    return {.text = std::format("take out the `{}`", lex::spelling(tokens.tokens[word].kind())),
            .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                    .edits = {{.span = spanWithSpace(word), .text = ""}}}};
}

// What goes with a word taken out: the space after it, or, with nothing after it, as in `x: mut`, its colon.
base::Span Parser::spanWithSpace(lex::TokenIndex word) const {
    const base::Span span = tokenSpan(word);
    const lex::TokenKind next = kindAt(word.value + 1);
    if (next != lex::TokenKind::comma && next != lex::TokenKind::rightParen && next != lex::TokenKind::equal) {
        const base::Position end = tokenSpan({.value = word.value + 1}).start;
        return {.start = span.start, .length = end.value - span.start.value};
    }
    const base::Span before = tokenSpan({.value = word.value - 1});
    const bool afterColon = kindAt(word.value - 1) == lex::TokenKind::colon;
    const std::uint32_t start = before.start.value + (afterColon ? 0 : before.length);
    return {.start = {.value = start}, .length = span.start.value + span.length - start};
}

// A field's line saying `mut` or `keep` at token `word`, before its name or after its colon.
bool Parser::failIfFieldSays(std::uint32_t word) {
    if (!isParameterWord(kindAt(word))) {
        return false;
    }
    const bool isMut = kindAt(word) == lex::TokenKind::mutKeyword;
    failure = report(misplaced(kindAt(word)), {.value = word},
                     isMut ? "`mut` is for a function's parameters; a field changes as the variable holding it does"
                           : "`keep` is for a function's parameters; a field always keeps what it is given");
    return true;
}

// The same, for a line starting with the word: `mut x: f64`.
bool Parser::failIfFieldStartsWithWord() {
    return kindAt(current + 1) == lex::TokenKind::name && kindAt(current + 2) == lex::TokenKind::colon &&
           failIfFieldSays(current);
}

// `(mut a: Vec2) + ...`, or `(a: mut Vec2) + ...`.
void Parser::skipWordOfOperatorSide() {
    if (isParameterWord(kind())) {
        const std::string message =
            std::format("an operator only looks at its sides, so neither is `{}`", lex::spelling(kind()));
        skipMisplaced(misplaced(kind()), message.c_str());
    }
}

} // namespace parse
