# Maths functions on your own types: `sqrt(z)`, `abs(v)`, `floor(q)`

Research for phase 4: how a user teaches a built-in maths function (`sqrt`, `abs`, `exp`, `sin`, `floor`, `min`, `max`) to take a type of their own, a Complex, a Dual number, a Vec2 whose `abs` is its length, a Quantity with units; and whether generic code, `[T: Numeric] norm(x: T) := sqrt(x*x)`, then finds it. Already decided: a function's name has one version, an operator several ([structs](../design/structs.md)); methods only inside their struct; interfaces fitted by methods ([interfaces](../design/interfaces.md)); one `sqrt` for every kind of number, the type going in deciding ([maths](../design/maths.md)). Checked Dec 11 2026 against references, proposals and library source; *(from memory)* marks what no source re-read confirmed.

## 1. Julia: add a method to `Base.sqrt`

- **How:** `Base.sqrt(d::Dual) = ...`, or `import Base: sqrt` and then `sqrt(d::Dual) = ...`. Only the import "allows adding methods to f without a module path" ([modules][jl-mod]). Without either, `sqrt(d::Dual)` in your module is a new function hiding Base's *(inferred, not stated)*.
- **Generic code finds it:** every call picks "the most specific method applicable to those arguments" ([methods][jl-meth]), so `norm(x) = sqrt(x*x)` written anywhere works on a `Dual`. This is how ForwardDiff's dual numbers flow through code that never heard of them *(from memory)*.
- **Clashes:** two methods neither more specific than the other: "MethodError: g(::Float64, ::Float64) is ambiguous", found at the call; the fix is a third method for the overlap, "defined first" ([methods][jl-meth]).
- **Type piracy:** "extending or redefining methods in Base or other packages on types that you have not defined"; it "can complicate reasoning about code, and may introduce incompatibilities that are hard to predict and diagnose. In extreme cases, you can crash Julia" ([style guide][jl-style]). Its example, `*(x::Symbol, y::Symbol)`, changes `*` for every module. Adding a method for your own type is the intended use.

## 2. Python: a few hooks, not `sqrt`

| Built-in | Hook | Notes |
|---|---|---|
| `abs(x)` | `__abs__` | Grouped with unary `-`, `+`, `~` ([data model][py-data]) |
| `round(x)` | `__round__(self[, ndigits])` | Should give an `Integral` unless `ndigits` is passed |
| `math.floor`, `ceil`, `trunc` | `__floor__`, `__ceil__`, `__trunc__` | "If x is not a float, delegates to x.\_\_floor\_\_" ([math][py-math]) |
| `complex()`, `float()`, `int()` | `__complex__`, `__float__`, `__int__` | Fall back to `__index__`; since 3.14 `int()` no longer uses `__trunc__` |

- **`math.sqrt` has no hook:** its entry is just "Return the square root of x", and only `floor`, `ceil`, `trunc` delegate ([math][py-math]). A Fraction or Decimal is turned into a float through `__float__` *(from memory)*.
- **Complex numbers get a second module on purpose:** `cmath`, since "most users do not want to learn quite as much mathematics as required to understand complex numbers", and an exception "allows earlier detection of the unexpected complex number" ([math][py-math]). Caracal decided the other way (one `sqrt`).
- **numpy's way:** `np.sqrt(x)` hands the whole call to `x.__array_ufunc__(ufunc, method, *inputs, **kwargs)` when the input has one; other functions go through `__array_function__` ([dispatch][np-disp], [NEP 18][nep18]). One hook catches every function, at the price of a method that switches on which function came in *(signature from memory)*.

## 3. Rust: methods and a library trait

- **`f64::sqrt` is a method of the type**, called `x.sqrt()`. `std::ops` only holds operator traits, "Only operators backed by traits can be overloaded" ([ops][rs-ops]); there is no `Sqrt` or `Abs`.
- **Generic code uses num-traits:** `fn norm<T: Float>(x: T) -> T { (x*x).sqrt() }`. `Float` requires `Num + Copy + NumCast + PartialOrd + Neg`, and is implemented for `f32` and `f64` ([num-traits][rs-float]). A Dual type must write every method of it, a few dozen *(count from memory)*, even ones that make no sense for it.
- **Clashes:** a method of the type wins over a trait's of the same name; two traits giving the same method is an error, fixed with `Trait::method(&x)` ([method calls][rs-mcall]).
- **Pitfall:** nothing common to `f64` and a library's Complex without a third-party trait; every library picks its own (num-traits, nalgebra's `RealField`) *(from memory)*.

## 4. Swift: a method, a generic `abs`, a static-function protocol

- **`sqrt` is `x.squareRoot()`,** a requirement of `FloatingPoint`; the standard library has no free `sqrt` ([FloatingPoint.swift][sw-fp]); `import Foundation` brings C's *(from memory)*.
- **`abs` is one generic free function,** `abs<T: SignedNumeric & Comparable>(_ x: T) -> T`: "Returns the absolute value of the given number" ([Integers.swift][sw-int]). A type of yours gets it by fitting both protocols; a Vec2 can't (`abs` gives the same type, and a vector isn't `Comparable`).
- **swift-numerics:** `ElementaryFunctions` (with `exp`, `sqrt`, `sin`), refined by `RealFunctions` and `Real`. Generic code calls them on the type: `func sigmoid<T: Real>(_ x: T) -> T { 1 / (1 + .exp(-x)) }` ([RealModule][sw-real]). A type fits by giving them all as `static func`.
- **Why static:** SE-0246 proposed both the static functions and generic free ones (`exp(1.0)`); it was "accepted, but currently not implemented in Swift due to source breaking consequences relating to typechecker performance and shadowing rules" ([SE-0246][se0246]). Many free `sqrt` versions slowed the type checker, as operators do ([STRUCTS.md](STRUCTS.md) section 2).

## 5. Mojo: traits named after the function

- **`abs`, `floor`, `ceil`, `trunc`, `round`, `pow`** take any type fitting a trait: `Absable`, `Floorable`, `Ceilable`, `Truncable`, `Roundable`, `Powable` ([math][mj-math]). `Absable` asks for `def __abs__(self) -> Self`; its example is a `Celsius` returning `Self(abs(self.degrees))` ([Absable][mj-abs]).
- **`math.sqrt` and `exp` are not:** `sqrt[dtype, width](x: SIMD[dtype, width]) -> SIMD[dtype, width]`, "elementwise square root on the elements of a SIMD vector" ([sqrt][mj-sqrt]). A Complex can't take `sqrt`.
- **Pitfall:** `__abs__` gives `Self`, so a Vec2's length (a `Float64`) isn't its `abs`.

## 6. Nim, Odin, Zig, D

- **Nim:** procs overload freely. `math` has `sqrt(x: float32)` and `sqrt(x: float64)` ([math][nim-math]); `complex` adds `sqrt[T](z: Complex[T]): Complex[T]` and `abs[T](z: Complex[T]): T` ([complex][nim-cplx]); a user writes `proc sqrt(d: Dual): Dual`. **Generic code finds it:** "overloaded symbols are open", looked up where the generic is used too; `mixin sqrt` forces it when only one exists ([manual][nim]).
- **Odin:** no implicit overloading; explicit groups, `sqrt :: proc{sqrt_f16, …, sqrt_f32, …, sqrt_f64, …}` ([math.odin][odin-math], [overview][odin]). A group can't be extended from another package *(from memory)*, so a user makes their own `sqrt` group naming both. `abs`, `min`, `max`, `clamp` are built-in procedures for its own numbers, arrays and complex numbers *(types from memory)*.
- **Zig:** `@sqrt` "Supports Floats and Vectors of floats", `@abs` "Floats, Integers and Vectors" ([langref][zig]). A struct can't; Zig has no operator overloading at all, so a Complex is `z.sqrt()` or `std.math.complex.sqrt(z)`.
- **D:** UFCS lets `t.sun(1)` mean `sun(t, 1)`, "when … the member function does not (or cannot) exist" ([functions][d-fn]); the reverse, `sqrt(x)` calling `x.sqrt`, isn't done. Overloaded free functions as in Nim *(from memory)*.

## 7. C++: overloads, found through the argument's namespace

- **`std::sqrt`** has a version per floating type plus one for integers, which "has the same effect as `std::sqrt(static_cast<double>(num))`"; `std::complex` has its own in `<complex>` ([sqrt][cpp-sqrt]).
- **Your own:** `namespace geo { double sqrt(Vec2); }`. Argument-dependent lookup searches "the namespaces of their arguments", so `sqrt(v)` finds `geo::sqrt` ([ADL][cpp-adl]).
- **Generic code must write it twice:** `std::sqrt(x)` never sees yours; plain `sqrt(x)` fails on `double` unless `std::sqrt` is in sight, so templates write `using std::sqrt; sqrt(x);`, the `swap` idiom ([ADL][cpp-adl]). Forgetting it compiles for `double` and fails only for your type.
- **Adding to `std` is forbidden:** "undefined behavior to add declarations or definitions to namespace std" ([extending std][cpp-std]).
- **Pitfalls:** ADL is "suppressed" when ordinary lookup finds a class member of the name; a `sqrt` inside a namespace can call itself forever instead of the one meant ([ADL][cpp-adl]).

## What they share

| | How the user writes it | Generic code finds it | Two versions clash |
|---|---|---|---|
| Julia | `Base.sqrt(d::Dual) = …` | Yes, always | At the call, "ambiguous" |
| Python | `__abs__`, `__floor__`; no `sqrt` hook | Duck typed | One method per class |
| Rust | `impl Float for Dual` (every method) | With `T: Float` | Trait call syntax |
| Swift | `static func exp` in `ElementaryFunctions` | With `T: Real`, as `.exp(x)` | Static, so no global clash |
| Mojo | `__abs__` (`Absable`); no `sqrt` | With `T: Absable` | One method per struct |
| Nim | `proc sqrt(d: Dual)` | Yes, open symbols | At the call |
| Odin | A group of your own | Not generic | Group names each |
| Zig | Can't | No | — |
| C++ | `sqrt(Vec2)` in its namespace | Only with `using std::sqrt` | Overload resolution |

- **The function's name keeps one meaning everywhere;** only who supplies the body differs. Nobody lets `abs` mean "length" by its own rules except by the user's choice: Python and Julia allow `abs(v)` to give a float; Swift's and Mojo's `abs` give the same type.
- **A method per function (Python, Mojo) keeps the type's abilities in the type;** versions outside (Julia, Nim, C++) let anyone's file add to anyone's type, the piracy Julia warns of.
- **Generic code needs a name for the ability:** Rust's `Float`, Swift's `Real`, Mojo's `Absable`; Julia and Nim need none, finding out at the call.

## What it leaves Caracal to decide

Real options, given a name has one version, methods live in their struct and interfaces fit by methods:

- **A: the built-in calls a method of the same name.** `sqrt(z)` on a struct means `z.sqrt()`; a struct with `abs(self) -> f64` is taken by `abs(v)`. Generic code asks `[T: HasSqrt]`, an interface written like any other, or `Numeric` grows the line. Python's `__abs__` and Mojo's `Absable`, for every maths function.
  - Pro: one `sqrt`, a method inside its struct, no new rule; generic code is checked where written, and `√z` works.
  - Con: a method's name gains a meaning (`sqrt` of a struct must mean square root), and which built-ins look for a method must be listed.
- **B: maths functions get versions by type, like operators.** `sqrt(z: Complex) := ...` outside the struct, allowed only when it takes a struct of the file's own, as operators' "takes no struct" refusal. Julia and Nim.
  - Pro: written as maths writes it and as operators are; `min(a: Money, b: Money)` with two sides fits naturally.
  - Con: breaks "a name has one version" for a list of names; a second file can add `sqrt` to a type it didn't write unless refused; Swift met slow type checking with many free versions.
- **C: one interface for a family, all or nothing.** `Elementary` asks for `sqrt`, `exp`, `log`, `sin`, `cos` as methods; built-ins take any `T: Elementary`. Swift's `ElementaryFunctions`.
  - Pro: generic maths asks one bound, `[T: Elementary]`; a Dual or Complex says once what it is.
  - Con: a Vec2 with only `abs`, or a Quantity with only `sqrt`, can't fit; each type writes functions it may not need.
- **D: not allowed; built-ins take numbers only, and a struct has its own method.** `v.length()`, `d.sqrt()`. Rust's and Zig's way.
  - Pro: nothing hidden, `sqrt` always the built-in; can be widened to A later without breaking a program.
  - Con: `[T: Numeric] norm(x) := sqrt(x*x)` can't take a Dual or a user's Complex; `√d` fails; generic code calls `x.sqrt()` for structs and `sqrt(x)` for numbers.

Left out: numpy's one hook for every function (a method switching on which function came in) is A with a worse spelling; C++'s ADL needs namespaces Caracal doesn't have and the `using std::sqrt` step is a trap A avoids.

[jl-mod]: https://docs.julialang.org/en/v1/manual/modules/
[jl-meth]: https://docs.julialang.org/en/v1/manual/methods/
[jl-style]: https://docs.julialang.org/en/v1/manual/style-guide/
[py-data]: https://docs.python.org/3/reference/datamodel.html#emulating-numeric-types
[py-math]: https://docs.python.org/3/library/math.html
[np-disp]: https://numpy.org/doc/stable/user/basics.dispatch.html
[nep18]: https://numpy.org/neps/nep-0018-array-function-protocol.html
[rs-ops]: https://doc.rust-lang.org/std/ops/index.html
[rs-float]: https://docs.rs/num-traits/latest/num_traits/float/trait.Float.html
[rs-mcall]: https://doc.rust-lang.org/reference/expressions/method-call-expr.html
[sw-fp]: https://github.com/swiftlang/swift/blob/main/stdlib/public/core/FloatingPoint.swift
[sw-int]: https://github.com/swiftlang/swift/blob/main/stdlib/public/core/Integers.swift
[sw-real]: https://github.com/apple/swift-numerics/blob/main/Sources/RealModule/README.md
[se0246]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0246-mathable.md
[mj-math]: https://mojolang.org/docs/std/math/math/
[mj-abs]: https://mojolang.org/docs/std/math/math/Absable/
[mj-sqrt]: https://mojolang.org/docs/std/math/math/sqrt
[nim]: https://nim-lang.org/docs/manual.html
[nim-math]: https://nim-lang.org/docs/math.html
[nim-cplx]: https://nim-lang.org/docs/complex.html
[odin]: https://odin-lang.org/docs/overview/
[odin-math]: https://github.com/odin-lang/Odin/blob/master/core/math/math.odin
[zig]: https://ziglang.org/documentation/master/
[d-fn]: https://dlang.org/spec/function.html
[cpp-sqrt]: https://en.cppreference.com/w/cpp/numeric/math/sqrt
[cpp-adl]: https://en.cppreference.com/w/cpp/language/adl
[cpp-std]: https://en.cppreference.com/w/cpp/language/extending_std
