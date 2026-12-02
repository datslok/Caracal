#include "test.h"

#include "compile_helpers.h"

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

const lex::Token& tokenAt(const FrontEnd& front, std::uint32_t index) {
    return front.tokens.tokens[lex::TokenIndex{.value = index}];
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
    CHECK_EQUAL(front->tokens.integers[lex::IntegerId{.value = 0}], 18446744073709551615u);
}

TEST(aNumberTooLargeForAnyWholeTypeIsAMessage) {
    const std::string expected = "1:7 number-too-large: `18446744073709551616` " + tooLargeForI64 + " (20)";
    CHECK_EQUAL(messagesFor("print(18446744073709551616)\n"), (Lines{expected}));
}

TEST(anUnexpectedCharacterIsAMessageAndLexingGoesOn) {
    CHECK_EQUAL(messagesFor("print(4$2)\nx := 1\n"), (Lines{"1:8 unexpected-character: unexpected character `$` (1)",
                                                            "2:3 unexpected-character: unexpected character `:` (1)",
                                                            "2:4 unexpected-character: unexpected character `=` (1)"}));
}

// A character of several bytes is one message, underlined whole.
TEST(anUnexpectedCharacterIsWholeEvenInUtf8) {
    CHECK_EQUAL(messagesFor("x€\n"), (Lines{"1:2 unexpected-character: unexpected character `€` (3)"}));
}
