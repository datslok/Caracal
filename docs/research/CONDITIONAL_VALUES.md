# Choosing between two values

How other languages choose between two values on one line, read on Dec 8 2026 before building `a if c else b`. Python's order was taken then without asking; section 5, Dec 13 2026, is on the order.

## 1. How far each side reaches

- **Python:** almost the loosest of all; only `lambda` and Python's own `:=` are looser ([reference][py]). So `10 + a if a > 5 else b` is `(10 + a) if a > 5 else b`.
- **It is a known trap.** With `a = 1` and `b = 4`, "you might expect the result to be 14, but it actually returns 4" ([Stack Abuse][sa]). The same surprise was reported as a Python bug, with bitwise or: "it came as a big surprise to me" ([issue 42900][bug]).
- **Carbon:** `if c then a else b` "cannot appear as the operand of any operator", so `1 * if c then 2 else 3` is an error. The last value "extends as far to the right as possible": `if c then 2 else 3 + 4` ends in `3 + 4` ([design][carbon]). With the `if` first, nothing on its left can be swallowed, so Python's trap can't happen.

## 2. Several in a row

- **Python and Mojo** group from the right: `a if b else c if d else e` is `a if b else (c if d else e)` ([Python][py], [Mojo][mojo]).
- **Julia** chains `? :` alike, one case a line ([manual][julia]). **Carbon** chains too ([proposal][carbon911]).
- **JavaScript's linters** have a rule against it, `no-nested-ternary`, as harder to follow ([ESLint][eslint]).

## 3. The two values' types

- **Carbon:** the two meet in a common type: the same type, or the one the other converts to by itself. The order never matters ([design][carbon]).
- **Swift's `if` as a value:** each side, "when type checked independently, must produce the same type", so `0` beside `1.0` is an error unless a type is written. Its older `? :` takes that mix: `let x = p ? 0 : 1.0` is a `Double` ([SE-0380][swift]).

## 4. What runs

- **Only the chosen side,** the condition first, in Python and Mojo ([Python][py], [Mojo][mojo]). Guido van Rossum held this "essential" ([PEP 308][pep]): the condition often guards the value, as in `1 // n if n != 0 else 0`.
- **In LLVM:** Clang emits a `select`, with no jump, when both sides are "cheap and safe to evaluate … unconditionally"; otherwise two blocks that meet again ([CGExprScalar.cpp][clang]).

## 5. Which comes first

- **Python** took `X if C else Y` in 2005, decided by Guido van Rossum after a vote in which no form had a clear majority; `if C then X else Y` was among those weighed ([PEP 308][pep]). He preferred it for adding no keyword and no extra symbols; the criticism he heard was mostly that the condition sits in the middle (python-list, 2003, read in a search's results only).
- **Condition first, with `then`:** Carbon (section 1); Haskell, OCaml and Pascal's family *(from memory)*. C, Julia and Swift's `c ? a : b` put it first too; Rust's and Swift's newer `if c { a } else { b }` is the long `if` itself *(from memory)*.
- **What it changes here:** nothing can be swallowed on the left, Python's trap (section 1), and the parts are written in the order they run.

## What it leaves Caracal to decide

- Which comes first (section 5; decided Dec 13 2026, the condition, [syntax](../design/syntax.md)).
- Whether arithmetic beside it needs brackets (section 1; decided Dec 8 2026, yes, [syntax](../design/syntax.md)).
- Whether several in a row need brackets (section 2; decided Dec 8 2026, no, but best practice, [syntax](../design/syntax.md)).
- What a whole number beside a decimal gives (section 3; decided Dec 8 2026, the decimal's type, [syntax](../design/syntax.md)).

Running only the chosen side isn't a choice: working out both would make the guard above stop the program.

[py]: https://docs.python.org/3/reference/expressions.html#conditional-expressions
[sa]: https://stackabuse.com/bytes/pythons-ternary-conditional-operator
[bug]: https://mail.python.org/pipermail/python-bugs-list/2021-January/465905.html
[carbon]: https://github.com/carbon-language/carbon-lang/blob/trunk/docs/design/expressions/if.md
[carbon911]: https://github.com/carbon-language/carbon-lang/blob/trunk/proposals/p000911-conditional-expressions.md
[mojo]: https://mojolang.org/docs/reference/expressions/
[julia]: https://docs.julialang.org/en/v1/manual/control-flow/
[eslint]: https://eslint.org/docs/latest/rules/no-nested-ternary
[swift]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0380-if-switch-expressions.md
[pep]: https://peps.python.org/pep-0308/
[clang]: https://github.com/llvm/llvm-project/blob/main/clang/lib/CodeGen/CGExprScalar.cpp
