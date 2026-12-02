# The checker: four questions other languages answered

Research for phase 2's `checker` step (ROADMAP.md): what the checker must decide that the design doesn't say yet. How it reads the tree, avoids cascades, orders functions and suggests names is already in [PARSER_AND_ERRORS.md](PARSER_AND_ERRORS.md). Checked Dec 2 2026; anything unchecked is marked.

## 1. The same name defined again

Two cases: in the same block (`x := 1` then `x := 2`), and in an inner block while the outer `x` lives.

| Language | Same block | Inner block | Source |
|---|---|---|---|
| **Rust** | Fine: the new `x` hides the old | Fine; the outer `x` returns after the block | [Book 3.1](https://doc.rust-lang.org/book/ch03-01-variables-and-mutability.html) |
| **Zig** | Error | Error: "Identifiers are never allowed to 'hide' other identifiers by using the same name"; sibling blocks may reuse a name | [Docs, Shadowing](https://ziglang.org/documentation/master/), [AstGen.zig](https://github.com/ziglang/zig/blob/master/lib/std/zig/AstGen.zig) |
| **C#** | Error | Error CS0136, "regardless of the textual order"; sibling blocks fine | [CS0136](https://learn.microsoft.com/en-us/dotnet/csharp/misc/cs0136) |
| **Go** | Error | Fine; `vet`'s shadow check exists but is off, "too many false positives" | [Spec](https://go.dev/ref/spec#Declarations_and_scope), [shadow](https://pkg.go.dev/golang.org/x/tools/go/analysis/passes/shadow) |
| **Swift** | Error, "invalid redeclaration" | Fine and common (`if let x`) | [DiagnosticsSema.def](https://github.com/swiftlang/swift/blob/main/include/swift/AST/DiagnosticsSema.def), [SE-0345](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0345-if-let-shorthand.md) |
| **Kotlin** | Error, "conflicting declarations" | A warning, `NAME_SHADOWING` | [FirErrorsDefaultMessages.kt](https://github.com/JetBrains/kotlin/blob/master/compiler/fir/checkers/checkers.common/src/org/jetbrains/kotlin/fir/analysis/diagnostics/FirErrorsDefaultMessages.kt), [test data](https://github.com/JetBrains/kotlin/blob/master/compiler/testData/diagnostics/tests/smartCasts/variableRedeclaration.kt) |
| **Odin** | Error: `x := 20 // ERROR: Redeclaration of 'x' in this scope` | Fine; `-vet-shadowing` warns | [Overview](https://odin-lang.org/docs/overview/), [flags](https://github.com/odin-lang/Odin/wiki/Compiler-Flags) |
| **Nim** | Error | Fine | [Manual, Block scope](https://nim-lang.org/docs/manual.html) |
| **Mojo** | Unchecked | Fine | [Variables](https://mojolang.org/docs/manual/variables.md) |

- **Zig's reason:** "when you read Zig code you can always rely on an identifier to consistently mean the same thing."
- **Go's lesson:** inner-block hiding causes the bug `vet` hunts (`n, err := f.Read(buf)` in a loop leaves the outer `err` unset), but a check added later fires too often on code written with hiding allowed.
- **Only Rust allows the same block.** Every other language here makes it an error.

## 2. A condition that isn't true or false

`if count:` with a whole number.

| Language | Allowed | Source |
|---|---|---|
| **Python** | Yes: 0, empty and `None` are false *(from memory)* | |
| **Rust, Go, C#, Nim, Kotlin** | No: a condition must be a boolean | [Rust](https://doc.rust-lang.org/reference/expressions/if-expr.html), [Go](https://go.dev/ref/spec#If_statements), [C#](https://learn.microsoft.com/en-us/dotnet/csharp/language-reference/statements/selection-statements), [Nim](https://nim-lang.org/docs/manual.html) |
| **Swift** | No: "type 'Int' cannot be used as a boolean; test for '!= 0' instead"; Swift 3 removed its `Boolean` protocol (SE-0109) | [The Basics](https://github.com/swiftlang/swift-book/blob/main/TSPL.docc/LanguageGuide/TheBasics.md), [SE-0109](https://forums.swift.org/t/accepted-se-0109-remove-the-boolean-protoco/3380) |
| **Julia** | No: `TypeError: non-boolean (Int64) used in boolean context`, also for `&&` and `\|\|` | [Control flow](https://docs.julialang.org/en/v1/manual/control-flow/) |
| **Mojo** | Per type: `Boolable` types work; the docs warn implicit conversion "can have unintuitive consequences" | [ImplicitlyBoolable](https://docs.modular.com/mojo/stdlib/builtin/bool/ImplicitlyBoolable) |
| **Zig** | No *(from memory)* | |

Julia, the closest to Caracal's audience, refuses it; Swift's message shows the fix.

## 3. A script's variables inside its functions

```
g := 9.81
fall(t: f64) := 0.5 * g * t^2
```

| Language | Rule | Source |
|---|---|---|
| **Python** | Functions read the module's names; changing one needs `global`. Calling `fall` before `g`'s line runs is a `NameError` at run time | [Execution model](https://docs.python.org/3/reference/executionmodel.html) |
| **Swift** (`main.swift`) | Top-level variables are globals, yet set in order like locals: `print(a); let a = 10` compiles and prints 0, and for a class "results in a segmentation fault"; the authors want to "plug this hole", maybe by making them locals of a hidden `main` | [SE-0343](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0343-top-level-concurrency.md) |
| **Julia** | Globals work but are slow: an untyped global "might change at any point, possibly leading to a change of its type"; "Variables should be local, or passed as arguments to functions" | [Performance tips](https://docs.julialang.org/en/v1/manual/performance-tips/) |
| **Go** | Package variables are set in dependency order, traced through function bodies | [Spec](https://go.dev/ref/spec#Package_initialization) |
| **Zig** | A top-level variable's starting value is worked out at compile time, so nothing is ever read unset | [Docs](https://ziglang.org/documentation/master/) |
| **Nim** | A module's names are valid from their line to the module's end | [Manual](https://nim-lang.org/docs/manual.html) |

- **The hole:** a function may run before the script's line that sets the variable. Python catches it at run time, Swift doesn't catch it at all, Zig and Go rule it out at compile time.
- **Speed:** a variable any function may change is hard to keep in a register (Julia's tip).

## 4. Return types worked out for longer bodies

| Language | One-line body | Block body | Source |
|---|---|---|---|
| **Kotlin** | Worked out (not when recursive) | Must be written, unless nothing is returned: "Their control flow can be complex, which makes the return type unclear to the reader and sometimes even to the compiler" | [Functions](https://kotlinlang.org/docs/functions.html) |
| **Rust** | Written | Written: "Requiring type annotations in function definitions means the compiler almost never needs you to use them elsewhere" | [Book 3.3](https://doc.rust-lang.org/book/ch03-03-how-functions-work.html) |
| **Swift** | Written; `return` may go (SE-0255) | Written | [SE-0255](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0255-omit-return.md) |
| **Zig** | Written | Written (the grammar) | [grammar.peg](https://github.com/ziglang/zig-spec/blob/master/grammar/grammar.peg) |
| **C++** `auto` | Worked out | Worked out: every `return` must give the same type; recursion works after the first `return` | [cppreference](https://en.cppreference.com/w/cpp/language/function.html) |
| **Nim** `auto`, **Julia** | Worked out | Worked out ([Nim manual](https://nim-lang.org/docs/manual.html); Julia *(from memory)*) | |

**"Not every path returns":** Swift says "missing return in global function expected to return 'Int'" and asks "did you mean to return the last expression?" ([DiagnosticsSIL.def](https://github.com/swiftlang/swift/blob/main/include/swift/AST/DiagnosticsSIL.def)); Zig "function with non-void return type 'i64' implicitly returns" ([Sema.zig](https://github.com/ziglang/zig/blob/master/src/Sema.zig)); Kotlin "Missing return statement".

## Name suggestions elsewhere

Swift suggests ("cannot find 'x' in scope; did you mean 'y'?"), keeps quiet when two candidates are equally close, and has `-disable-typo-correction` ([typo_correction.swift](https://github.com/swiftlang/swift/blob/main/test/Sema/typo_correction.swift)). Go suggests only a field differing in capitals ([errsupport.go](https://github.com/golang/go/blob/master/src/cmd/compile/internal/types2/errsupport.go)); Zig and Kotlin's compiler don't.

## What this means for Caracal

The design questions, each for the user: hiding a name in an inner block; conditions that aren't booleans; a script's variables inside functions; block bodies without `-> T`. Recommendations go with each question when it's asked.
