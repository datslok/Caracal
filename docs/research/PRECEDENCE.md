# Operator precedence in detail

Carbon's exact precedence order, read on Dec 2 2026 for the `parser` step, so Caracal's table can be written cell by cell. It goes with the rule "well-known orders work as usual; a mix whose order isn't obvious is an error asking for brackets" (`docs/design/syntax.md`) and with [PARSER_AND_ERRORS.md](PARSER_AND_ERRORS.md), which covers how the parser uses such a table.

Sources: Carbon's [expressions](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/docs/design/expressions/README.md), [arithmetic](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/docs/design/expressions/arithmetic.md), [logical operators](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/docs/design/expressions/logical_operators.md), [comparisons](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/docs/design/expressions/comparison_operators.md), [`as`](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/docs/design/expressions/as_expressions.md).

## Carbon's rule

"Expression components which lack a relative ordering must be disambiguated by the developer, for example by adding parentheses; otherwise, the expression will be invalid due to ambiguity." The order is a graph; an edge A → B means A binds more loosely than B, and edges are transitive.

## Cell by cell

| Expression | Carbon | Python *(from memory)* |
|---|---|---|
| `a / b * c`, `a * b / c` | `(a / b) * c`: "`*` and `/` can be freely mixed, and are left-associative" | Same |
| `a - b - c` | `(a - b) - c`: `+` and `-` "freely mixed, left-associative" | Same |
| `-1 + -2 * -3` | `(-1) + ((-2) * (-3))`: "unary `-` has higher precedence than binary `*`, `/`, and `%`" | Same |
| `a + b % c` | Error: "no precedence order between `+` and `%`" | `a + (b % c)` |
| `a % b * c` | Error: `%` and `*` are siblings with no edge; "use the same precedence group for modulo and multiplication" was considered and not taken | `(a % b) * c` |
| `-a % b` | `(-a) % b` | Same |
| `a ** b` | No power operator | `**` right-associative, above unary minus on its left: `-x**2` is `-(x**2)` |
| `3 < m < 6`, `a == b == c` | Error: "the comparison operators are non-associative" | Chains |
| `n + m * 3 < n * n and 3 < m` | Comparisons below arithmetic, above `and` / `or` | Same |
| `a and b or c` | Error: `and` and `or` are unordered | `(a and b) or c` |
| `not a and b` | `(not a) and b` | Same |
| `not a == b` | Error: `not` is "incomparable with `==`": "`(not a) == b` or `not (a == b)`?" | `not (a == b)` |
| `a == not b` | Error; write `a == (not b)` | Syntax error |
| `not not a` | Error; write `not (not a)` | `not (not a)` |
| `a + b as T` | Error: "`(a + b) as i64` or `a + (b as i64)`?"; `as` is unordered with arithmetic | No `as` |
| `-a as f64` | `(-a) as f64` | No `as` |
| `a as i64 < b as i64` | Allowed in `as_expressions.md`; the README's graph has no edge between `as` and comparisons, so the docs disagree | No `as` |

## What Carbon's graph says overall

From loosest to tightest: `if … then … else` → assignment (a statement, not an operator) → `and`, `or` (left-associative, unordered with each other) → comparisons, `not` (unordered with each other) → `+ -` and `%` and the bit operators (unordered with each other) → `* /` (above `+ -` only) → unary `-` → calls, indexing, member access (left to right). `as` sits below unary and is unordered with every binary arithmetic operator.

## For Caracal

- **Already decided** (`syntax.md`): `-x^2` is `-(x^2)`, as maths; comparisons chain only one way; `a and b or c` needs brackets.
- **Carbon's cells that follow the same rule:** `%` against `+ - * /` and `not` against `==` are refused because readers disagree on them; `a / b * c` is allowed because every language agrees on it.
- **Caracal has what Carbon lacks:** a power `^`, ranges `..` and `..<`, conversion `->`. Python and Julia make powers right-associative (`2^3^2` is `2^(3^2)`, a tower in maths) *(from memory)*.

## Where a conversion binds (Dec 4 2026)

For `->`, which numbers.md already says "applies to everything on its left". How tightly others bind their conversion:

| Language | Operator | Place | So |
|---|---|---|---|
| Rust | `as` | below unary, above `*` ([Reference](https://doc.rust-lang.org/reference/expressions.html)) | `a * b as f64` converts only `b`, a known trap |
| Kotlin | `as` | below prefix, above `*` ([grammar copy](https://rogerscj.gitbooks.io/kotlin/content/txt/grammar.html)) | the same as Rust |
| Julia | `::` (asserts, doesn't convert) | among the tightest, above `^` ([manual, 0.6](https://docs.julialang.org/en/v0.6/manual/mathematical-operations/)) | `(1 + 2)::Int` needs brackets |
| Swift | `as` | below `+` and ranges, above `??` and comparisons ([Apple](https://developer.apple.com/documentation/swift/operator-declarations)) | `a + b as Double` converts the sum; `x as Double < y` compares |
| C# | `as` | at the comparisons' level *(from memory)* | |

- **Only Swift matches "everything on its left":** below arithmetic, above comparisons, so a converted value can still be compared without brackets.
- **Below comparisons** would make `x -> f64 < limit` read `x -> (f64 < limit)`; no language does it.
- **After the type,** a tighter operator has no clear reading: `a + b -> f64 * 2` could be `((a + b) -> f64) * 2` or not. numbers.md's "use brackets" (`(mass -> f64) * speed^2`) answers it as Caracal's other mixes do (`%` with `+`): brackets needed.
