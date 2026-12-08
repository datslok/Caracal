#include "parse/precedence.h"

namespace parse {

namespace {

// The rows of the table, tightest highest; the exceptions to this ladder are in order() below.
int rank(Group group) {
    switch (group) {
    case Group::power:
        return 10;
    case Group::sign:
        return 9;
    case Group::multiply:
    case Group::divide:
    case Group::remainder:
        return 8;
    case Group::add:
        return 7;
    case Group::convert:
        return 6;
    case Group::range:
        return 5;
    case Group::step:
        return 4;
    case Group::compare:
        return 3;
    case Group::notOperator:
        return 2;
    case Group::andOperator:
    case Group::orOperator:
        return 1;
    }
    return 0;
}

bool isArithmetic(Group group) {
    return group == Group::multiply || group == Group::divide || group == Group::remainder || group == Group::add;
}

bool isLogic(Group group) {
    return group == Group::andOperator || group == Group::orOperator;
}

enum class Direction { up, down, equal, none };

Direction directionOf(lex::TokenKind kind) {
    switch (kind) {
    case lex::TokenKind::less:
    case lex::TokenKind::lessEqual:
        return Direction::up;
    case lex::TokenKind::greater:
    case lex::TokenKind::greaterEqual:
        return Direction::down;
    case lex::TokenKind::equalEqual:
        return Direction::equal;
    default:
        return Direction::none;
    }
}

} // namespace

std::optional<Group> binaryGroup(lex::TokenKind kind) {
    switch (kind) {
    case lex::TokenKind::caret:
        return Group::power;
    case lex::TokenKind::star:
        return Group::multiply;
    case lex::TokenKind::slash:
    case lex::TokenKind::slashSlash:
        return Group::divide;
    case lex::TokenKind::percent:
        return Group::remainder;
    case lex::TokenKind::plus:
    case lex::TokenKind::minus:
        return Group::add;
    case lex::TokenKind::arrow:
        return Group::convert;
    case lex::TokenKind::dotDot:
    case lex::TokenKind::dotDotLess:
    case lex::TokenKind::lessDotDot:
    case lex::TokenKind::lessDotDotLess:
        return Group::range;
    case lex::TokenKind::byKeyword:
        return Group::step;
    case lex::TokenKind::inKeyword:
    case lex::TokenKind::less:
    case lex::TokenKind::lessEqual:
    case lex::TokenKind::greater:
    case lex::TokenKind::greaterEqual:
    case lex::TokenKind::equalEqual:
    case lex::TokenKind::notEqual:
        return Group::compare;
    case lex::TokenKind::andKeyword:
        return Group::andOperator;
    case lex::TokenKind::orKeyword:
        return Group::orOperator;
    default:
        return std::nullopt;
    }
}

std::optional<Group> prefixGroup(lex::TokenKind kind) {
    switch (kind) {
    case lex::TokenKind::minus:
    case lex::TokenKind::plus:
        return Group::sign;
    case lex::TokenKind::notKeyword:
        return Group::notOperator;
    default:
        return std::nullopt;
    }
}

Order order(Group left, Group right) {
    if (left == right) {
        switch (left) {
        case Group::power:
            // A tower reads top-down, as in maths.
            return Order::rightFirst;
        case Group::divide:
        case Group::remainder:
        case Group::range:
        case Group::step:
            return Order::ambiguous;
        case Group::compare:
            return Order::chain;
        default:
            return Order::leftFirst;
        }
    }
    const bool remainderWithArithmetic =
        (left == Group::remainder && isArithmetic(right)) || (right == Group::remainder && isArithmetic(left));
    const bool afterDivision = left == Group::divide && right == Group::multiply;
    // `0 .. 10 by 2 .. 20`: a range is made once, its step last.
    const bool intervalAfterStep = left == Group::step && right == Group::range;
    const bool andWithOr = isLogic(left) && isLogic(right);
    const bool notBeforeAnythingButLogic = left == Group::notOperator && !isLogic(right);
    // `a + b -> f64 * 2` reads two ways, and so does `1 .. n -> u8`: the interval or its end (docs/design/syntax.md).
    const bool tighterAfterConversion = left == Group::convert && rank(right) > rank(Group::convert);
    const bool conversionBesideRange =
        (left == Group::convert && right == Group::range) || (left == Group::range && right == Group::convert);
    if (remainderWithArithmetic || afterDivision || intervalAfterStep || andWithOr || notBeforeAnythingButLogic ||
        tighterAfterConversion || conversionBesideRange) {
        return Order::ambiguous;
    }
    // Equal ranks left here are `*` before `/`, which go left to right.
    return rank(left) >= rank(right) ? Order::leftFirst : Order::rightFirst;
}

bool prefixMayFollow(Group left, Group prefix) {
    return prefix != Group::notOperator || isLogic(left);
}

bool comparisonsChain(lex::TokenKind left, lex::TokenKind right) {
    const Direction direction = directionOf(left);
    return direction != Direction::none && direction == directionOf(right);
}

bool isAssignment(lex::TokenKind kind) {
    switch (kind) {
    case lex::TokenKind::equal:
    case lex::TokenKind::plusEqual:
    case lex::TokenKind::minusEqual:
    case lex::TokenKind::starEqual:
    case lex::TokenKind::slashEqual:
    case lex::TokenKind::slashSlashEqual:
    case lex::TokenKind::caretEqual:
    case lex::TokenKind::atEqual:
    case lex::TokenKind::percentEqual:
        return true;
    default:
        return false;
    }
}

} // namespace parse
