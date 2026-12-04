#include "check/checker.h"

#include <algorithm>
#include <compare>
#include <format>
#include <vector>

namespace check {

bool opensStart(lex::TokenKind op) {
    return op == lex::TokenKind::lessDotDot || op == lex::TokenKind::lessDotDotLess;
}

bool opensEnd(lex::TokenKind op) {
    return op == lex::TokenKind::dotDotLess || op == lex::TokenKind::lessDotDotLess;
}

// A `by` node's interval: its left side, through any brackets round it.
void BodyChecker::noteRangeInterval(std::uint32_t node) {
    if (context.node(node).kind != parse::NodeKind::infixOperator ||
        context.tokenKind(node) != lex::TokenKind::byKeyword) {
        return;
    }
    std::uint32_t left = shape->subtreeBegin(node - 1) - 1;
    while (context.node(left).kind == parse::NodeKind::paren) {
        --left;
    }
    rangeIntervals.push_back(left);
}

/*
 * An interval whose ends are both typed in place warns when it holds nothing (the user's rule,
 * docs/design/intervals.md); one a `by` makes into a range waits for its step, as `10 .. 0 by -1` counts down. Whole
 * ends are kept for that range, or a loop. Ends from a const never warn: a const is a setting, 0 on purpose.
 */
void BodyChecker::noteWrittenEnds(Operand& made, std::uint32_t node, const Operand& start, const Operand& end) {
    if (!isConstant(start) || !isConstant(end) || start.fromConst || end.fromConst) {
        return;
    }
    const lex::TokenKind op = context.tokenKind(node);
    const bool whole = start.kind == OperandKind::wholeNumber && end.kind == OperandKind::wholeNumber;
    if (whole) {
        writtenEnds.push_back({.start = start.whole,
                               .end = end.whole,
                               .openStart = opensStart(op),
                               .openEnd = opensEnd(op),
                               .startSpan = start.span,
                               .opSpan = context.nodeSpan(node),
                               .endSpan = end.span});
        made.writtenEnds = static_cast<std::uint32_t>(writtenEnds.size());
    }
    if (std::ranges::binary_search(rangeIntervals, node)) {
        return;
    }
    const std::partial_ordering order = whole ? start.whole <=> end.whole : asDouble(start) <=> asDouble(end);
    const bool empty = order == std::partial_ordering::greater ||
                       (order == std::partial_ordering::equivalent && (opensStart(op) || opensEnd(op)));
    if (!empty) {
        return;
    }
    std::vector<diagnostics::Help> help;
    if (whole && order == std::partial_ordering::greater) {
        const std::string countdown = writtenRange(writtenEnds.back(), base::BigInteger(-1));
        help.push_back({.text = std::format("to count down, write `{}`", countdown)});
    }
    context.report(diagnostics::Kind::emptyInterval, made.span, "this interval is empty", std::move(help));
}

// A range of written ends and a written step that holds no point; the help turns the step round if that gives some.
void BodyChecker::warnIfEmptyRange(const Operand& interval, const Operand& step, base::Span span) {
    if (interval.writtenEnds == 0 || step.kind != OperandKind::wholeNumber || step.fromConst) {
        return;
    }
    const WrittenEnds& ends = writtenEnds[interval.writtenEnds - 1];
    if (!rangeIsEmpty(ends, step.whole)) {
        return;
    }
    std::vector<diagnostics::Help> help;
    const base::BigInteger turned = -step.whole;
    if (!rangeIsEmpty(ends, turned)) {
        const bool up = turned > base::BigInteger(0);
        help.push_back(
            {.text = std::format("to count {}, write `{}`", up ? "up" : "down", writtenRange(ends, turned))});
    }
    context.report(diagnostics::Kind::emptyRange, span, "this range is empty", std::move(help));
}

// A loop takes an interval's whole numbers: `5 <..< 6` holds 5.5 but none of them.
void BodyChecker::warnIfNoWholeInside(const Operand& over) {
    if (over.writtenEnds == 0) {
        return;
    }
    const WrittenEnds& ends = writtenEnds[over.writtenEnds - 1];
    // A start at or past its end was warned as empty already, or is one point.
    if (ends.start >= ends.end) {
        return;
    }
    const base::BigInteger first = ends.openStart ? ends.start + base::BigInteger(1) : ends.start;
    const base::BigInteger last = ends.openEnd ? ends.end - base::BigInteger(1) : ends.end;
    if (first > last) {
        context.report(diagnostics::Kind::emptyInterval, over.span,
                       "no whole number lies between this interval's ends, so the loop never runs");
    }
}

// A range's points are start + k * step between its ends, a `<` leaving its end out (docs/design/intervals.md).
bool BodyChecker::rangeIsEmpty(const WrittenEnds& ends, const base::BigInteger& step) {
    const base::BigInteger first = ends.openStart ? ends.start + step : ends.start;
    const std::strong_ordering past = step > base::BigInteger(0) ? first <=> ends.end : ends.end <=> first;
    return past == std::strong_ordering::greater || (past == std::strong_ordering::equal && ends.openEnd);
}

// The range as the user would write it, the ends as they wrote them.
std::string BodyChecker::writtenRange(const WrittenEnds& ends, const base::BigInteger& step) const {
    return std::format("{} {} {} by {}", context.textOf(ends.startSpan), context.textOf(ends.opSpan),
                       context.textOf(ends.endSpan), step.toString());
}

} // namespace check
