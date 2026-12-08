# The parser

Covers: `src/parse/`, `tests/parse_test.cpp`, `tests/tree_text.h`, `tests/tree_text.cpp`, `tests/front_speed.cpp`, `tests/messages/parse/`

Tokens into a syntax tree, after the lexer (`compiling.md`). The grammar it reads: `docs/design/syntax.md`; the research behind it: `docs/research/PARSER_AND_ERRORS.md` and `docs/research/PRECEDENCE.md`.

## The tree

- **One flat list of 8-byte nodes, children before their parent** (Carbon's postorder, `tree.h`): kind, an error bit, a token. `x := 1 + 2` is `bindingName x`, `integer 1`, `integer 2`, `infixOperator +`, `definition :=`.
- **Shapes, not child counts** (`node_kinds.def`, one list): a node has a fixed number of children (`infixOperator` two) or runs back to a start node (`block` back to `blockStart`, `call` back to `callStart`, whose one child is the callee). `shapeOf` gives each kind's shape, so the tree stores no sizes; `topLevelStatements` and the tests' printer rebuild the nesting from it, throwing on a broken tree.
- **Statements:** `expressionStatement`, `definition` (`x := v`), `typedDefinition` (`x: T = v`), `constDefinition` and `typedConstDefinition` (the same after `const`, which makes no node), `assignment` (`=`, `+=` and the rest, at the operator), `returnValue`, `returnNothing`, `breakStatement`, `continueStatement`, `ifStatement` with its `elifClause`s and `elseClause`, `whileStatement`, `forStatement`, `function`, `unpacking` and `severalChanged`.
- **A name being defined** (a variable, a loop variable, a parameter) is a `bindingName`, never a `name`, so the checker never looks it up. A `_`, in an unpacking or after `for`, is an `ignoredPart`.
- **Structs:** `structStart` at the name, a block of `typedParameter` and `typedDefaultedParameter` nodes, one a field (`parseField`, sharing `parseParameter`), and a `function` node per method, then `structure` at the `:=`. A line that can't be read leaves an `errorStatement` in the block, so the checker knows a field may be missing; lines indented under a field are told once and skipped.
- **Interfaces:** `interfaceStart` at the name, a block of `requirement` nodes, each a function's first line without its `:=` (`parseRequirement`), then `interfaceDefinition`. A struct's `implements A, B` is an `implementsLine` of names. `ThisType` is a leaf, read only in an interface's lines.
- **Functions:** `functionStart` at the name, `parameters` holding `parameter`, `typedParameter`, `defaultedParameter` or `typedDefaultedParameter` nodes (the last two at the `=`, the default's subtree last; one without a default after one with it is `defaults-last`), an optional `returnType`, then the body: one expression, or a `block` (an instruction on the `:=` line, such as `step() := total += 1`, is a block of that one line, so the function gives nothing).

## Files

`parser.h` holds the class; `parse.cpp` the loop over lines, blocks and recovery; `statements.cpp` each kind of line; `expression.cpp` expressions; `precedence.cpp` the operator table; `tree.cpp` `shapeOf` and `topLevelStatements`; `parse.h` the entry point.

## Lines and blocks

- **The loop reads a line at a time.** Its first token picks the kind: a keyword, or a name followed by `:=` (a definition), `:` (a typed one) or `(`, where a look past the matching `)` for `->` or `:=` tells a function from a call. The look costs one more pass over the brackets, once a line.
- **Blocks are the lexer's `blockStart` and `blockEnd` tokens.** A header's block is pushed on a stack of open blocks with what it belongs to; its `blockEnd` adds the `block` node and the node closing its statement. No recursion, so nesting has no depth limit.
- **A short body on its header's line** (`if n < 2: return n`) is read as a block of that one line: `blockStart` and `block` at its first token, then the header's closing node at once, so the checker and lowering see an ordinary block. Another header there is refused (`header-after-colon`), as is a block below it as well (`body-and-block`, its lines then read as an unexpected indent's are). A function's line goes this way when the rest of it holds `=`, `+=` or the like, found by one more pass over that line.
- **An if chain** stays open under its blocks until a line that isn't `elif` or `else` at its level, or right after its `else`; then the `ifStatement` node is added.

## Expressions

- **Dijkstra's shunting yard** (`expression.cpp`): operands go straight into the tree; operators and brackets wait on a stack until the next operator shows which binds first. The output is postorder, as stored.
- **The operator table** (`precedence.cpp`): `order(left, right)` answers left first, right first, ambiguous, or chain, Carbon's partial order. Its rows and exceptions are the user's table in `syntax.md`: `^` top-down, a sign below `^`, `%` apart from `+ - * / //`, nothing after `/` or `//`, `..` and its three open forms once, `by` once and below them (no interval after it), `and` apart from `or`, `not` only before `and` and `or`, nothing tighter after `->`'s type, `->` apart from intervals. `by` is an `infixOperator`; `in` sits with the comparisons.
- **A conversion** (`->`) takes only a name after it, its type, and becomes a `conversion` node of the value and the type.
- **Prefix operators** are checked against the operator before them (`prefixMayFollow`): `a == not b` and `not not a` need brackets.
- **Chains:** a comparison meeting a comparison finishes it and marks itself `chainedComparison`, whose left child is the comparison before it; directions must match (`comparisonsChain`). `!=` and `in` never chain; `in` gets its own message offering both readings.
- **Brackets** are kept as `paren` nodes, for the formatter later; a call's arguments are separated by commas. `[ ]` after an operand is an `indexStart` and an `index` node, its parts by commas: a box's label (`Interval[f64]`) or a tuple's part (`pair[0]`). Each bracket closes with its own kind.
- **Tuples:** a comma in plain brackets counts a part on the bracket's stack entry, and `)` then closes a `tuple` node, not a `paren`. A name and `:=` at a part's start is a `partName` leaf; a `namedPart` entry waits on the stack until the part's `,` or `)`, then makes the `namedPart` node of name and value; with `:` instead, `(low: f64, high: f64)`, a `typedPart` of name and type, which the checker tells apart (docs/design/tuples.md). `()`, `(5,)` and `(low := 5)` are `too-few-parts` (docs/design/functions.md); a comma after a longer tuple's last part stays an error, its question open. **Named arguments:** a name and `=` at an argument's start, inside a call's brackets only, is an `argumentName` leaf; a `namedArgument` entry waits as a `namedPart` does, then makes the `namedArgument` node at the `=`. Which parameter an unnamed argument after a named one meant is the checker's to say. An `=` inside brackets doesn't make a one-line body an instruction (`changesSomething` skips them). `.name` after an operand is a `dotName` node at the name, its child the operand. **Unpacking** starts at a line's name followed by `,`, at a `_` followed by `,` or `:=`, or at a `(` when a comma outside every bracket comes before a `:=` or `=` outside them, or its own `)` comes right before `:=` (one look along that line; brackets round all the names are `names-in-brackets`, with a sure fix, and the line is read without them): an `unpackStart`, the names (`bindingName`), `_` (`ignoredPart`) and brackets of them (`parenStart` to `unpackGroup`), two or more a level, then the value and the `unpacking` node at `:=`. An `=` instead makes a `severalChanged` node, its names turned to `targetName`s once the `=` is seen (they change variables, so a failed line defines none); `+=` after several names is `expected-equal`. A value with a comma outside every bracket (one look along the line) is several values without brackets: after several names a `valuesStart` and the values, each an expression; after one name `tuple-needs-brackets`, with a sure fix adding them, the values then read as a `tuple` from a `parenStart` at the first (docs/design/tuples.md). A failed line leaves an `invalidDefinition` at each name read, so their uses stay silent; `_` in an expression is `underscore-holds-nothing`.

## Mistakes

- **One message a line:** the first problem is reported, what was built of the line dropped, and one `errorStatement` left at its first token. On a definition's line it is an `invalidDefinition` at the name instead, after `const` too, so the checker can keep later uses of the name quiet.
- **A broken line skips its block,** and a broken `if` its `elif` and `else` lines with theirs, so a lost header gives no ghost messages from lines that depended on it.
- **A forgotten `:` at a header's end** is reported (`expected-colon`) and taken as written, so the block below is still read; its fix, `sure`, puts the `:` right after the line's last token, before any comment.
- **No block below a header:** `expected-block` and an empty block marked with the error. **A block below no header:** `unexpected-indent` once, its lines read as if they weren't indented.
- **Its messages:** `expected-expression`, `expected-closing-bracket`, `expected-end-of-line`, `brackets-needed` (both readings shown), `mixed-chain` (the fix with `and`), `expected-colon`, `expected-block`, `header-after-colon`, `body-and-block`, `unexpected-indent`, `misplaced-clause`, `expected-name`, `expected-in`, `expected-equal`, `too-few-parts`, `defaults-last`, `underscore-holds-nothing`, `names-in-brackets`, `tuple-needs-brackets`. An error token from the lexer adds no second message.
- **Not yet:** a comma after the last argument is refused until decided (`docs/DESIGN.md`, "Still open"); lists, `=>` and `@` come with their phases.

## Speed

`build/release/front_speed.exe` lexes, parses and checks a generated file of everyday lines that the checker accepts, 13.6 MB, 3.9 million tokens and 3.4 million nodes, five times each, and prints the best runs. Its numbers are in `docs/BUILDLOG.md` (`docs-review-phase2`); checking: `checker.md`. The cost grows with the tokens, once, plus the look past a function's brackets.

## Tests

`tests/parse_test.cpp` runs the front end through the parser (`Through::parse`), parses calls, brackets and signs nested 100,000 deep and `if` blocks 2,000 deep, and compares the tree printed as nested brackets (`tests/tree_text.h`: `(definition x (+ 1 (* 2 3)))`) and the messages' kinds. Each message has a file in `tests/messages/parse/`; `slice_grammar.car` holds everything the slice reads and must give no message.
