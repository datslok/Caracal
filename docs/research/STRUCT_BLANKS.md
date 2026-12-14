# Structs with a blank: how to build them

Research of Dec 9 2026 for `Pair[T] := struct`; what it means is decided in [structs](../design/structs.md), and this is how the compiler does it. Other languages' spellings: [STRUCTS.md](STRUCTS.md), section 5.

## What others do

- **Rust keeps a definition and a list of types:** `MyStruct<u32>` is `Adt(&AdtDef, GenericArgs)`. The definition is "without the values for its type parameters", the list "values that are to be substituted for the generic parameters", so going from `MyStruct<A>` to `MyStruct<B>` is cheap ([rustc guide][rs-args]).
- **A struct can't hold itself:** Rust's E0072, "infinite size because it doesn't have an indirection" ([E0072][e0072]); Go forbids it "directly or indirectly" unless through a pointer or the like ([spec][go-spec]). Neither page says what happens when the inner one has another type, `Pair[Pair[T]]` inside `Pair[T]`.
- **A blank no field uses** is an error in Rust, "declared but is not actually used" ([E0392][e0392]).
- **A method with a condition of its own:** Swift's "contextual where clauses", `func endsWith(_ item: Item) -> Bool where Item: Equatable` ([Swift book][sw-book]).

## The plan

- **`Pair[f64]` is the definition and its types,** as Rust's: the type table's key for a struct gets the types after the definition's number. Its fields are the definition's with `T` put in, made the first time that type is asked for.
- **Inside the struct, `T` is a placeholder** ([how](../architecture/interface-check.md)), so `Pair[T]` is a type like any other there, and its methods are checked where they are written.
- **`T` found by matching:** the parameter's type `Pair[T]` is laid beside the argument's `Pair[f64]`. Tuples, `p: (T, T)`, are matched the same way, so that roadmap line comes with it.
- **Every blank must be in some field,** as every blank of a function must be in some parameter: else `Pair(1, 2)` couldn't say what it is.
- **Holding itself is found at the definition,** by the walk there is now, whatever type is in the blank, and through a blank too: `Node` holding `Wrap[Node]`.
- **A method or function is one version per type,** as functions are now; the limit of 128 stops one that keeps asking for a bigger pair.
- **Cost:** grows with the kinds of pair a program uses, never with how often it uses them; nothing is looked up as the program runs.

## `implements` in a struct with a blank

What a struct with a blank promises when it says it fits an interface (searched Dec 9 2026).

- **Rust:** `impl<T> Trait for Pair<T>` promises every pair; `impl<T: Add> Trait for Pair<T>` only pairs whose `T` adds, the bound written after `impl` ([reference][rs-impl]). Such impls are called blanket impls.
- **Swift:** `extension Array: Equatable where Element: Equatable`, conditional conformance, since Swift 4.1 or 4.2 (sources differ). A conformance with a condition doesn't bring the protocols it inherits ([SE-0143][se-0143]).
- **Mojo:** a struct's list of traits may hold a `where` beside each trait, conditional and plain ones mixed; the condition may use only what is known while compiling ([struct declarations][mojo-struct]).
- **C++** *(from memory)*: no promise is written; each kind is checked where it is used, as templates are.
- **So:** the three languages with written promises all let one carry a condition on the blank. Caracal's methods already have `where` (structs.md), so the same word would fit here.

## `Stack()`, its `T` said by nothing

For `items: List[T] = []` in `Stack[T]` (searched Dec 14 2026).

- **Rust** waits: `Vec::new()` takes its type from a later use of the variable, and is an error (E0282) only when none says it ([E0282][e0282]). A struct of one's own, `Stack::new()`, the same *(from memory)*.
- **Python's mypy** takes a plain `a = []` from a later `append` ([common issues][mypy-common]). For a class of one's own its docs write `Stack[int]()`, or let the surroundings say it, `process(Stack())` ([generics][mypy-generics]); whether a later `push` may was not found.
- **Swift and C++** want it written, `Stack<Int>()` *(from memory)*.

[e0072]: https://doc.rust-lang.org/error_codes/E0072.html
[e0282]: https://doc.rust-lang.org/nightly/error_codes/E0282.html
[e0392]: https://doc.rust-lang.org/error_codes/E0392.html
[go-spec]: https://go.dev/ref/spec
[mojo-struct]: https://mojolang.org/docs/reference/struct-declarations/
[mypy-common]: https://mypy.readthedocs.io/en/stable/common_issues.html
[mypy-generics]: https://mypy.readthedocs.io/en/latest/generics.html
[rs-impl]: https://doc.rust-lang.org/reference/items/implementations.html
[se-0143]: https://github.com/apple/swift-evolution/blob/master/proposals/0143-conditional-conformances.md
[rs-args]: https://rustc-dev-guide.rust-lang.org/ty-module/generic-arguments.html
[sw-book]: https://raw.githubusercontent.com/swiftlang/swift-book/main/TSPL.docc/LanguageGuide/Generics.md
