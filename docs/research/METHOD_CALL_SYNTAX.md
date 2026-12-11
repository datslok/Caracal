# `x.f()` finding a free function `f(x)`: uniform function call syntax (UFCS)

Research for phase 4. The question: should `x.f()` call a plain function `f(x)` when `x`'s struct has no method `f`? Already decided:

- A struct's methods are written only inside it, and "which files are imported never changes what `s.area()` means" ([structs](../design/structs.md)).
- A function name has one version.
- Interfaces are fitted by methods.
- A calculation always has brackets.
- `sqrt(d)` on a struct calls `d.sqrt()` ([maths](../design/maths.md)).

Checked Dec 11 2026 against specs, docs and committee papers. *(from memory)* marks what no source re-read confirmed.

## 1. D: UFCS, members first

- **Rule:** a free function is callable as a member when "the member function does not (or cannot) exist for the object expression" and its first parameter matches. `t.sun(1)` means `sun(t, 1)` ([function spec, UFCS][d-ufcs]).
- **Members win.** UFCS is tried only when no member fits.
- **What is searched:** module-level functions and imports, including local imports. Not functions declared in a local scope, and not member functions. Why: a local variable named `front` would otherwise break a later `a.front()` ([d-ufcs]).
- **No brackets needed:** "A UFCS call can also omit empty parentheses", so `arr.bar` works ([d-ufcs]).
- **Stated purpose:** it keeps classes small and makes chaining easy.
- **Hijacking across imports:** D makes a call matching in two imported modules' overload sets an error, "even if there is a BETTER match" ([hijacking][d-hijack]). The article never mentions UFCS. A member silently winning over an imported free function is not covered.
- **Gotcha** *(from memory)*: inside a template, UFCS looks in the template's own module, not the caller's. So a free function the caller imported is not found by generic code.

## 2. Nim: every call can be written with a dot

- `obj.methodName(args)` "can be used instead of `methodName(obj, args)`". Empty parentheses can be left out, so `obj.len` means `len(obj)`. It works for "any type of first argument" ([manual][nim]).
- **No methods inside types:** all procs are free, so there is no member-versus-free question. A field wins: "the builtin dot access is preferred if it is available" ([properties][nim]).
- **Limits:**
  - A module-qualified name can't be used after the dot: `myItems.sequtils.count(3)` does not compile ([limitations][nim]).
  - `x.p[T]` parses as `(x.p)[T]`, which is why the special form `x.p[:T]` exists ([nim]).
- **Setters** are procs named `host=`, so `s.host = 34` calls ``` `host=`(s, 34) ```.

## 3. Koka and Vale: the dot is only sugar

- **Koka:** `s.encode(3)` "is simply syntactic sugar for the function call `encode(s,3)`". The selling point is chains like `s.encode(3).count.println` ([book §3.1.2][koka]). Any type gains "methods" by anyone writing a function.
- **Vale:** "functions and methods are the same thing". `a.f(3).g(true)` replaces `h(g(f(a, 3), true))` ([guide][vale]).

## 4. Rust: no UFCS; traits are the way to extend

- **What `x.f()` searches:** "T's inherent methods", then "methods provided by a visible trait implemented by T". Two candidates at one step is an error ([method calls][rs-mcall]). To add a method to someone else's type you write a trait and import it, so the dot call is visible in the file.
- **Name clash:** in Rust, "UFCS" names the opposite direction: `Trait::f(x)` and `<T as Trait>::f`, now called fully qualified syntax *(from memory)*.
- **Proposals:** the Feb 2026 internals thread "UMCS" proposes an explicit `x.(foo)(args)` meaning `foo(x, args)`, not an implicit fallback. Objections raised there: it looks odd; it might change coding style; `x.(foo)` alone raises currying and borrow questions; RalfJung finds calling functions without `self` as methods "very strange" ([UMCS thread][rs-umcs]).
- **The hijacking risk, stated by Rust itself:** adding a method to a type is "possibly-breaking". "If the signatures match, there would not be a compile-time error, but possibly a silent change in runtime behavior (because it is now executing a different function)" ([Cargo semver][rs-semver]).

## 5. C++: proposed twice, not adopted

- **Two directions, 2014:** N4165 (Sutter): `x.f(y)` falls back to `f(x, y)`, members preferred. N4174 (Stroustrup): `x.f(y)` and `f(x, y)` mean the same. They merged into N4474. Stroustrup accepted that the two forms can't be identical: stability is "an important feature, overruling my desire for perfection" ([background][cpp-bg]).
- **Why it failed:**
  - Many feared `x.f(y)` finding `f(x, y)` would weaken "interface stability". Vandevoorde raised two-phase lookup and compile-time costs. Stroustrup judged that direction had no chance ([background][cpp-bg]).
  - The narrowed reverse direction (P0251: `f(x, y)` tries `x.f(y)` when it would otherwise fail) passed EWG. At full committee in Jacksonville, March 2016, "there wasn't yet consensus to adopt it" ([Sutter trip report][cpp-trip]).
  - P0301 then proposed a separate syntax ([P0301][cpp-0301]).
- **Stroustrup's answer on hijacking** ([P0131][cpp-0131]): "Everyone who calls a function … is vulnerable to 'hijacking' by a better-match function. We have lived with this since 1983." He would like warnings when a member and a non-member clash, but "we should not base a language design on assumptions about better warnings", fearing false positives from today's many pairs like `begin(x)` and `x.begin()`.
- **Revived as P3021** (Sutter, 2023): `x.f()` falls back to `f(x)`, "members are preferred" ([P3021][cpp-3021]). Its reasons:
  - Generic code.
  - Chaining "without library workarounds" such as ranges' `operator|` or a new `|>`.
  - Autocomplete: after `f(` the candidate list is "possibly infinite"; after `x.` it is short. `file.fseek(9, SEEK_SET)` gives "nice autocomplete after '.'".
  - It rejects making the two forms identical: two spellings "confuses programmers". Status after R0 *(from memory)*: not adopted.

## 6. Extension methods: Kotlin, C#, Swift

These add dot calls to other people's types with a marked declaration; Caracal decided against this (Dec 11 2026).

- **Kotlin:** resolved statically. A member with the same name and compatible arguments "takes precedence". Outside its package an extension must be imported ([Kotlin][kt]).
- **C#:** "extension members always have lower priority than instance (or static) members". In scope only through `using`. Their payoff is IntelliSense: LINQ's methods appear "when you type 'dot'" ([C#][cs]).
- **Swift:** "Extensions can add new functionality to a type, but they can't override existing functionality" ([Swift book][sw-ext], checked in the swift-book source, TSPL.docc/LanguageGuide/Extensions.md).

## 7. No UFCS: Odin, Zig, Go, Julia

- **Odin:** no methods at all ("data should not have behaviour"). UFCS "makes no sense" without methods; "`x.f(y)` meaning `f(x, y)` is ambiguous as `x` may have a field called `f`". Infix and suffix calls were tried around 2017 and dropped as rarely used ([FAQ][odin]).
- **Zig:** only "functions in the struct's namespace can be called with dot syntax". "Other than being available to call with dot syntax, struct methods are not special": `Vec3.dot(v1, v2)` also works ([reference][zig]). Free functions elsewhere are never found.
- **Go:** a method's receiver type "must be declared in the same package as the method" ([spec][go]). No fallback to free functions *(from memory)*.
- **Julia:** `x.f` is `getproperty`, a field. Chaining uses `|>`: `1:10 |> sum |> sqrt` ([functions][jl-fn]). Pipes into multi-argument functions need a lambda *(from memory)*.

## 8. A pipe instead of a dot

- **Elixir:** `|>` "introduces the expression on the left-hand side as the first argument". Pitfall: `String.graphemes "Hello" |> Enum.reverse` pipes into `Enum.reverse` first and fails; with brackets it works ([Kernel][ex]).
- **F#:** `|>` "passes the result of the left side to the function on the right side" ([symbols][fs]). With curried functions the value lands last, `xs |> List.map g` *(from memory)*.
- **C++ P2672:** prefers a placeholder, `x |> f(%, y)`, so any argument can be piped. Its cost is "four characters per call", and the first argument is "overwhelmingly common" ([P2672][cpp-2672]).

## Known problems, summed up

- **Hijacking:** under members-win rules, adding a method silently changes what an existing `x.f()` runs (Rust's semver guide; C++'s "interface stability" fear).
- **Imports change meaning:** with UFCS, what `x.f()` calls depends on which free functions the file imports (D, Nim, Kotlin, C#).
- **Autocomplete:** the strongest argument for UFCS (P3021, C#).
- **Chaining:** `data.filter(p).map(g)` reads left to right, where `map(filter(data, p), g)` reads inside out (Vale, Koka, D).
- **Finding the definition:** a reader of `x.f()` must check the struct, then every import; an editor's go-to-definition hides this, plain text doesn't *(inferred)*.
- **Error messages:** a typo in `x.fliter()` must say there is neither a method nor a function. D's wording is "no property `fliter`" *(from memory)*.

## What it leaves Caracal to decide

Caracal already rules out parts of UFCS elsewhere: the brackets rule keeps `x.f()`, never Nim's `obj.len` or D's `arr.bar`; one version per name makes any clash check one lookup at the call.

- **A: no UFCS (today's rules).** `x.f()` is only the struct's own method; a helper from another file is `squareArea(s)`.
  - Pro: keeps the Dec 11 rule as written; no hijacking; one spelling per call; the definition is always in the struct. Can be widened to C or D later without breaking a program.
  - Con: chains of free functions nest, `smooth(clip(data, 0, 1), 3)`; autocomplete after `x.` shows only methods.
- **B: UFCS, methods win (D, P3021, Kotlin's order).** `s.squareArea()` finds `squareArea(s)` when `Square` has no such method.
  - Pro: chains read left to right; autocomplete after `.` shows every function that fits; adding a method never breaks another file's build.
  - Con: silent hijacking when the struct later gains a method of that name; reopens the Dec 11 rule, as imports change what `s.f()` means; two spellings for every call; free functions still don't fit interfaces.
- **C: UFCS, but a clash is an error.** If the struct has a method `f` and a free `f` taking it is also visible, `x.f()` is an error naming both, as D does for two imported overload sets.
  - Pro: B's chaining and autocomplete with nothing silent; the check is cheap with one version per name, its cost growing with calls, not with functions that exist.
  - Con: a struct's author adding a method can break other files' builds (loudly); still two spellings; still reopens the Dec 11 rule.
- **D: a pipe, `x |> f(y)` meaning `f(x, y)` (Elixir).** The dot stays only for methods: `data |> clip(0, 1) |> smooth(3)`.
  - Pro: left-to-right chains for free functions; `x.f()` keeps its one meaning, so the Dec 11 rule stands and nothing can hijack; where a function comes from shows at the call.
  - Con: a new operator to learn; mixed chains, `data.normalized() |> smooth(3)`; weaker autocomplete than `.`; precedence needs care (Elixir's pitfall), though required brackets avoid its no-bracket form.
  - Variants: Rust's proposed `x.(f)(y)` (binds tightly, looks odd); a placeholder `x |> f(y, _)` (any position, longer).

Left out: Nim's and Koka's dot for every function with no methods at all contradicts the decided methods inside structs; extension methods were decided against Dec 11 2026; C++'s reverse direction, `f(x)` finding `x.f()`, Caracal has where it pays, for maths built-ins, and widening it gives generic code nothing interfaces don't.

[d-ufcs]: https://dlang.org/spec/function.html#pseudo-member
[d-hijack]: https://dlang.org/articles/hijack.html
[nim]: https://nim-lang.org/docs/manual.html#procedures-method-call-syntax
[koka]: https://koka-lang.github.io/koka/doc/book.html#sec-dot
[vale]: https://vale.dev/guide/functions
[rs-mcall]: https://doc.rust-lang.org/reference/expressions/method-call-expr.html
[rs-umcs]: https://internals.rust-lang.org/t/testing-the-waters-umcs-unified-method-call-syntax/24014
[rs-semver]: https://doc.rust-lang.org/cargo/reference/semver.html#impl-item-new
[cpp-bg]: https://isocpp.org/blog/2016/02/a-bit-of-background-for-the-unified-call-proposal
[cpp-trip]: https://herbsutter.com/2016/03/11/trip-report-winter-iso-c-standards-meeting/
[cpp-0131]: https://www.open-std.org/JTC1/SC22/WG21/docs/papers/2015/p0131r0.pdf
[cpp-0301]: https://open-std.org/JTC1/SC22/WG21/docs/papers/2016/p0301r1.html
[cpp-3021]: https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2023/p3021r0.pdf
[cpp-2672]: https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p2672r0.html
[kt]: https://kotlinlang.org/docs/extensions.html
[cs]: https://learn.microsoft.com/en-us/dotnet/csharp/programming-guide/classes-and-structs/extension-methods
[sw-ext]: https://docs.swift.org/swift-book/documentation/the-swift-programming-language/extensions/
[odin]: https://odin-lang.org/docs/faq/
[zig]: https://ziglang.org/documentation/master/
[go]: https://go.dev/ref/spec#Method_declarations
[jl-fn]: https://docs.julialang.org/en/v1/manual/functions/#Function-composition-and-piping
[ex]: https://elixir.hexdocs.pm/Kernel.html#%7C%3E/2
[fs]: https://learn.microsoft.com/en-us/dotnet/fsharp/language-reference/symbol-and-operator-reference/
