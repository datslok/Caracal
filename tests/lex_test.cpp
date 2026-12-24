#include "test.h"

#include "compile_helpers.h"

#include <memory>
#include <string>
#include <vector>

namespace {

using lex::TokenKind;

std::vector<TokenKind> kindsOf(const lex::TokenizedFile& tokens) {
    std::vector<TokenKind> kinds;
    for (const lex::Token& token : tokens.tokens) {
        kinds.push_back(token.kind());
    }
    return kinds;
}

// Only the lexer, for tests whose text the parser and checker would rightly refuse (bare names).
struct Lexed {
    source::SourceFiles files;
    base::Interner names;
    diagnostics::Collector collector;
    lex::TokenizedFile tokens;
};

std::unique_ptr<Lexed> lexOnly(std::string text, const lex::Options& options = {}) {
    auto lexed = std::make_unique<Lexed>();
    const source::FileId file = *lexed->files.add("test.car", std::move(text), lexed->collector);
    lexed->tokens = lex::tokenize(lexed->files, file, lexed->names, options, lexed->collector);
    return lexed;
}

// For a FrontEnd or a Lexed: both hold tokens and names.
template <typename Run>
const lex::Token& tokenAt(const Run& run, std::uint32_t index) {
    return run.tokens.tokens[lex::TokenIndex{.value = index}];
}

} // namespace

TEST(printFortyTwoIsSixTokens) {
    auto front = runFrontEnd("print(42)\n");
    CHECK(kindsOf(front->tokens) == (std::vector{TokenKind::name, TokenKind::leftParen, TokenKind::integer,
                                                 TokenKind::rightParen, TokenKind::endOfLine, TokenKind::endOfFile}));
    CHECK_EQUAL(front->names.text(base::NameId{.value = tokenAt(*front, 0).payload()}), "print");
    CHECK_EQUAL(front->tokens.integers[lex::IntegerId{.value = tokenAt(*front, 2).payload()}], 42);
    CHECK_EQUAL(tokenAt(*front, 2).offset(), 6);
    CHECK_EQUAL(front->tokens.lengths[lex::TokenIndex{.value = 0}], 5);
    CHECK(front->collector.empty());
}

// A file whose last line has no line break still ends that line, so the parser sees every line the same way.
TEST(theLastLineEndsWithoutALineBreak) {
    auto front = runFrontEnd("x");
    CHECK(kindsOf(front->tokens) == (std::vector{TokenKind::name, TokenKind::endOfLine, TokenKind::endOfFile}));
}

TEST(blankLinesAndCommentsGiveNoTokens) {
    auto front = runFrontEnd("\n# a comment\n\nx  # another\n   \n\ny\n");
    CHECK(kindsOf(front->tokens) == (std::vector{TokenKind::name, TokenKind::endOfLine, TokenKind::name,
                                                 TokenKind::endOfLine, TokenKind::endOfFile}));
}

TEST(anEmptyFileIsJustItsEnd) {
    auto front = runFrontEnd("");
    CHECK(kindsOf(front->tokens) == (std::vector{TokenKind::endOfFile}));
}

TEST(windowsLineEndsWork) {
    auto front = runFrontEnd("x\r\ny\r\n");
    CHECK(kindsOf(front->tokens) == (std::vector{TokenKind::name, TokenKind::endOfLine, TokenKind::name,
                                                 TokenKind::endOfLine, TokenKind::endOfFile}));
}

TEST(aTokenKnowsIfSpaceCameBefore) {
    auto front = runFrontEnd("f (x)\n");
    CHECK(!tokenAt(*front, 0).spaceBefore());
    CHECK(tokenAt(*front, 1).spaceBefore());
    CHECK(!tokenAt(*front, 2).spaceBefore());
}

TEST(theSameNameIsTheSameNumber) {
    auto front = runFrontEnd("speed(speed)\n");
    CHECK_EQUAL(tokenAt(*front, 0).payload(), tokenAt(*front, 2).payload());
}

TEST(theLargestWholeNumberLexes) {
    auto front = runFrontEnd("18446744073709551615\n");
    CHECK_EQUAL(front->tokens.integers[lex::IntegerId{.value = 0}].toString(), "18446744073709551615");
}

// Exact at any size (docs/design/numbers.md), up to the setting wholeNumberBits.
TEST(aWholeNumberPastTheLimitIsRefused) {
    auto large = lexOnly("x := 340282366920938463463374607431768211456\n");
    CHECK_EQUAL(large->tokens.integers[lex::IntegerId{.value = 0}].toString(),
                "340282366920938463463374607431768211456");
    auto lexed = lexOnly("x := 18446744073709551616\n", {.wholeNumberBits = 64});
    REQUIRE_EQUAL(lexed->collector.sorted().size(), 1);
    const diagnostics::Diagnostic message = lexed->collector.sorted()[0];
    CHECK(message.kind == diagnostics::Kind::numberDoesntFit);
    CHECK_EQUAL(message.message,
                "`18446744073709551616` is too large to work out while compiling; the limit is 64 bits");
    REQUIRE_EQUAL(message.help.size(), 1);
    CHECK_EQUAL(message.help[0].text, "a larger limit: `--set wholeNumberBits=128`");
}

namespace {

// A token that isn't a name has no text to look up, so a failing test reports instead of crashing.
template <typename Run>
std::string_view nameText(const Run& front, std::uint32_t index) {
    if (tokenAt(front, index).kind() != TokenKind::name) {
        return "(not a name)";
    }
    return front.names.text(base::NameId{.value = tokenAt(front, index).payload()});
}

} // namespace

TEST(namesComeInEveryAlphabet) {
    auto front = lexOnly("gr\U000000F6\U000000DFe \U000003B8 \U00004E2D \U0001D465\n");
    REQUIRE_EQUAL(front->tokens.tokens.size(), 6);
    CHECK_EQUAL(nameText(*front, 0), "gr\U000000F6\U000000DFe");
    CHECK_EQUAL(nameText(*front, 1), "\U000003B8");
    CHECK_EQUAL(nameText(*front, 2), "\U00004E2D");
    CHECK_EQUAL(nameText(*front, 3), "\U0001D465");
    CHECK(front->collector.empty());
}

// v₀ k₊ a₁₂ v₀ₓ x′ f″ Δtₙ q₀′: subscripts, then primes, end a name.
TEST(subscriptsAndPrimesEndAName) {
    const std::string names[] = {"v\U00002080", "k\U0000208A", "a\U00002081\U00002082", "v\U00002080\U00002093",
                                 "x\U00002032", "f\U00002033", "\U00000394t\U00002099", "q\U00002080\U00002032"};
    std::string text;
    for (const std::string& name : names) {
        text += name + " ";
    }
    auto front = lexOnly(text + "\n");
    REQUIRE_EQUAL(front->tokens.tokens.size(), 10);
    for (std::uint32_t index = 0; index < 8; ++index) {
        CHECK(tokenAt(*front, index).kind() == TokenKind::name);
        CHECK_EQUAL(nameText(*front, index), names[index]);
    }
    CHECK(front->collector.empty());
}

// é written as one character and as e plus an accent is one name, stored in NFC (the user's rule).
TEST(twoSpellingsOfALetterAreOneName) {
    auto front = lexOnly("caf\U000000E9 cafe\U00000301\n");
    CHECK_EQUAL(tokenAt(*front, 0).payload(), tokenAt(*front, 1).payload());
    CHECK_EQUAL(nameText(*front, 1), "caf\U000000E9");
}

TEST(theMicroSignIsGreekMu) {
    auto front = lexOnly("\U000000B5 \U000003BC\n");
    CHECK_EQUAL(tokenAt(*front, 0).payload(), tokenAt(*front, 1).payload());
    CHECK_EQUAL(nameText(*front, 0), "\U000003BC");
}

// Thirty marks in a row is Unicode's stream-safe limit, still a name; past it is an error (too_many_marks.car).
TEST(thirtyMarksInARowAreStillAName) {
    std::string name = "e";
    for (int mark = 0; mark < 30; ++mark) {
        name += "\U00000301";
    }
    auto front = lexOnly(name + "\n");
    CHECK(tokenAt(*front, 0).kind() == TokenKind::name);
    CHECK(front->collector.empty());
}

TEST(everyKeywordIsItsOwnKind) {
    const std::string firstHalf =
        "if then elif else for in while do break continue return and or not true false const mut struct ";
    const std::string secondHalf = "interface private use import from attempt try except raises test shared weak ";
    const std::string lastPart = "where last by keep look slice implements ThisType check nothing each\n";
    auto front = lexOnly(firstHalf + secondHalf + lastPart);
    CHECK(kindsOf(front->tokens) ==
          (std::vector{TokenKind::ifKeyword,       TokenKind::thenKeyword,       TokenKind::elifKeyword,
                       TokenKind::elseKeyword,     TokenKind::forKeyword,        TokenKind::inKeyword,
                       TokenKind::whileKeyword,    TokenKind::doKeyword,         TokenKind::breakKeyword,
                       TokenKind::continueKeyword, TokenKind::returnKeyword,     TokenKind::andKeyword,
                       TokenKind::orKeyword,       TokenKind::notKeyword,        TokenKind::trueKeyword,
                       TokenKind::falseKeyword,    TokenKind::constKeyword,      TokenKind::mutKeyword,
                       TokenKind::structKeyword,   TokenKind::interfaceKeyword,  TokenKind::privateKeyword,
                       TokenKind::useKeyword,      TokenKind::importKeyword,     TokenKind::fromKeyword,
                       TokenKind::attemptKeyword,  TokenKind::tryKeyword,        TokenKind::exceptKeyword,
                       TokenKind::raisesKeyword,   TokenKind::testKeyword,       TokenKind::sharedKeyword,
                       TokenKind::weakKeyword,     TokenKind::whereKeyword,      TokenKind::lastKeyword,
                       TokenKind::byKeyword,       TokenKind::keepKeyword,       TokenKind::lookKeyword,
                       TokenKind::sliceKeyword,    TokenKind::implementsKeyword, TokenKind::thisTypeKeyword,
                       TokenKind::checkKeyword,    TokenKind::nothingKeyword,    TokenKind::eachKeyword,
                       TokenKind::endOfLine,       TokenKind::endOfFile}));
}

TEST(wordsNearAKeywordAreNames) {
    auto front = lexOnly("iff If lastTime reach\n");
    CHECK(kindsOf(front->tokens) == (std::vector{TokenKind::name, TokenKind::name, TokenKind::name, TokenKind::name,
                                                 TokenKind::endOfLine, TokenKind::endOfFile}));
}

// A lone _ is kept for "don't care" (the user's rule); a name starting with _ is an error (bad_name_start.car).
TEST(aLoneUnderscoreIsItsOwnToken) {
    auto front = lexOnly("_ x_max\n");
    CHECK(kindsOf(front->tokens) ==
          (std::vector{TokenKind::underscore, TokenKind::name, TokenKind::endOfLine, TokenKind::endOfFile}));
}

// A run of bytes that aren't UTF-8 is one message and one error token; the names on either side still lex.
TEST(bytesThatArentUtf8AreOneMessage) {
    auto front = lexOnly("a\xFF\xFE b\n");
    CHECK(kindsOf(front->tokens) == (std::vector{TokenKind::name, TokenKind::error, TokenKind::name,
                                                 TokenKind::endOfLine, TokenKind::endOfFile}));
    CHECK_EQUAL(front->tokens.lengths[lex::TokenIndex{.value = 1}], 2);
    REQUIRE_EQUAL(front->collector.sorted().size(), 1);
    CHECK(front->collector.sorted()[0].kind == diagnostics::Kind::invalidUtf8);
}

// The cap is on marks in a row: two letters with 20 marks each are fine.
TEST(marksAreCountedInARow) {
    std::string marks;
    for (int mark = 0; mark < 20; ++mark) {
        marks += "\U00000301";
    }
    auto lexed = lexOnly("e" + marks + "e" + marks + "\n");
    CHECK(tokenAt(*lexed, 0).kind() == TokenKind::name);
    CHECK(lexed->collector.empty());
}

TEST(indentingStartsABlockAndUnindentingEndsIt) {
    auto lexed = lexOnly("a\n    b\nc\n");
    CHECK(kindsOf(lexed->tokens) == (std::vector{TokenKind::name, TokenKind::endOfLine, TokenKind::blockStart,
                                                 TokenKind::name, TokenKind::endOfLine, TokenKind::blockEnd,
                                                 TokenKind::name, TokenKind::endOfLine, TokenKind::endOfFile}));
    CHECK(lexed->collector.empty());
}

TEST(severalBlocksEndAtOnce) {
    auto lexed = lexOnly("a\n  b\n    c\nd\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::endOfLine, TokenKind::blockStart, TokenKind::name,
                       TokenKind::endOfLine, TokenKind::blockStart, TokenKind::name, TokenKind::endOfLine,
                       TokenKind::blockEnd, TokenKind::blockEnd, TokenKind::name, TokenKind::endOfLine,
                       TokenKind::endOfFile}));
}

TEST(blocksStillOpenEndAtTheEndOfTheFile) {
    auto lexed = lexOnly("a\n    b");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::endOfLine, TokenKind::blockStart, TokenKind::name,
                       TokenKind::endOfLine, TokenKind::blockEnd, TokenKind::endOfFile}));
}

// Blank lines and comment lines say nothing about blocks, however they are indented.
TEST(blankAndCommentLinesLeaveBlocksAlone) {
    auto lexed = lexOnly("a\n    b\n\n  # a note\n        \n    c\nd\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::endOfLine, TokenKind::blockStart, TokenKind::name,
                       TokenKind::endOfLine, TokenKind::name, TokenKind::endOfLine, TokenKind::blockEnd,
                       TokenKind::name, TokenKind::endOfLine, TokenKind::endOfFile}));
}

// Inside ( [ { a line goes on to the next, and its indentation doesn't count (the user's rule).
TEST(insideBracketsLinesJoin) {
    auto lexed = lexOnly("f(a\n  b [c\n    d] {e\n      f})\ng\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::leftParen, TokenKind::name, TokenKind::name, TokenKind::leftSquare,
                       TokenKind::name, TokenKind::name, TokenKind::rightSquare, TokenKind::leftCurly, TokenKind::name,
                       TokenKind::name, TokenKind::rightCurly, TokenKind::rightParen, TokenKind::endOfLine,
                       TokenKind::name, TokenKind::endOfLine, TokenKind::endOfFile}));
    CHECK(lexed->collector.empty());
}

// A closing bracket too many is the parser's to report; it mustn't stop the lines after it from ending.
TEST(anExtraClosingBracketDoesntJoinLines) {
    auto lexed = lexOnly(")\na\n");
    CHECK(kindsOf(lexed->tokens) == (std::vector{TokenKind::rightParen, TokenKind::endOfLine, TokenKind::name,
                                                 TokenKind::endOfLine, TokenKind::endOfFile}));
}

// Un-indenting to a width no open block has is an error; the line then counts as part of the block it falls in.
TEST(anUnmatchedUnindentIsOneMessage) {
    auto lexed = lexOnly("a\n    b\n  c\nd\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::endOfLine, TokenKind::blockStart, TokenKind::name,
                       TokenKind::endOfLine, TokenKind::blockEnd, TokenKind::name, TokenKind::endOfLine,
                       TokenKind::name, TokenKind::endOfLine, TokenKind::endOfFile}));
    REQUIRE_EQUAL(lexed->collector.sorted().size(), 1);
    CHECK(lexed->collector.sorted()[0].kind == diagnostics::Kind::unmatchedIndent);
}

// A tab gets one message a line and counts as 4 spaces, so the lines below don't cascade into more errors.
TEST(aTabIsOneMessageALineAndCountsAsFourSpaces) {
    auto lexed = lexOnly("a\n\tb\t\tc\n    d\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::endOfLine, TokenKind::blockStart, TokenKind::name, TokenKind::name,
                       TokenKind::endOfLine, TokenKind::name, TokenKind::endOfLine, TokenKind::blockEnd,
                       TokenKind::endOfFile}));
    REQUIRE_EQUAL(lexed->collector.sorted().size(), 1);
    CHECK(lexed->collector.sorted()[0].kind == diagnostics::Kind::tab);
}

// A lone CR is an error (the user's rule), tested here: an editor may quietly turn the one in a message file into
// a line end.
TEST(aLoneCrIsAnError) {
    auto lexed = lexOnly("a\rb\r\nc\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::error, TokenKind::name, TokenKind::endOfLine, TokenKind::name,
                       TokenKind::endOfLine, TokenKind::endOfFile}));
    REQUIRE_EQUAL(lexed->collector.sorted().size(), 1);
    CHECK(lexed->collector.sorted()[0].kind == diagnostics::Kind::loneCarriageReturn);
}

// A backslash at a line's end is an error (the user's rule); the lines still join, as the writer meant, so the
// next line gives no second message.
TEST(aBackslashAtALinesEndJoinsWithAnError) {
    auto lexed = lexOnly("a \\  \n    b\nc\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::error, TokenKind::name, TokenKind::endOfLine, TokenKind::name,
                       TokenKind::endOfLine, TokenKind::endOfFile}));
    REQUIRE_EQUAL(lexed->collector.sorted().size(), 1);
    CHECK(lexed->collector.sorted()[0].kind == diagnostics::Kind::backslashContinuation);
}

// On the file's last line, with no line end after it, the backslash still ends lexing cleanly.
TEST(aBackslashEndingTheFileEndsIt) {
    auto lexed = lexOnly("a \\");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::error, TokenKind::endOfLine, TokenKind::endOfFile}));
}

// Each error token holds its message's receipt, for the layers after the lexer to pass on
// (docs/research/ERROR_RECEIPTS.md); other tokens hold none.
TEST(eachErrorTokenHoldsItsReceipt) {
    auto lexed = lexOnly("a\rb 1x2\nf(1\ng \\\n    h\n");
    std::vector<std::uint32_t> errors;
    for (std::uint32_t index = 0; index < lexed->tokens.tokens.size(); ++index) {
        if (tokenAt(*lexed, index).kind() == TokenKind::error) {
            errors.push_back(index);
        }
    }
    std::vector<std::uint32_t> receipts;
    for (const auto& entry : lexed->tokens.errorReceipts) {
        receipts.push_back(entry.first.value);
    }
    CHECK_EQUAL(errors.size(), 4);
    CHECK(receipts == errors);
}

// A closing bracket may line up with the line that opened it (the user's rule).
TEST(aClosingBracketMayLineUpWithItsLine) {
    auto lexed = lexOnly("f(\n    a\n)\nb\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::leftParen, TokenKind::name, TokenKind::rightParen,
                       TokenKind::endOfLine, TokenKind::name, TokenKind::endOfLine, TokenKind::endOfFile}));
    CHECK(lexed->collector.empty());
}

// A line not indented more than the bracket's own line ends the bracket, with an error token where the `)` was
// missing, so the parser stays quiet and the next line lexes as usual.
TEST(aLineNotIndentedMoreEndsAnOpenBracket) {
    auto lexed = lexOnly("f(1\ng\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::leftParen, TokenKind::integer, TokenKind::error,
                       TokenKind::endOfLine, TokenKind::name, TokenKind::endOfLine, TokenKind::endOfFile}));
    REQUIRE_EQUAL(lexed->collector.sorted().size(), 1);
    CHECK(lexed->collector.sorted()[0].kind == diagnostics::Kind::unclosedBracket);
}

// Only the brackets opened on lines indented as far or further end; one opened on a shallower line goes on.
TEST(anOuterBracketOnAShallowerLineStaysOpen) {
    auto lexed = lexOnly("f(\n    g(1\n    h)\nk\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::leftParen, TokenKind::name, TokenKind::leftParen, TokenKind::integer,
                       TokenKind::error, TokenKind::name, TokenKind::rightParen, TokenKind::endOfLine, TokenKind::name,
                       TokenKind::endOfLine, TokenKind::endOfFile}));
    CHECK_EQUAL(lexed->collector.sorted().size(), 1);
}

TEST(aBracketOpenAtTheEndOfTheFileIsNeverClosed) {
    auto lexed = lexOnly("f(g(1");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::leftParen, TokenKind::name, TokenKind::leftParen, TokenKind::integer,
                       TokenKind::error, TokenKind::endOfLine, TokenKind::endOfFile}));
    CHECK_EQUAL(lexed->collector.sorted().size(), 2);
}

namespace {

std::uint64_t integerAt(const Lexed& lexed, std::uint32_t index) {
    return lexed.tokens.integers[lex::IntegerId{.value = tokenAt(lexed, index).payload()}].lowBits();
}

} // namespace

// Python's shapes, a little stricter (the user's rule, docs/design/numbers.md).
TEST(wholeNumbersComeInFourBases) {
    auto lexed = lexOnly("1_000_000 0xFF_ff 0b1010 0o17 0 0xFFFF_FFFF_FFFF_FFFF\n");
    REQUIRE(kindsOf(lexed->tokens) ==
            (std::vector{TokenKind::integer, TokenKind::integer, TokenKind::integer, TokenKind::integer,
                         TokenKind::integer, TokenKind::integer, TokenKind::endOfLine, TokenKind::endOfFile}));
    CHECK_EQUAL(integerAt(*lexed, 0), 1000000);
    CHECK_EQUAL(integerAt(*lexed, 1), 0xFFFF);
    CHECK_EQUAL(integerAt(*lexed, 2), 10);
    CHECK_EQUAL(integerAt(*lexed, 3), 15);
    CHECK_EQUAL(integerAt(*lexed, 4), 0);
    CHECK_EQUAL(integerAt(*lexed, 5), 0xFFFFFFFFFFFFFFFF);
    CHECK(lexed->collector.empty());
}

// A decimal is kept as its text, turned into a value once its type is known (docs/research/LEXER.md).
TEST(decimalsAreTheirOwnKind) {
    auto lexed = lexOnly("0.5 5.0 3e8 1.5e-9 1.000_001 2E+3 0.0\n");
    CHECK(kindsOf(lexed->tokens) == (std::vector{TokenKind::decimal, TokenKind::decimal, TokenKind::decimal,
                                                 TokenKind::decimal, TokenKind::decimal, TokenKind::decimal,
                                                 TokenKind::decimal, TokenKind::endOfLine, TokenKind::endOfFile}));
    CHECK_EQUAL(lexed->tokens.lengths[lex::TokenIndex{.value = 3}], 6);
    CHECK(lexed->collector.empty());
}

// A dot followed by a letter or a second dot isn't the number's: `5.abs()` is a method call, `1..5` a range.
TEST(aDotBeforeALetterOrADotEndsTheNumber) {
    auto lexed = lexOnly("5.abs\n");
    CHECK(tokenAt(*lexed, 0).kind() == TokenKind::integer);
    CHECK_EQUAL(lexed->tokens.lengths[lex::TokenIndex{.value = 0}], 1);
    auto range = lexOnly("1..5\n");
    CHECK(tokenAt(*range, 0).kind() == TokenKind::integer);
    CHECK_EQUAL(range->tokens.lengths[lex::TokenIndex{.value = 0}], 1);
}

// 2^64 in hex and binary: exact by default, past a limit of 64 bits in every base.
TEST(theLimitHoldsInEveryBase) {
    const std::string twoToThe64 = "0x1_0000_0000_0000_0000 0b1" + std::string(64, '0') + "\n";
    auto exact = lexOnly(twoToThe64);
    CHECK(kindsOf(exact->tokens) ==
          (std::vector{TokenKind::integer, TokenKind::integer, TokenKind::endOfLine, TokenKind::endOfFile}));
    CHECK(exact->collector.empty());
    auto limited = lexOnly(twoToThe64, {.wholeNumberBits = 64});
    CHECK(kindsOf(limited->tokens) ==
          (std::vector{TokenKind::error, TokenKind::error, TokenKind::endOfLine, TokenKind::endOfFile}));
    REQUIRE_EQUAL(limited->collector.sorted().size(), 2);
    CHECK(limited->collector.sorted()[0].kind == diagnostics::Kind::numberDoesntFit);
}

// Longest first: `//=` is one token, not `/` `/` `=`.
TEST(everyOperatorIsItsOwnToken) {
    auto lexed = lexOnly(": := = += -= *= /= //= ^= @= -> => .. ..< . , + - * / // ^ @ == != < > <= >= % %=\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{
              TokenKind::colon,        TokenKind::colonEqual, TokenKind::equal,        TokenKind::plusEqual,
              TokenKind::minusEqual,   TokenKind::starEqual,  TokenKind::slashEqual,   TokenKind::slashSlashEqual,
              TokenKind::caretEqual,   TokenKind::atEqual,    TokenKind::arrow,        TokenKind::fatArrow,
              TokenKind::dotDot,       TokenKind::dotDotLess, TokenKind::dot,          TokenKind::comma,
              TokenKind::plus,         TokenKind::minus,      TokenKind::star,         TokenKind::slash,
              TokenKind::slashSlash,   TokenKind::caret,      TokenKind::at,           TokenKind::equalEqual,
              TokenKind::notEqual,     TokenKind::less,       TokenKind::greater,      TokenKind::lessEqual,
              TokenKind::greaterEqual, TokenKind::percent,    TokenKind::percentEqual, TokenKind::endOfLine,
              TokenKind::endOfFile}));
    CHECK(lexed->collector.empty());
}

// A `<` beside `..` leaves that end out (docs/design/intervals.md); `<..<` is one token, not `<..` and `<`.
TEST(anIntervalsOpenEndsAreTokens) {
    auto lexed = lexOnly("a <.. b <..< c ..< d .. e < f\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::name, TokenKind::lessDotDot, TokenKind::name, TokenKind::lessDotDotLess,
                       TokenKind::name, TokenKind::dotDotLess, TokenKind::name, TokenKind::dotDot, TokenKind::name,
                       TokenKind::less, TokenKind::name, TokenKind::endOfLine, TokenKind::endOfFile}));
    CHECK(lexed->collector.empty());
}

// The maths symbols give the same tokens as their keyboard forms (the user's choice, docs/design/names.md):
// ≤ ≥ ≠ ∈ ↦, and the minus sign − pasted from a PDF.
TEST(mathsSymbolsAreTheirKeyboardTwins) {
    auto lexed =
        lexOnly("\U00002264 \U00002265 \U00002260 \U00002208 \U000021A6 \U00002212 \U00002212= a\U00002212>b\n");
    CHECK(kindsOf(lexed->tokens) ==
          (std::vector{TokenKind::lessEqual, TokenKind::greaterEqual, TokenKind::notEqual, TokenKind::inKeyword,
                       TokenKind::fatArrow, TokenKind::minus, TokenKind::minusEqual, TokenKind::name, TokenKind::arrow,
                       TokenKind::name, TokenKind::endOfLine, TokenKind::endOfFile}));
    CHECK(lexed->collector.empty());
}

// √ is sqrt and ∞ is inf: names, as their keyboard forms are.
TEST(theRootAndInfinityAreNames) {
    auto lexed = lexOnly("\U0000221A \U0000221E\n");
    CHECK_EQUAL(nameText(*lexed, 0), "sqrt");
    CHECK_EQUAL(nameText(*lexed, 1), "inf");
}

// A superscript power is `^` and its exponent: x² is x^2, r⁻¹ is r^-1, 2ⁿ is 2^n, x²³ is x^23. The `^` takes no
// text of its own, so a message about it points at the superscript.
TEST(superscriptsArePowers) {
    auto lexed = lexOnly("x\U000000B2 r\U0000207B\U000000B9 2\U0000207F x\U000000B2\U000000B3\n");
    REQUIRE(kindsOf(lexed->tokens) ==
            (std::vector{TokenKind::name, TokenKind::caret, TokenKind::integer, TokenKind::name, TokenKind::caret,
                         TokenKind::minus, TokenKind::integer, TokenKind::integer, TokenKind::caret, TokenKind::name,
                         TokenKind::name, TokenKind::caret, TokenKind::integer, TokenKind::endOfLine,
                         TokenKind::endOfFile}));
    CHECK_EQUAL(integerAt(*lexed, 2), 2);
    CHECK_EQUAL(integerAt(*lexed, 6), 1);
    CHECK_EQUAL(nameText(*lexed, 9), "n");
    CHECK_EQUAL(integerAt(*lexed, 12), 23);
    CHECK_EQUAL(lexed->tokens.lengths[lex::TokenIndex{.value = 1}], 0);
    CHECK_EQUAL(lexed->tokens.lengths[lex::TokenIndex{.value = 12}], 4);
    CHECK_EQUAL(lexed->tokens.tokens[lex::TokenIndex{.value = 6}].offset(), 8);
    CHECK(lexed->collector.empty());
}
