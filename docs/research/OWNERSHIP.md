# Ownership of structs, in detail

Research for phase 4's structs and moves (ROADMAP.md). What is decided: [memory](../design/memory.md), [structs](../design/structs.md), [parameters](../design/parameters.md). Why stored borrows were left out, and Mojo's history: [Swift and Rust](COMPARE_SWIFT_RUST.md), [Mojo](COMPARE_MOJO_CODON.md). Checked Dec 8 2026 against language references, proposals and compiler source; *(unconfirmed)* marks what no official source showed, *(from memory)* what wasn't re-read.

## 1. A function that keeps what it is given

| | Keeps it | At the call | Used again after |
|---|---|---|---|
| Rust | plain `T` (a look is `&T`) | nothing | error E0382, "use of moved value" |
| Swift | `consuming T` | nothing; `consume x` if wanted | copied if copyable, else an error |
| Mojo | `var x: T` | `x^` to hand over | without `^` a copy, or an error if the type can't |
| Hylo | `sink T` | nothing | error, "use `v.copy()`" |
| Nim | `sink T` | nothing; `move(x)` if wanted | silently copied |
| C++ | `T&&` or `T` | `std::move(x)` | allowed, the value is "moved-from" |

Sources: [E0382](https://doc.rust-lang.org/error_codes/E0382.html), [SE-0377][377], [Mojo ownership][mojo-own], [Hylo functions][hylo-fn], [Nim destructors][nim], [C++ Core Guidelines F.18](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rf-consume).

- **Swift marks no call on purpose:** the modifiers "do not affect the caller-side syntax", so a library can add them without breaking anyone. `consume x` "ends the lifetime" of a local and makes a later use an error ([SE-0366][366]).
- **C++'s reason for a mark:** `X&&` "requires an explicit `std::move` at the call site", which "eliminates bugs at the call site" (F.18).
- **The name:** Mojo renamed `owned` to `var` although Lattner had argued against it: `append(var value: T)` "doesn't send a 'consuming' signal" to the caller (resyntaxing proposal, linked in [Mojo](COMPARE_MOJO_CODON.md)).
- **Inferred:** Nim can infer `sink`, "a limited form", off unless `--sinkInference:on`, its algorithm "currently undocumented" ([Nim][nim]). Swift's optimizer does it where it sees the code, but not for public functions or protocol methods, where the convention is part of the contract ([SE-0377][377]).
- **Inside:** a kept value is the function's own, so Swift and Mojo let it change; Nim's "doesn't have to be" kept, so `put(table, key, value)` can drop a key already there.
  - Checked Dec 15 2026: Swift, "Inside of a function or closure body, `consuming` parameters may be mutated" ([SE-0377][377]); Mojo, a `var` argument gives "unique mutable access to that value", and one not handed on "is destroyed at the end of the function" ([ownership][mojo-own]). Nim's page says nothing on changing a `sink` parameter, nor on `sink int`; neither does Mojo's on `var` with an `Int`.
- **In types and protocols** (Dec 15 2026): Swift writes `(consuming Foo) -> Void`; a function value converts, and a protocol's method is met, with any convention for copyable types, but for noncopyable ones "the convention must match exactly" ([SE-0377][377]). Mojo's traits page is silent.
- **Constructors:** Swift's `init`s and setters consume by default, as they "are more likely to use their parameters to construct or update another value" ([SE-0377][377]). Nim treats building an object "as a function call where the function has `sink` parameters". Hylo's tuples ([bindings](https://docs.hylo-lang.org/language-tour/bindings)) and Rust's structs *(from memory)* take theirs over too.

## 2. When a value is freed

- **Rust, end of block:** variables dropped "in reverse order of declaration", a struct's fields in declaration order; assigning first drops what was there ([destructors][rust-drop]).
  - **Problem, too late:** a lock in an `if let` lived through its `else` and deadlocked, until the 2024 edition ([guide](https://doc.rust-lang.org/edition-guide/rust-2024/temporary-if-let-scope.html)).
- **Nim:** "at the scope exit".
- **Swift, both:** a type that can't be copied is cleaned up "at the end of the binding's lexical scope" unless consumed ([SE-0390][390]). Copyable values may go earlier, at the optimizer's choice, which broke working code ([Swift](COMPARE_SWIFT_RUST.md)).
- **Mojo, last use:** "doesn't wait for the end of a code block or even the end of an expression".
  - **Problem, too early:** "an RAII guard, such as a lock, that would otherwise be released too early", and pointers whose origin was erased; "neither produces a compiler error". The fix is a late `_ = guard` ([destruction][mojo-death]).
- **Hylo, last use:** a binding's lifetime "ends after its last use in an operation, or after any consuming operation" ([spec][hylo-spec]).
- **What can be noticed:** freeing plain memory early or late changes only peak memory and where time goes; closing a file or unlocking is seen.

**Custom cleanup:**

- Rust `Drop`, Swift and Hylo `deinit`, Mojo `__deinit__`, Nim `=destroy`. The outer one runs first, then the fields' (Rust, Swift).
- **Cleanup can't report failure:** Swift's `deinit` "may not propagate any uncaught errors", so a file gets a consuming `close()` that can; `discard self` there skips the `deinit`, and is checked on every path, or an error path would close twice ([SE-0390][390]).
- **Must be ended by hand:** Mojo's `not Deinitable else "call 'commit()' or 'rollback()'"` makes forgetting a compile error ([explicit destruction](https://mojolang.org/docs/manual/lifecycle/explicit-destroy/)).

**Types that can't be copied:** a file, a GPU handle: two copies would close it twice. Swift marks the type `~Copyable`; in Rust, Mojo and Hylo a type can't be copied until it asks, and Rust forbids `Copy` with `Drop` *(from memory)*.

## 3. Moves in detail

- **In one branch of an `if`:**
  - *Rust* keeps the value to the block's end in the other branch, so it "tracks whether a type should be dropped or not *at runtime*" with a hidden *drop flag* ([Nomicon](https://doc.rust-lang.org/nomicon/drop-flags.html)), only where it can't be known while compiling ([drop elaboration][rust-elab]).
  - *Swift's uncopyable types* need no flag: the other branch frees it at its own end ([SE-0390][390]).
  - Use after the `if`: an error in both.
- **In a loop:** an error, as the second round would move it again: Swift "'%0' consumed in a loop" ([DiagnosticsSIL.def][swift-diag]). Fine if refilled before the round ends.
- **Out of a field:** Rust tracks each field as a *move path*: after `b = a.0`, `a.1` still works, `a` as a whole doesn't ([move paths](https://rustc-dev-guide.rust-lang.org/borrow-check/moves-and-initialization/move-paths.html)).
  - Not if the struct has its own cleanup: Rust E0509; Swift "cannot partially consume '%0' when it has a deinitializer".
  - Swift also refuses for another module's struct unless `@frozen`, as its fields may change ([SE-0429](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0429-partial-consumption.md)).
  - Mojo: only in a deinitializer, or if the field is refilled before its next use ([destruction][mojo-death]).
- **Out of a list element:** Rust never: only variables, temporaries, fields and `Box` contents can be moved out of ([expressions](https://doc.rust-lang.org/reference/expressions.html#moved-and-copied-types)). One writes `swap_remove(i)` or `mem::take` *(from memory)*. Nim's `move(src[i])` leaves an empty value.
- **Into a variable already holding one:** the old value is freed, after the right side is worked out. Nim turns `x = x` into nothing, and takes `x = select(c, x, y)` through a temporary ([Nim][nim]).
- **Out of a `mut` parameter:** Swift and Hylo allow it if a new value is put back before the function returns ("'buffer' not reinitialized after consume!", [SE-0366][366]; [Hylo][hylo-fn]). Rust forbids it (E0507).
- **Returning a parameter:** a looked-at one can't be: Hylo "`v` cannot escape; return `v.copy()` instead"; Swift "'%0' is borrowed and cannot be consumed". A kept one can.

## 4. By copy or by address

- **Mojo:** the type decides; `Int`, `Float` and `SIMD` "are always passed in machine registers", the rest by reference ([ownership][mojo-own]).
- **Odin:** over 16 bytes by reference, "subject to change", made possible as "all parameters are immutable" ([overview](https://odin-lang.org/docs/overview/)).
- **Carbon:** the compiler chooses; changing the original while the parameter lives makes later use "erroneous" ([values](https://docs.carbon-lang.dev/docs/design/values.html)).
- **Zig tried the compiler's choice with no overlap rule, and gave up.** Passing `s` and `&s`, a change through the second showed in the first for a struct, not for a number; so did one through a global. In 2024 it was judged "fundamentally flawed, due to it causing uncheckable Illegal Behavior"; a core developer reports it removed in the 0.16 cycle ([#5973](https://github.com/ziglang/zig/issues/5973)).
- **The same trap at a result:** Zig wrote `v = V2{ .x = v.y, .y = v.x }` straight into `v`, reading `v.x` after changing it ([#12251](https://github.com/ziglang/zig/issues/12251)); `a = f(a, b)` likewise ([#3696](https://github.com/ziglang/zig/issues/3696)).
- **So:** choosing freely is sound only if nothing can change the original during the call, by *any* path: another argument, a closure's captured variable, a `shared` object, a window, the result's slot.

## 5. The overlap rule (exclusivity)

| | Fields `a.x`, `a.y` | Elements `a[i]`, `a[j]` | Checked running |
|---|---|---|---|
| Rust | apart | always a clash, even `a[0]`, `a[1]` ([Nomicon](https://doc.rust-lang.org/nomicon/borrow-splitting.html)) | only `RefCell`; `get_disjoint_mut([i, j])` checks and returns an error |
| Swift | apart, for stored fields of locals | always a clash; `swapAt(i, j)` | globals, class fields, escaping closures |
| Hylo | apart, by path | *(unconfirmed)* | no *(from memory)* |

- **Swift's run-time checks** are on in release builds since Swift 5; impact "should be small in most cases", worst in "performance critical loops" ([blog][swift-excl]). Two fields of one class object clash there: tracking parts "would be prohibitive" ([SE-0176][176]). Locals no stored closure captures are checked while compiling.
- **Closures count:** `modifyTwice(&count) { $0 += count }` is Swift's own example of a clash ([blog][swift-excl]). Its pass uses a summary of what each non-escaping closure touches ([source][swift-static]).
- **`v.push(v.len())`, `x += x`:** in Swift the change begins only after the other arguments are read ([SE-0176][176]). Rust needed *two-phase borrows* for it, for methods, reborrowed arguments and `+=` ([guide](https://rustc-dev-guide.rust-lang.org/borrow-check/two-phase-borrows.html)).
- **Small values:** Mojo doesn't enforce the rule for trivial register types, "as they're always passed by copy". Rust and Swift copy a small value before the call, so `ball.moveBy(ball.velocity)` is fine in both *(inferred)*.
- **Wording:**
  - Swift: "overlapping accesses to 'x', but modification requires exclusive access; consider copying to a local variable" (for two elements, "consider calling MutableCollection.swapAt(_:_:)") ([DiagnosticsSIL.def][swift-diag]).
  - Rust: "cannot borrow `x` as mutable more than once at a time"; "first mutable borrow occurs here".
  - Mojo: "passing `my_string` mut is invalid since it's also passed as an immutable reference".
  - Hylo's tour: "overlapping `inout` access to `v`; pass `v.copy()` as the second argument instead"; its compiler says only "illegal mutable access" ([source][hylo-own]).

**A mark at the call:**

| | Argument | Method's `self` |
|---|---|---|
| Swift | `swap(&a, &b)`, required | none: `list.append(1)` |
| Hylo | `offset(&v)`, required | required: `&v.offset(…)`, also `&x += 1` |
| C# | `ref x`, `out x` required; `in` optional | none |
| Rust | `&mut x`, required | none: borrowed silently |
| Mojo, C++ | none | none |

- **Reasons given:** Swift's `&` is there "to indicate that it can be modified by the function" ([book](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/functions/#In-Out-Parameters)); Mojo, with no mark for a look either, claims "an easier-to-use programming model" ([ownership][mojo-own]). [C#](https://learn.microsoft.com/en-us/dotnet/csharp/language-reference/keywords/method-parameters) wants `ref` at both ends. No measured experience for or against was found.

## 6. Where the analysis runs

- **Rust:** on MIR, a small control-flow graph, after an older checker on the tree: "*far* less complex", which "helps prevent bugs", and borrows can end at last use. Dataflow finds what is moved, then regions, then errors ([guide](https://rustc-dev-guide.rust-lang.org/borrow-check.html)).
- **Swift:** on SIL. Exclusivity keeps a map from each storage place to its accesses in progress, with field paths ([source][swift-static]). Move checking is a separate pass beside it (`MoveOnlyAddressCheckerUtils.cpp`): the front end emits copies, the pass removes them or reports an error.
- **Hylo,** the nearest to Caracal, no stored references: three passes on its IR. Close each borrow after its last use; check initialized and consumed states, inserting the frees; check exclusivity (`CloseBorrows`, `NormalizeObjectStates`, `Ownership` in [IR/Analysis](https://github.com/hylo-lang/hylo/tree/main/Sources/IR/Analysis)). One function at a time, "as the signature of a function is sufficient to fully capture the effects of a call" ([DI](https://github.com/hylo-lang/hylo/blob/main/Docs/DefiniteInitialization.md)).
- **The smallest sound design without stored references** *(reasoned, no source)*:
  - *Per call:* compare the paths of the arguments, a closure's captures counted as arguments. Cost: arguments².
  - *Per function, backwards:* which variables are used later (liveness): gives the last use, so move or error, and where to free.
  - *Per function, forwards:* which paths are moved, maybe moved or held by a window.
  - On structured code (`if`, loops, `return`, no `goto`) both can walk the tree, loops repeated until nothing changes, or run on a flow graph. With bit sets, time grows with blocks × tracked variables / 64; tracking only big values keeps number code free. On a tree, repeated walks of nested loops can multiply with depth.
  - Untyped functions are checked per copy, since "big" depends on the type.

## 7. In LLVM

- **Fields, not whole structs:** "Avoid creating values of aggregate types … only load and store individual fields"; returning several in registers is fine. Allocas go in the entry block, as SROA and mem2reg look only there ([PerformanceTips](https://llvm.org/docs/Frontend/PerformanceTips.html)). So a struct is an `alloca`, a field a `getelementptr`, a copy `llvm.memcpy`.
- **Attributes** ([LangRef](https://llvm.org/docs/LangRef.html#parameter-attributes)):

| Attribute | Says | Use |
|---|---|---|
| `noalias` | memory *modified* during the call is reached only through this pointer, other threads included; else undefined behaviour | `mut` parameters; also looks, since two looks at one value modify nothing |
| `readonly` | no write through this pointer (another may write) | looks |
| `captures(none)` | the pointer isn't kept | every borrow |
| `dereferenceable(n)` | n bytes may be read early | every borrow of known size |
| `sret(T)` | the result is written here; returns `void` | large results |
| `byval(T)` | a hidden copy is made for the callee | C's calling rules, not ours |

- **Rust does this:** `&T` gets `noalias readonly`, `&mut T` `noalias`, both left off where changes from elsewhere are allowed (`UnsafeCell`) ([abi.rs](https://github.com/rust-lang/rust/blob/main/compiler/rustc_ty_utils/src/abi.rs)). So a missed overlap is a miscompiled program, not just a stale value.
- **`x = f(x)`:** `sret` pointing at `x` while `f` looks at `x` is Zig's trap. A fresh slot, then a move, is always right; writing straight into `x` needs proof that no argument reaches it.
- **Copying without a C library:** `llvm.memcpy` may become a call to `memcpy` ([measured](BACKEND_WINDOWS.md)). Source and target "must either be equal or non-overlapping", so our `memcpy` must accept the same address twice. `llvm.memcpy.inline` never calls out; in C++ the length is a constant ([Clang](https://clang.llvm.org/docs/LanguageExtensions.html#guaranteed-inlined-copy)).
- **A `memcpy` that calls itself:** LLVM turns a copying loop into `memcpy`. The pass skips functions named `memset`, `memcpy`, `strlen` and `wcslen`, **not `memmove`** ([LoopIdiomRecognize](https://github.com/llvm/llvm-project/blob/main/llvm/lib/Transforms/Scalar/LoopIdiomRecognize.cpp)), nor a helper under another name. The attribute `no-builtins` turns it off in any function (`TargetLibraryInfo.h`); `-ffreestanding`, which builds `src/runtime/memory.cpp`, sets it *(from memory)*.
- **Field order:** Swift keeps the written order ([TypeLayout](https://github.com/swiftlang/swift/blob/main/docs/ABI/TypeLayout.rst)), as C must. Rust promises none unless `repr(C)` ([layout](https://doc.rust-lang.org/reference/type-layout.html#the-rust-representation)), Zig none unless `extern` ([docs](https://ziglang.org/documentation/master/#struct)). `(u8, f64, u8)` takes 24 bytes as written, 16 sorted by size.
- **Comparing:** field by field, never `memcmp`: padding holds anything, `0.0 == -0.0`, and `nan != nan`.

## What it leaves Caracal to decide

- **A function that keeps its argument** (decided Dec 8 2026, the first, [parameters](../design/parameters.md)): a word on the parameter, nothing at the call (Swift, Hylo); a word at both (C++, Mojo: the hand-over shows); or worked out from the body (but a changed body breaks callers, and interfaces still need it written).
- **A small value both read and changed by one call** (decided: copied first) (`ball.moveBy(ball.velocity)`): an error, by the rule as written; or the small one copied first (Rust, Swift).
- **Files and GPU handles:** how cleanup is written, and that such a type can't be copied, though it holds no list. `close()` that can fail: optional, or required as Mojo can.
- **When cleanup runs** (decided Dec 11 2026: memory at last use, custom cleanup at the block's end, [memory](../design/memory.md)): block's end (guards work, memory held longer), last use (least memory, guards break), or memory at last use and custom cleanup at the block's end.
- **Naming a big element or field** (`mesh := world.meshes[3]`; decided Dec 11 2026: a look, `mut` to change it, [memory](../design/memory.md)): a window, as a slice is; or an error offering `.copy()`. For a field also a move, if the struct isn't used again whole.
- **A mark at the call** (`move(mut ball)`; decided: none): none, arguments only, or methods too.
- **Changes through closures and `shared`:** a captured variable counts as an argument, or captures can't change anything. For `shared`: a run-time check, or fields read and changed only for an instant, never lent as `mut`.
- **Moving out of a `mut` parameter:** allowed if refilled before the end, or never, with a `swap`.
- **Field order:** as written (files, C and GPU), or sorted (smaller), with a word for the written order.

[377]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0377-parameter-ownership-modifiers.md
[390]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0390-noncopyable-structs-and-enums.md
[366]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0366-move-function.md
[176]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0176-enforce-exclusive-access-to-memory.md
[mojo-own]: https://mojolang.org/docs/manual/values/ownership/
[mojo-death]: https://mojolang.org/docs/manual/lifecycle/death/
[hylo-fn]: https://docs.hylo-lang.org/language-tour/functions-and-methods
[hylo-spec]: https://github.com/hylo-lang/specification/blob/main/spec.md
[hylo-own]: https://github.com/hylo-lang/hylo/blob/main/Sources/IR/Analysis/Module%2BOwnership.swift
[nim]: https://nim-lang.org/docs/destructors.html
[rust-drop]: https://doc.rust-lang.org/reference/destructors.html
[rust-elab]: https://rustc-dev-guide.rust-lang.org/mir/drop-elaboration.html
[swift-diag]: https://github.com/swiftlang/swift/blob/main/include/swift/AST/DiagnosticsSIL.def
[swift-static]: https://github.com/swiftlang/swift/blob/main/lib/SILOptimizer/Mandatory/DiagnoseStaticExclusivity.cpp
[swift-excl]: https://www.swift.org/blog/swift-5-exclusivity/
