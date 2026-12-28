#pragma once

// The parser's insides, shared by its source files, one idea each: parse.cpp the loop over lines, blocks and
// recovery; statements.cpp each kind of line; expression.cpp expressions; choice.cpp `if c then a else b`;
// unnamed.cpp `x => x^2`; precedence.cpp the operator table.
// Everything else uses parse/parse.h.

#include "parse/parse.h"
#include "parse/precedence.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace parse {

// An operator or bracket waiting in an expression while what follows it is read (expression.cpp).
struct Pending {
    // `namedPart`: a tuple part's `name :=` or `name:`, waiting for its value or type; at the `:=` or `:`.
    // `namedArgument`: a call's `name =`, waiting for its value; at the `=`.
    // `choiceIf`, `choiceThen` and `choiceElse`: an `if c then a else b` whose condition, first or second value is
    // being read; at the `if`.
    // `mapsTo`: an unnamed function's `=>`, waiting for its value.
    enum class Kind : std::uint8_t {
        binary,
        prefix,
        paren,
        call,
        index,
        // `[` where an operand starts: a list's elements follow (docs/design/lists.md).
        list,
        namedPart,
        namedArgument,
        choiceIf,
        choiceThen,
        choiceElse,
        mapsTo
    };
    Kind kind;
    Group group = Group::power;
    lex::TokenIndex token;
    // A comparison continuing a chain.
    bool chained = false;
    // Plain brackets: the parts finished by a comma so far, so any makes a tuple; and whether a part was named.
    std::uint32_t commas = 0;
    bool named = false;
};

inline bool isOperator(const Pending& entry) {
    return entry.kind == Pending::Kind::binary || entry.kind == Pending::Kind::prefix;
}

inline bool isChoice(const Pending& entry) {
    return entry.kind == Pending::Kind::choiceIf || entry.kind == Pending::Kind::choiceThen ||
           entry.kind == Pending::Kind::choiceElse;
}

// What an indented block belongs to, kept on a stack while its lines are read.
enum class Opened : std::uint8_t {
    // An `if` whose clauses may still follow; under the block of its latest clause.
    ifChain,
    ifBlock,
    elifBlock,
    elseBlock,
    whileBlock,
    forBlock,
    functionBlock,
    // A struct's fields and methods, each line read by parseField.
    structBlock,
    // An interface's methods and operators, each line read by parseRequirement.
    interfaceBlock,
    // A block no line opened: reported, its lines read as if not indented.
    strayBlock,
};

struct OpenBlock {
    Opened kind;
    // The token the closing node is at: `if`, `while`, `for`, a function's `:=`.
    lex::TokenIndex token;
    // For a function's block: its first token, and the block's start node.
    lex::TokenIndex firstToken = {};
    NodeIndex startNode = {};
    // For an if chain: its else has been read, so nothing more may join it.
    bool closed = false;
    // For a struct: its first field with a default, after which every field needs one.
    std::optional<lex::TokenIndex> firstDefault = std::nullopt;
};

class Parser {
public:
    Parser(const lex::TokenizedFile& tokens, const source::SourceFiles& files, diagnostics::Collector& collector)
        : tokens(tokens), files(files), collector(collector) {}

    Tree run();

private:
    // parse.cpp
    void closeFinishedIfChain();
    void closeBlock();
    void finishOpened(const OpenBlock& opened);
    void startStrayBlock(diagnostics::Kind messageKind, std::string message);
    void parseLine();
    void recover(std::size_t lineStart, std::size_t opensAtLineStart, lex::TokenIndex firstToken);
    void skipLine();
    void skipBlock();
    bool inside(Opened kind) const;
    void skipIndentedInStruct();
    bool openBlock(Opened kind, lex::TokenIndex token);
    bool parseLineBody(Opened kind, lex::TokenIndex token);
    bool endHeader(lex::TokenIndex keyword);
    void reportHeaderColon(const std::string& keywordText, std::optional<lex::TokenKind> word);
    bool endLine();
    void fail(diagnostics::Kind messageKind, std::string message, std::vector<diagnostics::Help> help = {});
    // Every message the parser tells is an error.
    diagnostics::Reported report(diagnostics::Kind messageKind, lex::TokenIndex at, std::string message,
                                 std::vector<diagnostics::Help> help = {});
    base::Span tokenSpan(lex::TokenIndex token) const;

    // keyword_names.cpp
    bool failIfKeywordNamed();
    bool definesFunctionHere() const;
    bool usedAsName(diagnostics::Kind expected) const;
    std::vector<diagnostics::Help> keywordHelp(diagnostics::Kind expected) const;

    // statements.cpp
    bool parseStatement();
    bool parseIf();
    bool parseClause();
    bool parseWhile();
    bool parseFor();
    bool parseReturn();
    bool parseBare(NodeKind kind);
    bool parseDefinition(NodeKind nodeKind = NodeKind::definition);
    bool parseTypedDefinition(NodeKind nodeKind = NodeKind::typedDefinition);
    void takeSliceOfName(bool isConst);
    void takeLookOfName(bool isConst);
    bool parseDefined(NodeKind nodeKind, bool mayLook);
    bool parseConst();
    bool parseFunction();
    bool parseParameters();
    bool parseReturnType();
    NodeKind takeReturnWords();
    void reportSliceBeforeMut();
    bool parseBlanksAfterName();
    bool parseBlanks();
    bool parseWhere();
    bool parseFunctionBody();
    std::optional<lex::TokenIndex> operatorDefined() const;
    std::uint32_t afterBrackets(std::uint32_t index) const;
    std::uint32_t afterBlanks(std::uint32_t index) const;
    bool parseOperatorDefinition(lex::TokenIndex symbol);
    bool parseOperatorSides(lex::TokenIndex symbol);
    bool parseOperatorSide();
    bool failUndefinable(lex::TokenIndex symbol, bool isPrefix);
    bool parseParameter(std::optional<lex::TokenIndex>& firstDefault);
    void skipMisplacedMut(const char* message);

    // parameter_words.cpp: where a parameter says `mut` and `keep`.
    struct ParameterWords {
        std::optional<lex::TokenIndex> mut = std::nullopt;
        std::optional<lex::TokenIndex> keep = std::nullopt;
        std::optional<lex::TokenIndex>& of(lex::TokenKind word) {
            return word == lex::TokenKind::mutKeyword ? mut : keep;
        }
    };
    static bool isParameterWord(lex::TokenKind word);
    ParameterWords takeWordsBeforeName();
    void takeWordsAfterColon(ParameterWords& words, lex::TokenIndex name);
    void takeSliceBeforeName();
    void takeSliceBeforeType(const ParameterWords& words, lex::TokenIndex name);
    bool isFunctionType(std::uint32_t start) const;
    bool atFunctionInput(std::uint32_t word);
    bool takeSliceOfFunctionInput();
    void failKeepInExpression();
    void failMutInType();
    void reportAfterColon(lex::TokenIndex word, lex::TokenIndex name);
    void reportKeptNeedsNoMut(lex::TokenIndex mut);
    diagnostics::Help withoutWord(lex::TokenIndex word) const;
    base::Span spanWithSpace(lex::TokenIndex word) const;
    bool failIfFieldSays(std::uint32_t word);
    bool failIfFieldStartsWithWord();
    void skipWordOfOperatorSide();

    // statements.cpp
    void skipMisplaced(diagnostics::Kind problem, const char* message);
    bool parseStruct();
    bool parseInterface();
    bool openMembers(NodeKind start, Opened block, const std::string& lines, const std::string& has);
    bool parseField();
    bool parseTypedField();
    void reportUnnamedPart();
    bool parseImplements();
    bool parseCheck();
    bool parseRequirement();
    bool parseExpressionLine();
    void finishBodyValue();
    bool parseUnpacking();
    bool parseNamesInBrackets(std::size_t firstNode);
    bool parseUnpackedValue(std::size_t firstNode);
    void namesChange(std::size_t firstNode);
    bool parseValue();
    bool parseValues();
    void reportTupleNeedsBrackets(lex::TokenIndex first, lex::TokenIndex last);
    bool commaOutsideBrackets() const;
    bool namesInBrackets() const;
    bool parseUnpackParts(bool inBrackets);
    bool parseUnpackPart();
    bool startsPlace() const;
    bool parsePlace();
    bool startsUnpacking() const;
    std::uint32_t afterBlanks() const;
    bool startsStructWithBlanks() const;
    bool startsFunction() const;
    bool startsHeader() const;
    bool changesSomething() const;

    // expression.cpp
    bool parseExpression();
    bool parseOperand(bool& callJustOpened);
    void goOnAtSameIndent();
    bool parseBinary(Group group);
    bool closeBracket();
    bool nextArgument();
    bool startsNamedPart() const;
    bool startsNamedArgument() const;
    void finishNamedPart();
    bool parseDotName();
    bool holdsPosition(const Pending& bracket) const;
    void failTooFewParts(const Pending& paren, bool trailingComma);
    void addTop();
    void addOperators();
    bool insideBrackets() const;
    bool leavesOutEnd() const;
    bool takeOpenEnd(NodeKind nodeKind, lex::TokenIndex range, bool refused);
    void failUnclosed();
    void failBrackets(const Pending& left);
    void failChain(const Pending& left);
    bool endsNoInputs() const;
    bool afterArrow() const;
    void failNothing();
    bool parseType();

    // choice.cpp
    bool takesSideMut();
    bool startsChoice() const;
    bool parseChoiceIf();
    bool insideChoice(Pending::Kind part) const;
    void startChoiceValue(Pending::Kind part);
    bool reportedInSecondValue(Group group);
    bool reportedUnfinishedChoice();
    bool finishValue();

    // unnamed.cpp
    bool startsUnnamed() const;
    bool parseUnnamedStart();
    void parseInput();
    bool reportedChangeInUnnamed();

    lex::TokenKind kind() const {
        return tokens.tokens[here()].kind();
    }

    lex::TokenKind kindAt(std::uint32_t index) const {
        return tokens.tokens[lex::TokenIndex{.value = index}].kind();
    }

    std::string_view tokenText(lex::TokenIndex token) const {
        return files.textAt(
            {.start = files.position(tokens.file, tokens.tokens[token].offset()), .length = tokens.lengths[token]});
    }

    lex::TokenIndex here() const {
        return lex::TokenIndex{.value = current};
    }

    void add(NodeKind nodeKind, lex::TokenIndex token) {
        tree.push({.kind = nodeKind, .token = token});
    }

    // A node standing for what a message told, holding its receipt.
    void addError(NodeKind nodeKind, lex::TokenIndex token, diagnostics::Reported receipt) {
        tree.errorReceipts.emplace(tree.push({.kind = nodeKind, .token = token}), receipt);
    }

    // Adds a node at the current token and moves past it.
    void take(NodeKind nodeKind) {
        add(nodeKind, here());
        ++current;
    }

    const lex::TokenizedFile& tokens;
    const source::SourceFiles& files;
    diagnostics::Collector& collector;
    Tree tree;
    std::vector<OpenBlock> opens;
    // The expression's stack, kept between expressions so it is allocated once.
    std::vector<Pending> pending;
    std::uint32_t current = 0;
    // The statement's first token, a one-line body's own, so a message can show its line rewritten.
    lex::TokenIndex statementStart;
    // The expression is a function body's first line, so an operator or `else` starting the next line at the same
    // indent goes on with it (the user's rule, docs/design/lines.md).
    bool linesUp = false;
    // The expression is a type, which may be a function's.
    bool readingType = false;
    // Its first token; and whether it is a function's, looked up at its first `keep`.
    std::uint32_t typeStart = 0;
    std::optional<bool> typeIsFunctions = std::nullopt;
    // A failed line has reported its one message: its receipt.
    std::optional<diagnostics::Reported> failure = std::nullopt;
    // The names the line defines, so a failure leaves an invalid definition at each rather than an error statement.
    std::vector<lex::TokenIndex> definedNames;
    // The first element, field or part among the names a line unpacks into, which only `=` may change.
    std::optional<lex::TokenIndex> firstPlace = std::nullopt;
    // The value of an `x := ...` is being read, where each side of a choice may take a `mut`.
    bool sidesTakeMut = false;
    // An `if` line failed: its `elif` and `else` lines are skipped in silence, with their blocks.
    bool skippingClauses = false;
};

} // namespace parse
