# Error values that prove a message was told

The checker turns a failed part into an error value that every later check accepts in silence, so one mistake gives one message ([PARSER_AND_ERRORS.md](PARSER_AND_ERRORS.md)). Three times a path made the error value without telling a message, and the broken program built ([MISTAKES.md](../MISTAKES.md)). The question: how do other compilers make sure an error value can only exist after a message?

Of the three compilers looked at, only Rust's enforces this with its types. Swift checks once, at the end of each expression. Clang doesn't check at all.

## Rust: a receipt only telling can make

- **The type:** `pub struct ErrorGuaranteed(pub(crate) ());`. Its field is private, so "values of this type cannot be constructed outside of this crate" ([rustc_span](https://doc.rust-lang.org/nightly/nightly-rustc/rustc_span/struct.ErrorGuaranteed.html)).
- **Made by telling:** `emit()` on an error gives one back. Holding one means compilation "is statically guaranteed to fail". The dev guide says not to use it to predict a later error, or to choose which error to tell ([dev guide](https://rustc-dev-guide.rust-lang.org/diagnostics/error-guaranteed.html)).
- **The error type carries it:** `TyKind::Error(I::ErrorGuaranteed)`, "a placeholder for a type which could not be computed. This is propagated to avoid useless error messages" ([TyKind](https://doc.rust-lang.org/nightly/nightly-rustc/rustc_type_ir/ty_kind/enum.TyKind.html)). An error type can't be built without one.
- **Delayed bugs, the one escape hatch:** `delayed_bug(msg)` and `span_delayed_bug(span, msg)` hand back a receipt without printing anything. At the end, `flush_delayed()` checks whether a real error was told. If none was, it prints "no errors encountered even though delayed bugs were created" and turns each delayed bug into a compiler bug. If one was, the delayed bugs are dropped in silence ([rustc_errors](https://doc.rust-lang.org/stable/nightly-rustc/src/rustc_errors/lib.rs.html)).
- **Other unchecked constructors** are deprecated: `unchecked_error_guaranteed()` says "Don't use this outside of `DiagCtxtInner::emit_diagnostic`!" (rustc_span, above).
- **History:** the token was first freely made, so it proved nothing. In 2020 telling became the only way to get one ([#69426](https://github.com/rust-lang/rust/pull/69426)). In 2022 it was renamed `ErrorGuaranteed` ([#93244](https://github.com/rust-lang/rust/pull/93244)), where eddyb noted it proves an error "will be" told, through delayed bugs, not that one was. Later it spread to more places, such as `ast::TyKind::Err` ([#121109](https://github.com/rust-lang/rust/pull/121109)).

## Swift: one check at the end of an expression

- **Free to make:** `ErrorType::get` and `ErrorExpr`'s constructor ask for no message ([Types.h](https://raw.githubusercontent.com/swiftlang/swift/main/include/swift/AST/Types.h), [Expr.h](https://raw.githubusercontent.com/swiftlang/swift/main/include/swift/AST/Expr.h)).
- **The fallback:** when the type checker fails on an expression and no error was told, it tells "failed to produce diagnostic for expression; please submit a bug report" ([DiagnosticsSema.def](https://raw.githubusercontent.com/swiftlang/swift/main/include/swift/AST/DiagnosticsSema.def), `maybeProduceFallbackDiagnostic` in [ConstraintSystem.cpp](https://raw.githubusercontent.com/swiftlang/swift/main/lib/Sema/ConstraintSystem.cpp)).
- **Its weakness:** it asks "was any error told?" (`hadError()`), so an earlier error anywhere hides a missing one. Users do see the message ([SR-14967](https://bugs.swift.org/browse/SR-14967)).

## Clang: a convention only

- `ExprError()` is a free function. `return ExprError(Diag(...))` is the usual style, but only by habit ([Ownership.h](https://raw.githubusercontent.com/llvm/llvm-project/main/clang/include/clang/Sema/Ownership.h)).
- `RecoveryExpr` has "extremely weak invariants" and a `containsErrors()` bit that silences later errors. Nothing ties it to a message ([InternalsManual](https://clang.llvm.org/docs/InternalsManual.html), [Expr.cpp](https://raw.githubusercontent.com/llvm/llvm-project/main/clang/lib/AST/Expr.cpp)).

Not checked: Carbon, Go's `Typ[Invalid]` and Zig's poisoned analysis.

## Caracal's choice

- **A receipt on every error value** (the user approved, Dec 9 2026, after three error values came with no message).
- **Strict, with no escape hatch** (the user's choice, Dec 9 2026): no delayed bugs or IOUs. A receipt is passed along from the message that made it, even across phases. If a place truly can't get one, that one case goes to the user. Kept when the work was re-measured at about 150 places, not 78 (the user's choice, Dec 9 2026, over a single end-of-run check).
- **Unknown is not an error** (Claude's recommendation, taken by the user's "keep going", Dec 9 2026): in a body nothing called, an untyped parameter, a blank's `T` and what is built on them are unknown, not broken, as no mistake was made. They get a mark of their own, silent as an error is but holding no receipt, made only while checking such a body.

## What it suggests for Caracal

- **A receipt type whose constructor is private,** a friend of the collector, so only telling an error makes one. It can be copied freely: it's a proof, not a resource, as Rust's is `Copy`.
- **Every error state requires one:** the error operand, and each "broken" flag that silences later checks. An error passed on from an input passes on that input's receipt.
- **Designated initializers can't be stopped by the type alone:** `{.kind = OperandKind::error}` would still compile. Either the receipt field has no default, so leaving it out fails, or a test refuses the spelling outside the one maker.
- **Delayed bugs as the only escape hatch,** if one is needed, checked at the end of the run, Rust's way. This is a local check made when the compiler is built, better than Swift's "any error yet?".

## Types left unknown after a message (Dec 11 2026)

A type that couldn't be worked out was left as `Type::nothing`, or empty, and a reader fetched the mistake's receipt from beside it: a struct's field written wrong is `nothing`, and reading it takes `brokenSignature.value()`. Two things kept in step by hand; on Dec 11 a `.value()` on an empty one stopped the compiler.

- **Survey:** about 15 places make such a type (fields, tuple parts, parameters, unpacking, a struct holding itself), about 6 read one back from a neighbour, and 2 or 3 empty answers have their reason elsewhere (`writtenReturn`, a copy's `returnType` beside `returnUnknown`). About 40 other uses of `nothing` mean what it says, a call giving no value, and stay.
- **The user's choice, Dec 11 2026: an error type holding its cause, Rust's way** (`TyKind::Error(ErrorGuaranteed)`, above). `Type::error` and `Type::unknown` are made only by `Context::brokenType`, from a cause; the docs check refuses any other spelling, as for error values. `causeOfType` gives the cause back, so a broken field read becomes an error operand at once. Since a receipt is empty, any proves a message was told: the context keeps one from the first error type made. `nothing` means only "gives no value" again; code generation asserts it never meets either.
- **As built** (`unknown-types`): parameters' and fields' types read wrong, a field holding its own struct, and return types, written wrong or with only mistaken returns, are broken types; `brokenReturn` and `returnUnknown` went. Broken locals keep their cause in a map by local, guarded where made, so they stay. An untyped parameter's stand-in stays `nothing`, its cause `unknown()`, which refuses outside the bodies where it may be: converting it would make `Unknown` outside the body checker, for no reader that needs it. Found on the way, both cascades older than the branch: a field holding its struct was asked for at a call, and a base case that was a mistake told the recursion too.
- **Chosen over** a cause kept beside each slot, as `brokenSignature` beside the fields: fewer lines now, but two things kept in step at each slot, and a new field for each new kind of slot, so its cost grows with the design, not with what is used (rule 8).

## Building it: places with no receipt at hand (Dec 10 2026, in progress)

Found while converting the checker (`error-operands`).

**Solved:**

- **Told later, where written:** a struct promising an interface it misfits (told at its `implements` line) and a bare struct's kind misfitting its condition (`s: Sum`, told where the kind is written). The call takes a collector promise for that place (`Context::implementsReceipt`, `writtenConditionReceipt`); the place's check keeps it, or drops it for the receipt it told. Same messages, same order; an unkept promise stops the run as a compiler bug. Chosen over checking the line on demand, which would run body checks inside another's.
- **A parameter name taken:** told once by the defaults' check, its receipt kept per parameter (`FunctionInfo::parameterClashes`); the body reuses it.
- **"Unknown" widened:** also in a body checked where it is written, its types standing for any, as a body nothing called.
- **An operator with blanks a fit can't solve:** can't happen, as `fittingVersions` keeps only a version whose blanks the sides solve; `blanksFit` calls unsolved blanks a misfit, told only by `blanksFine`.
- **A blank a filler hasn't worked out:** `fill[T](n: i64, value: T = (0 -> T))` with `fill(3)` built and printed nothing, and the filler never bound a `T` it did work out. Now it binds each once known, and a default naming one nothing gives is told at the call, `blank-default-unknown` (the user's choice, Dec 10 2026, [functions.md](../design/functions.md)). A `T` no parameter holds takes its first line's receipt.
- **A default reading a field that shares the script's name** (`fieldsOutOfReach`): a scope can't hide a global, so such a field was out of reach, its uses silent. Now told where read, `ambiguous-name` (the user's choice, Dec 10 2026, [structs.md](../design/structs.md)); the filler marks it too, and there a parameter's clash keeps its receipt.
- **A copy too deep met by an interface's fit** (`givenBy`): a method growing its struct at each call, `step(self, x) := Box((self.v, 1)).step(x) + ask(self)`, reaches it. Now a misfit, "its `step` keeps asking for a bigger copy of itself", as a function value's is (`Given::tooDeep`). Reaching it found a silent bug older than this branch: a mistake in a scratch copy made by a call was taken as covered by its own message (`failedWhereWritten` pointed at it), so it and the program's line went untold. A scratch copy's mistake is now never covered; one test program had such a mistake hidden (`fill(b = x, ...)` asking `against` of any `HasArea`).

**Still the throwing `BodyChecker::toldLater`, no test reaching it:**

- **A fit asked of nothing** (`fitOf`): unreachable. A `T` given a function that gives nothing, `f: () -> T`, is nothing held as a value, a type of its own (`BuiltKind::nothing`, Dec 11 2026), and is told as "`greet` gives nothing, so `T` is nothing, which doesn't implement `Adds`"; the bare `nothing` of a call with no value never reaches a fit. A throw, as the compiler's own bug.
- **Now throwing, once silent:** `isValue` on an operand the parser never gives as a value; a function given with a written type giving another (`call`).
