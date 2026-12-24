# A blank in a function's type: `f: () -> T`, `f: T -> T`

Research before building a `T` inside a function's type ([function values](../design/function-values.md), [functions](../design/functions.md)): `apply[T](f: T -> T, x: T) := f(x)`, `timeIt[T](f: () -> T) -> T`, and with lists `map[T, U](xs: List[T], f: T -> U)`. Two questions: what a `T` stands for when the function given gives nothing, and how `T` is worked out when an unnamed function comes before the argument that says what `T` is, `apply(x => x * 2, 3)`. Checked Dec 11 2026; *(from memory)* marks what no source re-read confirmed.

Today every `T` inside a function's type is "a blank in a function's type isn't built yet". Caracal has no value for "nothing": `()` is an error and a function that gives nothing simply returns none ([tuples](../design/tuples.md)); a function's type can't yet say "gives nothing", as `f64 -> f64` always ends in a type.

## 1. A `T` given a function that gives nothing

| Language | `run<T>(f: () -> T) -> T` given a function giving nothing |
|---|---|
| Rust | `T` is `()`, the unit type, an ordinary value of size zero *(from memory)*; when nothing at all says what a blank is, `()` is the usual fallback ([forum][rs-unit]) |
| Swift | `T` is `Void`, the empty tuple; a closure with no `return` gives `Void`, since Swift 5.7 also for longer closures ([pitch][sw-multi]); older versions failed to infer it ([SR-12488][sw-12488]) |
| Kotlin | `T` is `Unit`, an ordinary object *(from memory)* |
| C++ | a template's `T` deduced as `void` works only until the body holds one: `auto r = f(); return r;` is an error, so libraries write a second version for `void`, as `std::promise<void>`. The "Regular Void" proposal calls this "special casing in generic code" and wanted `void` to be an ordinary type ([P0146][cpp-void]); not adopted *(from memory)* |
| Julia, Python | a function giving nothing gives the value `nothing` / `None`, so the question doesn't arise |

- **Every language with a value for nothing lets `T` be it,** and a generic body that only holds, passes and returns its `T` works unchanged. C++, whose `void` isn't a value, is the one with the known pain.
- **An interface still refuses it:** `[T: Adds]` given `()` or `Void` fails, as neither adds *(from memory)*. So a body checked where it is written stays right: a bare `T` can only be held, passed and returned, all of which work for "nothing", and anything more is asked through an interface that "nothing" doesn't fit.
- **The cost:** "nothing" held in a variable takes no room and no instruction; LLVM's empty struct `{}` has size zero *(from memory)*.

## 2. An unnamed function before what settles `T`

| Language | `apply(x => x * 2, 3)`, the function first |
|---|---|
| Rust | checks every argument but closures, then the closures: `for check_closures in [false, true]` in `check_argument_types`, commented "so that we have more information about the types of arguments when we type-check the functions" ([rustc source][rs-checks]) |
| TypeScript | defers "context-sensitive" arguments, functions with untyped parameters, to a later pass ([issue 25092][ts-25092]); between such functions inference still runs left to right, so swapping two of them can break it ([issue 15680][ts-15680]) |
| Kotlin | lambdas are "postponed arguments", analysed after the others settle what they can *(from memory)*; builder inference goes further, reading the lambda's body ([docs][kt-builder]) |
| C# | type inference in two phases, lambdas' inputs fixed in the second ([spec index][cs-spec]; the phases' text *from memory*) |
| Swift | one constraint solver over the whole call, order free *(from memory)* |
| C++ | a lambda never deduces `T` of a `std::function<T(T)>` parameter at all; templates take the callable as its own type *(from memory)* |

- **Every language studied but C++ lets the unnamed function come first,** most by checking unnamed functions after the other arguments. The cost grows with the call's arguments, one more pass over them.
- **Where it can't work:** two unnamed functions each needing the other's `T`, `compose(x => f(x), y => g(y))` with nothing else saying what the types are; TypeScript fails here too ([issue 15680][ts-15680]).

## 3. How a function's type says it gives nothing

Checked Dec 15 2026 through a fetching agent. For a callback such as `addMesh(world, mesh)`, whose result nobody uses.

| Language | A function taking a whole number and giving nothing | May the result be left out of the type? |
|---|---|---|
| Kotlin | `(Int) -> Unit` | no: "The `Unit` return type cannot be omitted", though a declaration may leave it out ([lambdas](https://kotlinlang.org/docs/lambdas.html)) |
| Python | `Callable[[int], None]` | no: "exactly two values: the argument list and the return type" ([typing](https://docs.python.org/3/library/typing.html)) |
| Mojo | `def(Int) -> None` | not said for types; a declaration may "either omit the return type or declare `None`" ([functions](https://mojolang.org/docs/manual/functions), [closures](https://mojolang.org/docs/manual/functions/closures/)) |
| Rust | `fn(i32)`, the same as `fn(i32) -> ()` *(meaning from memory)* | yes, the grammar's return type is optional ([reference](https://doc.rust-lang.org/reference/types/function-pointer.html)) |
| Swift | `(Int) -> Void`, where `Void` is `()` *(from memory)* | no *(from memory)* |
| F#, Haskell | `int -> unit`, `Int -> ()` *(from memory)* | no *(from memory)* |
| Go, Nim, Odin | `func(int)`, `proc (x: int)`, `proc(x: int)` *(from memory)* | yes *(from memory)* |
| Zig | `fn (i32) void` *(from memory)* | no *(from memory)* |

- **Leaving it out goes with a word in front,** `fn`, `func`, `proc`, which says "a function" by itself. Where only the arrow says it, as in Kotlin, Swift, F# and Haskell, the result is always written. Caracal has only the arrow: `f: Mesh` is already a mesh.
- **Two spellings are in use:** a word (`Unit`, `None`, `Void`, `unit`, `void`) or empty brackets `()`.

## 4. A function giving a value where nothing is asked

`callOnAll(xs, square)` with `f: f64 -> nothing`: may `square` be given, its answer dropped? Checked Dec 15 2026 through a fetching agent; some pages were read only as its summary.

| Language | A named function | An unnamed one whose body is a value |
|---|---|---|
| TypeScript | yes, so that `src.forEach((el) => dst.push(el))` works though `push` gives a number ([functions](https://www.typescriptlang.org/docs/handbook/2/functions.html)) | yes |
| Kotlin | yes since 1.4: "you can use callable references to functions returning any type in `Unit`-returning functions" ([1.4](https://kotlinlang.org/docs/whatsnew14.html)) | yes, its value is dropped *(from memory)* |
| C++ | yes, `std::function<void(int)>` drops it; `INVOKE<R>` with `R` `void` is a `static_cast<void>` ([functional](https://en.cppreference.com/w/cpp/utility/functional)) | yes |
| Scala | any value is dropped where `Unit` is expected ([2.13](https://www.scala-lang.org/files/archive/spec/2.13/06-expressions.html)) | yes |
| Go | no, the two types must be identical ([spec](https://go.dev/ref/spec)) | no |
| Python | no by the checkers' rule that results are covariant ([callables](https://typing.python.org/en/latest/spec/callables.html)), as read from it; nothing stops it when run | no |
| Rust | no *(from memory)* | no, but `\|x\| { f(x); }` drops it *(from memory)* |
| Swift | no *(from memory)* | a body of one call may *(from memory)* |

- **Caracal drops a call's answer already:** `square(3)` is a line of its own with no message, while `2 * 3` is an error, "this line works out a value and does nothing with it".

## 5. A method giving an answer where an interface's line gives nothing

`Drawable` asks for `draw(self)`; may a struct whose `draw` gives a number fit? Checked Dec 15 2026 through a fetching agent.

| Language | Fits? |
|---|---|
| Java | no: a class can't implement both an `int` method and one where "`Colorable` requires the same method to return no value" ([JLS 8](https://docs.oracle.com/javase/specs/jls/se21/html/jls-8.html)) |
| Go | no: "are the function's names and signatures exactly those of the interface?", a rule chosen as "very easy to state" ([FAQ](https://go.dev/doc/faq)) |
| Kotlin | no, as the result must be a subtype of the one overridden ([spec](https://kotlinlang.org/spec/inheritance.html)), *inferred for `Unit`* |
| C++ | an override no, its result "must either be the same or be covariant" ([virtual](https://en.cppreference.com/w/cpp/language/virtual)); a concept's `x.draw();` yes, it only asks that the call is valid ([requires](https://en.cppreference.com/w/cpp/language/requires)) |
| Swift, Rust | no *(from memory)* |
| TypeScript | yes, as for functions *(from memory)* |

- **Kotlin and C++ drop a callback's answer but refuse an override's.** A callback is named by whoever passes it; a method is matched by its name alone, also by chance ([interfaces](../design/interfaces.md): a `Card` whose `draw()` draws from the deck).

## 6. `-> nothing` on a function's own first line

Dec 16 2026, from searches' summaries; each language below lets it be written or left out.

- **Rust:** `fn greet() -> ()` is allowed, and Clippy's `unused_unit` calls it an "unneeded unit return type" ([source](https://rust.googlesource.com/rust-clippy/+/refs/heads/beta/clippy_lints/src/unused_unit.rs)).
- **Kotlin:** `fun greet(): Unit { }` is allowed, and ktlint's `no-unit-return` ([rules](https://pinterest.github.io/ktlint/0.48.0/rules/standard)) and JetBrains' inspection ([page](https://jetbrains.com/help/inspectopedia/RedundantUnitReturnType.html)) take it out.
- **Mojo:** "either omit the return type or declare `None`" ([functions](https://mojolang.org/docs/manual/functions)).
- **Python's mypy:** a function with no types at all isn't checked, so `-> None` is written to have it checked ([mypy](https://mypy.readthedocs.io/en/stable/common_issues.html)).

**Found in Caracal:** a function giving nothing that calls itself is refused, "write its return type after `->`", when no bare `return` stands above the call, and there is nothing it may write:

```
countdown(n: i64) :=
    print(n)
    if n > 1 then countdown(n - 1)
```

A block with no `return` of a value gives nothing (the user's rule, Dec 2 2026), which shows in the text before anything is checked, so this one needs no type. The one-line form, `down(n: i64) := if n > 0 then down(n - 1) else print(n)`, does need one.

**One line giving an answer,** `start(fuel: f64) -> nothing := launch(fuel)`, read Dec 16 2026 through a fetching agent:

- **C# drops it, for a call only:** of a `void` member's one-line body, "the body must be a statement expression", such as a "method invocation", and "Its result, if any, is discarded" ([lambda operator](https://learn.microsoft.com/en-us/dotnet/csharp/language-reference/operators/lambda-operator)). So `2 * x` is refused, *inferred*.
- **Scala drops any value** where `Unit` is expected (section 4); that a function's own body counts is *inferred*.
- **Kotlin refuses it:** the body's type must be a subtype of the one written ([spec](https://kotlinlang.org/spec/declarations.html)), *inferred for `Unit`*.

[rs-unit]: https://users.rust-lang.org/t/cannot-infer-type-for-option-t-when-passed-none/47308
[sw-multi]: https://forums.swift.org/t/pitch-enable-multi-statement-closure-parameter-result-type-inference/52619
[sw-12488]: https://bugs.swift.org/browse/SR-12488
[cpp-void]: https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0146r1.html
[rs-checks]: https://github.com/rust-lang/rust/blob/master/compiler/rustc_hir_typeck/src/fn_ctxt/checks.rs
[ts-25092]: https://github.com/microsoft/TypeScript/issues/25092
[ts-15680]: https://github.com/Microsoft/TypeScript/issues/15680
[kt-builder]: https://kotlinlang.org/docs/using-builders-with-builder-inference.html
[cs-spec]: https://learn.microsoft.com/en-au/dotnet/csharp/language-reference/language-specification/readme
