# The parser, the first checker and error messages

How other compilers parse without recursion, keep going after a mistake, word their messages and test them, read on Dec 1 2026 for phase 2 (`caracal run fib.car`; "a typo gives a clear error with line and column"). It builds on [COMPILER_LAYOUT.md](COMPILER_LAYOUT.md) (Carbon's layers) and [LAYOUT.md](../LAYOUT.md) (the parser runs on a loop and a stack). Unchecked facts are marked *(from memory)*.

## Carbon's parser in detail

The closest model again: C++ on LLVM, no recursion, a flat tree ([parse.md](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/docs/parse.md)).

- **The main loop:** a stack of states, each listed once in `state.def`; the loop calls the top state's `Handle…` function until the stack is empty ([parse.cpp](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/parse/parse.cpp)). A handler pops its state, adds nodes and pushes what comes next; "the *next* state is always pushed *last*".
- **The tree is a flat vector in postorder,** children before parent, 8 bytes a node: kind, token, a `has_error` bit ([tree.h](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/parse/tree.h)). "If the tree is valid, there will be one node per token, so reserve once."
- **No subtree sizes any more:** the doc "may eliminate" them, tree.h has none, and a separate `TreeAndSubtrees` works them out only for printing and verifying. Instead **each node kind has a fixed number of children or starts with a bracketing node** (an infix operator has two; a statement begins with its introducer).
- **Keywords pick the path:** an introducer (`if`, `fn`, `var`) chooses the states with a `switch`.
- **The lexer matches every bracket pair,** so the parser can jump a whole `( … )` at once ([context.cpp](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/parse/context.cpp)).

## Precedence as a partial order

Carbon has no single ladder of operators ([expressions](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/docs/design/expressions/README.md)): "Precedence orderings will only be added when it's reasonable to expect most developers to understand the precedence without parentheses." Operators with no order between them need brackets, or the expression is an error.

| Expression | Carbon |
|---|---|
| `a + b * c` | `a + (b * c)` |
| `not x or y` | `(not x) or y` |
| `x & y == z` | `(x & y) == z` |
| `a and b or c`, `x & y \| z`, `a + b & c` | error: parentheses needed |

**How the parser uses it** ([precedence.h](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/parse/precedence.h), [handle_expr.cpp](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/parse/handle_expr.cpp)): `GetPriority(left, right)` answers `LeftFirst`, `RightFirst` or `Ambiguous` for two neighbouring operators; associativity is `GetPriority(op, op)`. The expression loop's stack entry holds the surrounding precedence and the left side's. A new operator must bind tighter than the surroundings, or the loop hands back; against the left side it must be `LeftFirst`, or it reports "parentheses are required to disambiguate operator precedence", marks `has_error` and parses on.

## Precedence elsewhere

| Compiler | Method | `a < b < c` |
|---|---|---|
| **Zig** | Precedence climbing, recursing on the right with `prec + 1`; one table, 10 (`or`) to 70 (`*`), "higher precedence numbers are stickier" ([Parse.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/zig/Parse.zig)) | Error, `chained_comparison_operators` |
| **Rust** | Precedence climbing, recursing on the right; 15 levels, `Fixity` left, right or none ([parser.rs](https://raw.githubusercontent.com/rust-lang/rust/master/compiler/rustc_ast/src/util/parser.rs), [expr.rs](https://raw.githubusercontent.com/rust-lang/rust/master/compiler/rustc_parse/src/parser/expr.rs)) | Comparisons are `Fixity::None` ([ast.rs](https://raw.githubusercontent.com/rust-lang/rust/master/compiler/rustc_ast/src/ast.rs)): "comparison operators cannot be chained", help: "split the comparison into two", `1 < 2 && 2 < 3` ([UI test](https://raw.githubusercontent.com/rust-lang/rust/master/tests/ui/parser/chained-comparison-suggestion.stderr)) |
| **Carbon** | The state stack above | Not associative *(from memory)* |
| **Python** | PEG grammar | `a < b and b < c` *(from memory)* |

- **Pratt parsing** is the same idea with a left and a right "binding power" per operator; the loop stops "as soon as it sees something weaker than `min_bp`" ([matklad](https://matklad.github.io/2020/04/13/simple-but-powerful-pratt-parsing.html)).
- **Without recursion:** the only recursion is "parse the right side, then come back", so it becomes a pushed state holding the operator and its precedence, as in Carbon. Dijkstra's shunting-yard is the older form *(from memory)*.

## Keeping going after a syntax error

All here but Python report many errors a run. The recipe: say what was expected, skip to a safe place, mark the tree, and don't let the next error be a ghost of this one.

- **Carbon:** an `InvalidParse` node where a construct can't be built; `has_error` on the parent only when checking couldn't go on ("conservative"); `SkipPastLikelyEnd` skips to a `;`, an unmatched `}`, or **the next line indented no deeper than the line the error began on**. Every error path consumes a token, so the loop can't spin ([parse.md](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/docs/parse.md), [context.cpp](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/parse/context.cpp)).
- **Zig:** `warn` records and goes on, `fail` stops the rule; `findNextStmt` skips to a `;` at the same depth or an unmatched `}`, `findNextContainerMember` to the next declaration keyword ([Parse.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/zig/Parse.zig)).
- **Rust:** `recover_stmt` skips, counting bracket depth, to an unmatched `}` or a `;`. "expected one of `…`, found `…`" lists up to six tokens; a missing `;` before a new line is reported and treated as present. `recover_from_…` functions catch other languages' habits (`===`, `x++`, `and`), and a parser snapshot tries a guess and rewinds ([diagnostics.rs](https://raw.githubusercontent.com/rust-lang/rust/master/compiler/rustc_parse/src/parser/diagnostics.rs)).
- **Swift's new parser** never fails: stray text becomes "unexpected" nodes, absent syntax "missing" tokens, reported by a later pass; the tree prints back byte for byte ([SwiftParser](https://raw.githubusercontent.com/swiftlang/swift-syntax/main/Sources/SwiftParser/SwiftParser.docc/SwiftParser.md)).
- **In general** ([matklad](https://matklad.github.io/2023/05/21/resilient-ll-parsing-tutorial.html)): each loop has a recovery set of tokens that can follow it; "item parsing *must* consume at least one token"; a "fuel" counter panics when progress stops.
- **Clang:** "Clang must recover from errors as if the fix-it had been applied", so a corrected typo causes no second error ([Internals](https://clang.llvm.org/docs/InternalsManual.html)).

**In an indentation language:**

- **Python's lexer makes `INDENT` and `DEDENT` tokens** from a stack of indent widths; a dedent to a width not on the stack is a lexer error ([lexical analysis](https://docs.python.org/3/reference/lexical_analysis.html)). Blocks look bracketed to the parser, and an end of line or `DEDENT` is a natural restart.
- **Python stops at the first syntax error** ("will **automatically stop parsing**", [parser.md](https://raw.githubusercontent.com/python/cpython/main/InternalDocs/parser.md)). Its good messages come from a second pass with `invalid_` rules that match only known mistakes and "by design … cannot succeed"; otherwise the error sits at "the furthest token that was attempted".
- **Elm: every top-level definition starts in column 0,** so "the compiler can always pinpoint the particular definition that contains a syntax error. No more errors at the end of the file!" ([The Syntax Cliff](https://github.com/elm/elm-lang.org/blob/master/pages/news/the-syntax-cliff.elm)).

## What makes a good message

| Source | Lessons |
|---|---|
| **Elm** ([Errors for Humans](https://github.com/elm/elm-lang.org/blob/master/pages/news/compiler-errors-for-humans.elm), 2015) | "The error shows the code exactly as you wrote it", with line numbers; "every message has a useful hint"; red for the problem, a coloured rule between messages; short context above the code, details below; JSON for editors |
| **Elm** ([Syntax Cliff](https://github.com/elm/elm-lang.org/blob/master/pages/news/the-syntax-cliff.elm), 2019) | Syntax errors show correct examples and link a page teaching the feature; first person, "I got stuck here"; beginners give up at syntax errors and rarely complain, so designers don't hear it |
| **Rust** ([dev guide](https://rustc-dev-guide.rust-lang.org/diagnostics.html)) | Level, optional code (`E0308`, `rustc --explain`), message, the source with labelled spans, then `note` and `help`; suggestions say how safe they are to apply; lowercase, no full stop, code in backticks, smallest span; "avoid 'did you mean'" |
| **Clang** ([diagnostics](https://clang.llvm.org/diagnostics.html), [Internals](https://clang.llvm.org/docs/InternalsManual.html)) | Columns, a caret, ranges underlined; "exactly the pertinent information"; "missing semicolon" over "syntax error"; fix-its for sure fixes; lowercase, no full stop |
| **Python 3.10–3.13** ([3.10](https://docs.python.org/3/whatsnew/3.10.html), [3.12](https://docs.python.org/3/whatsnew/3.12.html), [3.13](https://docs.python.org/3/whatsnew/3.13.html)) | "'{' was never closed" at the opening bracket; "expected ':'"; "Perhaps you forgot a comma?"; "Maybe you meant '==' instead of '='?"; "expected an indented block after 'if' statement in line 2"; "Did you mean: …?"; "Did you forget to import 'sys'?"; `^^^^` underlines; colour by default (3.13) |
| **Carbon** ([diagnostics](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/docs/diagnostics.md), [rendering](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/docs/diagnostics_rendering.md)) | Lowercase fragments, no full stop; say what was observed; avoid "allowed", "legal", "valid"; a framed snippet, plus a one-line form `foo.carbon:4:3-9: error: …` |

They agree: **the line as written with the spot underlined, one plain statement of what's wrong, then how to fix it.** They differ in tone (Elm's "I") and whether a fix is a question ("Did you mean") or a statement.

### "Did you mean `fib`?"

| | Rust ([edit_distance.rs](https://raw.githubusercontent.com/rust-lang/rust/master/compiler/rustc_span/src/edit_distance.rs)) | Python ([suggestions.c](https://raw.githubusercontent.com/python/cpython/main/Python/suggestions.c)) |
|---|---|---|
| **Distance** | Restricted Damerau-Levenshtein: swapping neighbours (`fbi`) is one edit | Levenshtein; insert or delete costs 2, a case-only change 1 |
| **Limit** | `max(len, 3) / 3` edits: 1 up to 5 letters, 2 for 6 to 8 | `(len + candidateLen + 3) × 2 / 6`, about a third of the letters |
| **Also** | An exact match ignoring case first; then words split on `_` and sorted | None past 750 candidates or 40 letters |

Rust states it: "help: a local variable with a similar name exists", showing the fixed line ([UI tests](https://github.com/rust-lang/rust/tree/master/tests/ui/resolve)). Candidates are the names in scope, so the cost grows with what's visible, not with the program.

## Checking the slice

- **One pass over the postorder tree, like a calculator** ([check/README.md](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/docs/check/README.md)): `1 * 2 + 3` is handled "like an RPN calculator", literals pushing on the node stack, operators popping two and pushing one. A parent pops its fixed child count, or down to its bracketing node. "Information accumulation": when a line is checked, all it needs was seen earlier.
- **`x := 5`:** the literal pushes "5, a whole number"; `:=` pops it and adds `x` with that type to the innermost scope (an error if it's already there). A block's opening node pushes a scope, its end pops it. `velocty = …` finds nothing and gets suggestions from the scopes in reach.
- **No cascades** *(from memory, checked in part)*: rustc gives a failed expression the type `ty::Error`, which later checks accept silently; Carbon has an "error" type and constant. Rust's `ErrorGuaranteed` exists only once an error is reported, so "compilation is statically guaranteed to fail" ([dev guide](https://rustc-dev-guide.rust-lang.org/diagnostics/error-guaranteed.html)).

### Functions defined later in the file

| Language | Rule |
|---|---|
| **Carbon** | "name lookup only finds names declared earlier"; forward declarations; member bodies wait for the class's end ([information accumulation](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/docs/project/principles/information_accumulation.md)) |
| **Zig** | Top-level declarations "are order-independent and lazily analyzed" ([docs](https://ziglang.org/documentation/master/)) |
| **Rust, Swift, Python** | Any order (Carbon contrasts itself with Rust and Swift; Python *(from memory)*) |

A Python-like language needs any order at the top level: `main` above its helpers is normal. Two ways in one file:

- **Signatures first, then bodies:** the parser lists the top-level definitions; the checker reads every signature, then every body. A function with its return type left out (`square(x: f64) := x^2`) gets its body checked on first use.
- **On demand (Zig):** a call checks its callee first, with an "in progress" mark for cycles. Better for incremental builds later, more machinery now.
- **Recursion with a left-out return type** (`fib` calling itself while its type is worked out) is a cycle; Swift and Rust always require the return type *(from memory)*.

## Testing messages

Every message is a feature with a test (ROADMAP).

| Style | How | Updating |
|---|---|---|
| **Carbon's file tests** ([README](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/testing/file_test/README.md)) | Expected output as `// CHECK:STDERR:` comments next to the line they belong to; every output line must match; a file has errors exactly when named `fail_…`; `// --- name` splits it into several files | `--autoupdate` rewrites them; `git diff` shows changes |
| **Rust's UI tests** ([guide](https://rustc-dev-guide.rust-lang.org/tests/ui.html)) | A `.stderr` snapshot beside the test, plus `//~ ERROR` marks in the source (`//~^` the line above) as a check on it; paths become `$DIR`, gutters `LL` | `--bless`, then read the diff |
| **Clang `-verify`** ([Internals](https://clang.llvm.org/docs/InternalsManual.html)) | `// expected-error {{use of undeclared identifier 'B'}}`, `@+1` for another line, counts, `-re` patterns; substring match | By hand |
| **FileCheck** ([LLVM](https://llvm.org/docs/CommandGuide/FileCheck.html)) | `CHECK:`, `CHECK-NEXT:`, `CHECK-NOT:`, `[[@LINE+1]]` over any text | By hand |

**Carbon checks coverage too:** every message kind is meant to have a test, and `coverage_test` fails labels no test reaches ([diagnostics.md](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/docs/diagnostics.md)). Caracal's one list of message kinds makes the same check easy.

## What this means for Caracal

### Choices with a recommendation

- **The tree: Carbon's flat postorder vector,** fixed child counts and bracketing nodes, no subtree sizes. Pros: one allocation, no recursion, read front to back by the checker. Con: a node's children need a backward walk, only for printing and tests. Cost grows with tokens.
- **Indentation: `INDENT`, `DEDENT` and end-of-line tokens from the lexer,** as Python. Pros: blocks look bracketed, so Carbon's bracket matching works unchanged; tabs caught in one place. Con: three token kinds. Alternative: indent columns read by the parser (Carbon), with checks spread through it.
- **Precedence: one `priority(left, right)` table used by a pushed state,** Carbon's way; it fits a ladder and a partial order alike, so code needn't wait for that decision.
- **Recovery: skip to the end of the line, or past a whole indented block;** an error node and `has_error`; a token consumed on every error path; a forgotten `:` after an `if` line reported and treated as present (Rust's `;`). Top-level definitions start in column 0, so the next is a safe restart (Elm).
- **No cascades: an error type every check accepts silently,** so `velocty = 3` gives one message, not three. Better than stopping at the first error (Python): all typos in one run.
- **Names defined later: signatures first, then bodies;** Zig's on-demand checking waits for incremental builds. Locals stay top to bottom (`:=` first, as decided).
- **Suggestions: Rust's distance and limit, `max(len, 3) / 3`, a case-only match first,** candidates from the scopes in reach, ties broken by where the name is defined, never by hash order (rule 9); the limit in one named place (rule 5).
- **Message tests: Carbon's style,** expected output as comments in the `.car` test next to its line, rewritten by an autoupdate tool, and a test that every message kind has a test. FileCheck is LLVM, so rule 12 allows it, but whether MSYS2's package ships it is unchecked *(from memory)*; a small Python tool in `tools/` does the job.

### Design questions the user must decide

- **The look of an error message.** A typo in `fib.car`, three ways:

  Rust's shape:

  ```
  error: `fibb` isn't defined
   --> fib.car:7:11
    |
  7 |     print(fibb(n))
    |           ^^^^
    |
  help: a function with a similar name exists: `fib`, line 1
  ```

  Elm's shape:

  ```
  -- NAME NOT FOUND ------------------------------------- fib.car:7:11

  I can't find `fibb`:

  7|     print(fibb(n))
               ^^^^
  Did you mean `fib`? It is defined on line 1.
  ```

  Carbon's framed shape:

  ```
       ╭─┤ fib.car:7:11
  ->  7 │     print(fibb(n))
       ·           ━━━━
       ·           ┗━ error: `fibb` isn't defined; `fib` is close
  ```

  Recommendation: Rust's shape with Elm's plain words: familiar from Rust and Python, the line as written, and `file:line:column` first so editors can jump. Whichever wins, also a one-line form (`fib.car:7:11: error: …`) for editors and tests, as Carbon has.
- **The voice:** Elm's "I can't find `fibb`", or impersonal (Rust, Clang, Carbon, Python). Recommendation: impersonal, lowercase, no full stop, in words a beginner reads without a glossary, always with a hint when there is one.
- **A suggestion as a question or a statement:** "did you mean `fib`?" (Python, Elm) or "a function with a similar name exists: `fib`" (Rust, whose guide avoids "did you mean"). Recommendation: the question, shorter and known from Python.
- **Error codes** like `E0425` with `caracal explain` (Rust), or none (Python, Elm, Carbon). Codes give a search term and a home for teaching examples but cost a page each. Recommendation: none for now; link a lesson in `docs/learn/` once those exist.
- **Precedence: one ladder (Python, Zig, Rust) or a partial order (Carbon),** where `a and b or c` needs brackets. Recommendation: the partial order; everyone knows `*` before `+`, few know `and` against `or`, and a forced bracket beats a silent misreading.
- **Chained comparisons, `0 < x < 1`:** Python's meaning, an error (Rust, Zig), or Python's meaning only for chains going one way (`0 < x ≤ 1` fine, `a < b > c` an error). Recommendation: the last; it's how maths writes intervals, and mixed chains are almost always mistakes.
- **Function order:** any order at the top level (recommended, as Python), or define before use (Carbon).
- **A recursive function without `-> T`:** an error asking for it ("`fib` calls itself, so write its return type"), or worked out from the other branch. Recommendation: ask; recursive functions are rarely one-liners.
- **How many errors before stopping:** all, or a limit (Clang's default is 20 *(from memory)*). Recommendation: 20, in `Settings` and settable from the command line.
- **Colour:** on in a terminal, off when piped, `NO_COLOR` respected, as Python 3.13. Recommendation: yes.
