# A default for a `T`

Research of Dec 9 2026 for a default whose parameter or field has a blank's type: `fill[T](n: i64, value: T = 0)` and `x: T = 1` in `Pair[T]`.
## What the rules already say

- **A default is worked out at each call that leaves it out, as if the caller had written it** ([functions](../design/functions.md)). So when nothing else says what `T` is, `fill(3)` is `fill(3, 0)`, and the 0 makes `T` an `i64`, as `x := 0` does.
- **What uses a blank is checked once, where it is written, for every type the blank allows** ([GENERICS.md](GENERICS.md)): `b: T = 0` in a body is refused unless `T` asks for `writtenWhole -> ThisType` ([interfaces](../design/interfaces.md)).
- The two meet at a default: is it the caller's code, checked with the `T` of each call, or the definition's, checked once?

## What others do

- **Swift, since 5.7, lets a default decide the blank when the argument is left out:** `func compute<C: Collection>(_ values: C = [0, 1, 2])` compiles, although an array isn't every `Collection`; the default counts only where it gives `C`. A default is refused when another argument already fixes the type ([SE-0347][se-0347], [Hacking with Swift][hws]). Corner cases with associated types still fail ([issue 67680][sw-67680]).
- **Julia's `@kwdef`:** `re::T = 0` in a struct with a blank works, and `MyComplex()` is a `MyComplex{Int64}`, the type taken from the default; a default naming `T` itself, `zero(T)`, fails, as `T` isn't known where defaults are worked out ([discourse][jl-kwdef], [discourse][jl-parent]).
- **C++ never uses a default to deduce:** `template<class T> void f(T = 5)`, then `f()` is "couldn't deduce template parameter 'T'"; `f<int>()` works, or a default for the blank itself, `template<class T = int>` ([Raymond Chen][chen], [cppreference draft][cppref]).
- **Rust has no default arguments;** default field values (RFC 3681) are unstable and must be constants. The RFC's generic example uses `None` so `T` needs no bound ([RFC 3681][rfc3681], [tracking issue][rs-132162]).

## So

- Taking `T` from the default when nothing else gives it is Swift's and Julia's way, and follows from "as if the caller had written it"; only C++ refuses it.
- Asked: must the default work for every `T` the first line allows (checked at the definition, the blank rule), or only for the `T` it ends up used with (checked at each call, Swift's way)? Every `T`, the user's choice of Dec 9 2026 ([functions](../design/functions.md)).

[se-0347]: https://forums.swift.org/t/accepted-se-0347-type-inference-from-default-expressions/56558
[hws]: https://hackingwithswift.com/swift/5.7/default-type-inference
[sw-67680]: https://github.com/swiftlang/swift/issues/67680
[jl-kwdef]: https://discourse.julialang.org/t/invalid-jetls-warning-buggy-kwdef-macro/134776
[jl-parent]: https://discourse.julialang.org/t/getting-parents-parametric-types-parameter/24470/7
[chen]: https://devblogs.microsoft.com/oldnewthing/20240325-00/?p=109570
[cppref]: https://www.fi.muni.cz/~xvaclav/cppreference/en/cpp/language/template_argument_deduction.html
[rfc3681]: https://rust-lang.github.io/rfcs/3681-default-field-values.html
[rs-132162]: https://github.com/rust-lang/rust/issues/132162
