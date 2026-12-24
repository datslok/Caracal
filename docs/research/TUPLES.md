# Tuples: building them

Research for phase 3's step "Tuples, unpacking and `_`" (ROADMAP.md). What a tuple is was decided earlier ([tuples](../design/tuples.md), [functions](../design/functions.md), [names](../design/names.md); first research in [NUMBER_RULES.md](NUMBER_RULES.md) §8). This file covers what's left: reading one part, printing, comparing, reassigning by unpacking, nesting, wrong counts, a limit on nested copies, and LLVM. Checked Dec 5 2026 against official docs, compiler source and test files; *(unconfirmed)* marks what no official source showed, *(from memory)* what wasn't re-read.

## 1. One part by position

- **Rust `t.0`:** the index is a plain decimal literal, "no leading zeros, underscores, or suffix"; a field name, not a value ([tuple expressions](https://doc.rust-lang.org/reference/expressions/tuple-expr.html)). Out of range is a compile error, "no field `2` on type `({integer}, {integer})`" ([E0609](https://doc.rust-lang.org/error_codes/E0609.html), [test](https://fuchsia.googlesource.com/third_party/rust/+/359bfa901b9d8eddbed7b88b6716dbb77b7bfb95/tests/ui/tuple/tuple-index-out-of-bounds.rs)).
  - **Pitfall:** `t.0.1` was read as `t`, `.`, the decimal `0.1`; one wrote `(t.0).1` ([discussion](https://internals.rust-lang.org/t/should-we-make-nested-tuple-0-0-legal-syntax/10804)). Fixed in Rust 1.46 by splitting the decimal token when a field name is expected ([PR #71322](https://github.com/rust-lang/rust/pull/71322)); `tuple. 0.0` and `tuple./*c*/0.0` are still accepted ([test](https://rust.googlesource.com/rust/+/2d3dfece0346f805c6d4fa86c2e8a20ca3eef6ca/tests/ui/tuple/index-float.rs)). GCC's Rust front end needed the same fix ([commit](https://gcc.gnu.org/pipermail/gcc-cvs/2024-January/397347.html)).
- **Swift `t.0`,** counting from zero; named parts also by name. The book calls tuples "not suited to the creation of complex data structures" ([The Basics](https://raw.githubusercontent.com/swiftlang/swift-book/main/TSPL.docc/LanguageGuide/TheBasics.md)); `t.0 = t.1` assigns a part ([Expressions](https://raw.githubusercontent.com/swiftlang/swift-book/main/TSPL.docc/ReferenceManual/Expressions.md)). The out-of-range wording *(unconfirmed)*.
- **Python `t[0]`,** any value at run time, negative and slices too; out of range raises `IndexError: tuple index out of range` ([tupleobject.c](https://raw.githubusercontent.com/python/cpython/main/Objects/tupleobject.c)).
- **Julia `x[2]`,** from 1, any value at run time; named ones also `x.a` ([functions](https://docs.julialang.org/en/v1/manual/functions/), [namedtuple.jl](https://raw.githubusercontent.com/JuliaLang/julia/master/base/namedtuple.jl)). Out of range: `BoundsError: attempt to access Tuple{...} at index [0]` ([a user's report](https://discourse.julialang.org/t/attempt-to-access-tuple-float64-bool-at-index-0/74386)).
- **Nim `t[i]`,** "i must be a constant integer" ([tutorial](https://nim-lang.org/docs/tut1.html)); out of range is a compile error, "invalid index 4 in subscript for tuple of length 2" ([test](https://raw.githubusercontent.com/nim-lang/Nim/devel/tests/errmsgs/ttupleindexoutofbounds.nim)).
- **Zig `t[0]`** if the index is known while compiling, or `t.@"0"`; tuples have `.len`, `++` and `inline for` ([docs, Tuples](https://ziglang.org/documentation/master/)).
- **C++ `std::get<I>(t)`,** `I` constant; out of range "the program is ill-formed"; `std::get<T>` picks by type if it occurs once ([cppreference](https://en.cppreference.com/w/cpp/utility/tuple/get)).
- **Mojo `t[0]`,** a compile-time parameter; no part names ([Tuple](https://mojolang.org/docs/stdlib/builtin/tuple/Tuple)).
- **Carbon `t.0` and `t.(expr)`,** expr a constant "in the same way that struct member access requires a constant name". It kept `[]` for lists, where all items share a type; its lexer reads `.` then a digit as `.` and a whole number, so `t.0.1` is two steps, and rejected Rust's and Swift's token splitting as surprising; negative indexes rejected as confusing ([proposal 3646](https://docs.carbon-lang.dev/proposals/p003646-tuples-and-tuple-indexing.html)).
- **Split:** a constant index in Rust, Swift, Nim, Zig, C++, Mojo, Carbon; a run-time one only in Python and Julia, both dynamic.

## 2. Printing

- **Python:** "on output tuples are always enclosed in parentheses, so that nested tuples are interpreted correctly"; `('hello',)`, `()` ([tutorial](https://docs.python.org/3/tutorial/datastructures.html)); a namedtuple prints `Point(x=11, y=22)` ([collections](https://docs.python.org/3/library/collections.html)).
- **Julia:** `(a = 2, b = 3)`; one field gets a trailing comma, the empty one `NamedTuple()` ([functions](https://docs.julialang.org/en/v1/manual/functions/), [namedtuple.jl](https://raw.githubusercontent.com/JuliaLang/julia/master/base/namedtuple.jl)).
- **Nim:** `(23, 45)`, `(a: 23, b: 45)`, `()` ([dollars](https://nim-lang.org/docs/dollars.html)).
- **Rust:** only `Debug`, up to 12 parts ([tuple](https://doc.rust-lang.org/std/primitive.tuple.html)); `{:?}` gives `(1, 2.5)` *(from memory)*.
- **Swift:** `(1, 2.5)` and `(x: 1, y: 2)` *(from memory)*.
- **C++23 `std::format`:** `(1, 2.5, c)`, nested `(1, (2, 3))` ([tuple_formatter](https://en.cppreference.com/w/cpp/utility/format/tuple_formatter)).
- **Mojo:** `(1,)`; its debug form shows the type, `Tuple[Int, String](Int(0), 'hello')` ([Tuple](https://mojolang.org/docs/stdlib/builtin/tuple/Tuple)). **Zig:** `{ 1, 2.5 }` *(unconfirmed)*.

## 3. Equality and order

- **Python:** lexicographic, a shorter start is smaller, `(1, 2) < (1, 2, -1)`; `(1, 2, 3) == (1.0, 2.0, 3.0)` is True ([tutorial](https://docs.python.org/3/tutorial/datastructures.html), [expressions](https://docs.python.org/3/reference/expressions.html)). A namedtuple compares as a plain tuple, ignoring names *(inferred, not stated)*.
- **Rust:** `==`, `<`, `Hash` up to 12 parts, "compared sequentially until the first non-equal set is found" ([tuple](https://doc.rust-lang.org/std/primitive.tuple.html)).
- **Swift:** "compared from left to right, one value at a time", up to 6 parts; `("blue", false) < ("purple", true)` is an error as `Bool` has no `<` ([Basic Operators](https://raw.githubusercontent.com/swiftlang/swift-book/main/TSPL.docc/LanguageGuide/BasicOperators.md)).
- **Julia:** `isless` lexicographic, `==` needs equal length ([tuple.jl](https://raw.githubusercontent.com/JuliaLang/julia/master/base/tuple.jl)). **Named tuples compare names too:** `==` only between the same names, else `false`; `isless` only for the same names ([namedtuple.jl](https://raw.githubusercontent.com/JuliaLang/julia/master/base/namedtuple.jl)).
- **Other names, checked Dec 24 2026 through a web search's summaries:** Julia's `values(nt)` is `Tuple(nt)`, the names gone ([namedtuple.jl](https://github.com/JuliaLang/julia/blob/9eade6195eb1890afb3fc071a25718981e4185fa/base/namedtuple.jl)); Swift's `==` ignores labels ([forum](https://forums.swift.org/t/tuples-conform-to-equatable/32559)); C#'s too ([docs](https://learn.microsoft.com/en-us/dotnet/csharp/tuples)), with a warning, CS8383, where the names differ ([JetBrains](https://www.jetbrains.com.cn/en-us/help/inspectopedia/CSharpWarnings__CS8383.html)).
- **Nim:** `==` and `<` "lifted from the components", lexicographic ([system](https://nim-lang.org/docs/system.html)); different names are different types ([manual](https://nim-lang.org/docs/manual.html)).
- **C++:** `==` part by part, `<` lexicographic, `<=>` since C++20; different sizes ill-formed ([operator_cmp](https://en.cppreference.com/w/cpp/utility/tuple/operator_cmp)). **Mojo:** all six between tuples of one type ([Tuple](https://mojolang.org/docs/stdlib/builtin/tuple/Tuple)).

## 4. Reassigning by unpacking, swap

- **Python:** the right side first, then targets left to right; `a, b = b, a` swaps. Trap: `i, x[i] = 1, 2` sets `x[1]`, printing `[0, 2]` ([evaluation order](https://docs.python.org/3/reference/expressions.html), [assignment](https://docs.python.org/3/reference/simple_stmts.html)).
- **Go:** two phases: first the left's index operands and the right's values, then assignments left to right; so `i, x[i] = 1, 2` sets `x[0]`; `a, b = b, a  // exchange a and b` ([spec](https://go.dev/ref/spec#Assignment_statements)).
- **Rust 1.59:** tuple, slice and struct patterns on an assignment's left; not with `+=` ([release](https://blog.rust-lang.org/2022/02/24/Rust-1.59.0/)). RFC 2909: `(a, b) = (3, 4)` is `{ let (_a, _b) = (3, 4); a = _a; b = _b; }`, right side first, then left to right ([RFC](https://rust-lang.github.io/rfcs/2909-destructuring-assignment.html)).
- **Swift:** `(a, _, (b, c)) = ("test", 9.45, (12, 3))`, same count, nesting allowed; order unstated ([Expressions](https://raw.githubusercontent.com/swiftlang/swift-book/main/TSPL.docc/ReferenceManual/Expressions.md)); swapping *(from memory)*.
- **Julia:** `y, x = x, y` swaps, "assigning to each variable in turn" ([functions](https://docs.julialang.org/en/v1/manual/functions/)).
- **Slices trading places** (Dec 19 2026): Python's `u[0:2], u[2:4] = u[2:4], u[0:2]` on a list gives `[3, 4, 1, 2, 5, 6]` (run), each slice read being a new list. Rust's `left.swap_with_slice(&mut right[..2])` after `split_at_mut` gives the same in place (run). Julia's slice on the right "creates a copy of that data" ([performance tips](https://docs.julialang.org/en/v1/manual/performance-tips/)). numpy's slices are views, so the same line gives `[3, 4, 3, 4, 5, 6]` *(from memory)*.
- **Nim:** unpacking for `var`, `let`, `const`, a temporary tuple then single assignments, with no temporary for a literal right side ([manual](https://nim-lang.org/docs/manual.html)); whether `(a, b) = (b, a)` swaps *(unconfirmed)*; `swap(a, b)` *(from memory)*.
- **Odin:** `y, x = "bye", 5`, order unstated ([overview](https://odin-lang.org/docs/overview/)). **C++:** structured bindings only define; `std::tie(a, b) = std::tuple(b, a)` or `std::swap` *(from memory)*.

## 5. Nesting, one part, no parts

- **Nested unpacking:** Swift (above); Rust, patterns nest ([patterns](https://doc.rust-lang.org/reference/patterns.html)); Julia `X[1], (a, b) = (1, (2, 3))` ([functions](https://docs.julialang.org/en/v1/manual/functions/)); Nim `let (x, (_, y), _, z) = …` ([manual](https://nim-lang.org/docs/manual.html)); Python *(from memory)*. C++ not: a flat list of names ([structured binding](https://en.cppreference.com/w/cpp/language/structured_binding)).
- **One part:** Python `(x,)`, "not sufficient to enclose a single value in parentheses" ([tutorial](https://docs.python.org/3/tutorial/datastructures.html)); Rust `(x,)` ([tuple expressions](https://doc.rust-lang.org/reference/expressions/tuple-expr.html)); Julia `(1,)`; Nim `(int,)`. **Swift has none:** `(Int)` is just `Int`; tuple types have "two or more types, except for Void" ([Types](https://raw.githubusercontent.com/swiftlang/swift-book/main/TSPL.docc/ReferenceManual/Types.md)).
- **No parts:** Rust's `()` is the unit type; Swift's `Void` is "the empty tuple type, ()"; Julia, Python and Nim have `()` (sources above).

## 6. The wrong count

- **Rust, compiling:** E0308, "expected a tuple with 3 elements, found one with 2 elements", with both types in a note ([book](https://doc.rust-lang.org/book/ch19-01-all-the-places-for-patterns.html)). `..` matches zero or more, once, anywhere; `_` exactly one ([patterns](https://doc.rust-lang.org/reference/patterns.html)).
- **Swift, compiling:** "tuple pattern has the wrong length for tuple type %0"; "%0 is not convertible to %1, tuples have a different number of elements"; "tuple pattern element label %0 must be %1" ([DiagnosticsSema.def](https://raw.githubusercontent.com/swiftlang/swift/main/include/swift/AST/DiagnosticsSema.def)); the second is also shown, misleadingly, for plain type mismatches ([SR-12869](https://bugs.swift.org/browse/SR-12869)).
- **Python, running:** "not enough values to unpack (expected %d, got %d)", "too many values to unpack (expected %d)" ([ceval.c](https://raw.githubusercontent.com/python/cpython/main/Python/ceval.c)); `first, *middle, last = range(5)` ([assignment](https://docs.python.org/3/reference/simple_stmts.html)).
- **Julia:** extra parts silently ignored, too few a run-time `BoundsError`; `a, b... = "hello"`, in the middle since 1.9 ([functions](https://docs.julialang.org/en/v1/manual/functions/)).
- **C++:** a mismatch is ill-formed; C++26 adds `auto [d, ...e] = C();` ([structured binding](https://en.cppreference.com/w/cpp/language/structured_binding)).

## 7. A limit on nested copies

With tuples a type can nest, so `f(x) := f((x, x))` would ask for a copy of `f` per ever-bigger type, without end ([UNTYPED_PARAMETERS.md](UNTYPED_PARAMETERS.md)).

- **GCC:** `-ftemplate-depth` default 900, "as the compiler can run out of stack space before hitting 1024"; the standard's minimum is 1024 since C++11 ([dialect options](https://gcc.gnu.org/onlinedocs/gcc/C_002b_002b-Dialect-Options.html)). Its message *(from memory)*: "template instantiation depth exceeds maximum of 900 (use -ftemplate-depth= to increase the maximum)".
- **Clang:** 1024, "recursive template instantiation exceeded maximum depth of 1024" ([test](https://llvm.googlesource.com/llvm-project/clang/+/refs/heads/main/test/SemaTemplate/instantiation-depth-default.cpp)); shows 10 notes by default, `-ftemplate-backtrace-limit` ([manual](https://clang.llvm.org/docs/UsersManual.html)).
- **Rust:** `recursion_limit` 128, `type_length_limit` for type substitutions ([limits](https://doc.rust-lang.org/reference/attributes/limits.html)); "reached the recursion limit while instantiating `test::<Cons<Cons<…>>>`", at the recursive call, the long type written to a `.long-type.txt` file ([test output](https://android.googlesource.com/toolchain/rustc/+/HEAD/tests/ui/recursion/recursion.stderr), [another](https://rust.googlesource.com/rust/+/HEAD/tests/ui/codegen/normalization-overflow/recursion-issue-139659.rs)). That `recursion_limit` counts this depth *(from memory)*.
- **Swift:** no copy per type by default: the caller passes type data at run time, built recursively for tuples ([generics: intro](https://sources.debian.org/src/swiftlang/6.0.3-2/swift/docs/Generics/chapters/introduction.tex), [runtime](https://sources.debian.org/src/swiftlang/6.0.3-2/swift/docs/Generics/chapters/runtime-representation.tex)); so `f((x, x))` runs without a limit *(from memory)*.
- **Julia:** inference "prohibit[s] recursion which increases either depth or length", widening the types instead of failing ([JuliaHub](https://juliahub.com/blog/inference-convergence-algorithm-in-julia-revisited), [typelimits.jl](https://sources.debian.org/src/julia/1.5.3%2Bdfsg-3/base/compiler/typelimits.jl)); the code then runs by dispatch at run time *(from memory)*.
- **Zig:** `@setEvalBranchQuota`, default 1000, "evaluation exceeded 1000 backwards branches" ([docs](https://ziglang.org/documentation/master/)); whether it catches nested instantiation *(unconfirmed)*.
- **For Caracal:** a copy per type with no run-time fallback, like C++ and Rust, so a limit with an error, a setting.

## 8. In LLVM

- A tuple is a literal struct, "uniqued structurally": `{ i32, i32, i32 }` ([LangRef](https://llvm.org/docs/LangRef.html#structure-type)); parts by constant index with `insertvalue`, `extractvalue` *(from memory)*.
- **Performance tips:** "Avoid creating values of aggregate type … only load and store individual fields"; fine for returning several values in registers, global initializers, intrinsics' results ([PerformanceTips](https://llvm.org/docs/Frontend/PerformanceTips.html)). So a tuple lives in a stack slot, each part reached on its own; a struct value only at a return.
