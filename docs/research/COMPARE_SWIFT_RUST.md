# Swift and Rust: ownership done two ways

Researched Dec 1 2026. Two languages that manage memory by ownership, with no garbage collector: Swift gently, Rust strictly. For each: memory, speed, syntax, errors, generics, arrays, the REPL, and what went wrong by its own users' and designers' account. The key question is Caracal's rule that **borrowing lasts only for a call** ([memory.md](../design/memory.md)): Swift began with that rule and is now leaving it. Why, and does Caracal hit the same wall?

Sources are listed at the end; facts without one are marked *(from memory)*.

## At a glance

| | Swift | Rust | Caracal (decided) |
|---|---|---|---|
| Memory | Values plus reference counting; copy-on-write arrays | Ownership and borrow checking, no counting unless asked | Ownership; `shared` and arenas as escape hatches |
| Borrows | Only for a call (2017), now stored views being added | Stored references with lifetimes | Only for a call |
| Lifetime annotations | `@lifetime`, experimental | `'a`, often left out by elision rules | None |
| Errors | `throws`, `try` required at each call | `Result` values and `?` | Values underneath, `try` a warning |
| Generics | Protocols; specialised only when the compiler can see the code | Traits; always a fast copy per type | Silent, a fast copy per type |
| REPL | Yes *(from memory)* | No official one; evcxr *(from memory)* | Yes, on LLVM's JIT |

---

## Swift

**Memory model.** Structs and arrays are values; classes are reference counted (ARC). An array copied is not really copied: both share one buffer until one of them changes, then it is duplicated (copy-on-write). Since Swift 5.9, `borrowing` and `consuming` parameters (SE-0377) and types that can't be copied (SE-0390) give manual control.

**Speed.** Good, but hard to predict. Swift's own performance team wrote in 2021 that "the variability of ARC and Swift's optimizer have proven difficult for performance-oriented programmers to work with", and that every time the optimizer shortened object lifetimes more cleverly, "we've inevitably broken working code" (Groff's roadmap). Hidden reference counting and copies are the usual culprits.

**Syntax.** Clean and C-like with braces; `let` and `var`; named arguments; tuples with named parts (Caracal borrowed this).

**Errors.** `throws` on the function, `try` required on every call that can fail, `do`/`catch` to handle. The original rationale: errors "are generally propagated and rendered, but rarely handled exhaustively", so all errors were one type, `any Error`. Users asked for typed errors for years (eleven forum threads listed in SE-0413); typed `throws(MyError)` arrived in Swift 6.0, but the proposal itself says untyped `throws` "remains the better default".

**Generics.** Protocols, like Caracal's interfaces. A generic function called across a library boundary runs a slow general version unless it is marked inlinable. SE-0447 gives a real case: a base64 decoder taking `some Sequence<UInt8>` "can significantly limit performance", forcing authors into unsafe pointers.

**Arrays and numbers.** `Array` is always on the heap; a fixed-size array (`InlineArray`, SE-0453) only arrived in Swift 6.2. SIMD vector types exist *(from memory)*. Long maths expressions can trip the type checker: "the compiler is unable to type-check this expression in reasonable time" is a long-standing error, often on arithmetic or SIMD expressions (Swift bug reports SR-10161, SR-10229), and users on the forums call the checker's speed "a weakness".

**REPL.** `swift repl` and Xcode Playgrounds *(from memory)*. Swift for TensorFlow tried to make Swift the language of machine learning, with Jupyter notebooks and automatic differentiation; it was archived in February 2021 *(no official post-mortem found)*. Its differentiation work lives on in the main compiler.

**What went wrong, by its own account:**

- **Unpredictable speed** from hidden reference counting and copies (Groff's roadmap, above).
- **Get-and-set copies:** `x.property.append(…)` through a computed property copies the whole buffer each time; "if we appended to this property in a loop, that loop would end up being quadratic … a frequent performance pitfall" (SE-0474). The fix, `yield`-style accessors, was accepted in 2025.
- **A growing language:** ownership arrived as a long string of proposals (`borrowing`, `consuming`, non-copyable, non-escapable, `Span`, `MutableSpan`, `@lifetime`, yielding accessors), each added to a language people already knew.
- **Type-checker slowness** on long expressions (above).

### Why Swift is adding stored borrows

**In 2017 Swift chose call-only borrows on purpose.** The Ownership Manifesto, by Swift's designers, calls borrowed values *ephemerals*: "A program cannot return a shared value, construct an array of shared values, store shared values into `struct` fields". It gave three reasons: time to build it; that Rust's lifetime system "add[s] a lot of complexity to the user model. That complexity has real costs for users"; and that it would block Swift's flexible computed properties. This is exactly Caracal's choice today.

**What forced the change (2021–2026).** Four use cases, all about speed:

- **Looking at a buffer without copying it.** The only fast way was a closure: `array.withUnsafeBufferPointer { buffer in … }`, a call-only borrow. The pointer was unsafe, bounds-checked only in debug builds, could escape the closure, and every helper called inside had to take unsafe pointers too (SE-0447). Closures were also "difficult to compose" with new features such as typed throws and concurrency (SE-0456).
- **A view that works for any container.** A library wants "contiguous memory, whoever owns it" (an array, a string, a data buffer), as C passes a pointer and a length. Generics were too slow; `Span<T>` is that view, made safe (SE-0447).
- **Iterators without reference counting.** Swift's array iterator "stores a reference-counted pointer to the array storage" to stay safe, and "these safety checks all incur runtime overhead", which also rules them out on small embedded chips (SE-0446).
- **Changing in place through a property or subscript**, without get-and-set copies (SE-0474).

**What was built.** All in Swift 6.2 unless noted:

| Proposal | What it adds |
|---|---|
| SE-0446 | `~Escapable`: a type whose values can't outlive what they came from |
| SE-0447, SE-0467 | `Span` and `MutableSpan`: safe read and write views into memory |
| SE-0456 | `array.span` and friends on the standard library's types |
| SE-0453 | `InlineArray`, a fixed-size array |
| SE-0474 | `yield` accessors, accepted, not yet finished |
| `@lifetime` | Annotations; experimental since 6.2, third pitch Feb 2026, not yet accepted |

**How much the user writes.** Usually nothing: a property or method with no parameters that returns a view borrows `self` by default, so `array.span` needs no annotation (SE-0456; Trick in the pitch #3 thread). Annotations are needed when it's ambiguous, mainly in initialisers. Reviewers still worry: "Lifetimes are easily one of the most tricky parts of Rust to understand", and one asked whether Swift can avoid the explicit lifetimes "that external iterators pushed Rust toward" (pitch #3 thread, 2026). Views still can't be stored in ordinary arrays or structs.

### How Hylo handles the same cases

- **Projections, not references.** A subscript `yield`s a value instead of returning it: the caller uses it, then control goes back to the subscript to finish. A projection can be bound to a name and "lasts until its last use" (hylo-lang.org). No annotations, nothing stored.
- **In-place change** through `inout` subscripts, so `&grid[i, j] += 2` changes the grid itself, never a copy.
- **Slices needed more.** A 2022 design note introduced *remote parts*: a struct field that is a stored projection (`var base: remote inout Base`), used for a `Slice` type, with "lifetime bounds" set when the struct is made. I could not confirm it is in today's Hylo. An outside designer notes it "adds limited references to the type system".
- **Status:** the compiler and library are "still in their early stages" (hylo-lang.org); no large program has tested the model yet.

### What it means for Caracal

**Some of Caracal is already safe from Swift's wall:**

- **No reference counting on plain values**, so iterators over a list don't pay Swift's counting cost.
- **`for p in mut particles` is built in:** the loop holds the borrow for its block, the way the manifesto's generators would.
- **A slice inside one expression** (`u[1 .. -1] += …` in [arrays.md](../design/arrays.md)) is borrowed only while the line runs: no problem.
- **Structs that point to other things** use indices, handles, `shared` or arenas, which is what Rust games end up doing anyway (see Rust below).

**Where call-only borrowing hits the same wall:**

| Use case | Example | With call-only borrows |
|---|---|---|
| A slice kept in a variable | `interior := u[1 .. -1]` ([intervals.md](../design/intervals.md)) | Must copy, unlike numpy, where slices are views |
| A function returning a view | `interior(u) := u[1 .. -1]` | Must copy |
| Your own container's loop | a quadtree's or ECS's `for` | Impossible without generators |
| Changing in place by index | `grid[i, j] += 1` on your own type | Get-and-set copies, Swift's quadratic trap |
| Text without copying | tokens pointing into a source file | Copies, or start and length as numbers |

For simulations the first row is the sharpest: physicists write `interior := u[1 .. -1]` all the time, and a silent copy of a big field each step costs speed and breaks "change the view, change the array".

**The options, to decide one at a time (none decided):**

- **Strict call-only, slices copy.** Simplest; slow for big arrays and surprising to numpy users.
- **Hylo's way: local views until last use, plus `yield`.** A slice or view can be named inside a function and lasts until its last use; it can't be returned or stored in a struct. Your own containers write `yield` for loops and indexing. No annotations ever.
- **Hylo's way plus returned views, inferred.** As above, and a function may return a view of its one borrowed parameter (Swift's default for getters, Rust's elision rule); if there are two candidates, it's an error asking for a rewrite, never an annotation.
- **Full stored views with annotations,** as Swift's `@lifetime` or Rust. Most expressive; brings back what Caracal set out to remove.

**My recommendation:** Hylo's way, keeping returned views inferred as a later step. It covers slices, loops, and in-place indexing with no new syntax beyond `yield`, and keeps "no lifetime annotations" true. The memory.md sentence would become "a borrow can't outlive the function it's made in".

---

## Rust

**Memory model.** Every value has one owner; references `&T` (shared) and `&mut T` (exclusive) are checked at compile time. References can be stored and returned, so the compiler tracks *lifetimes*, written `'a` when it can't guess. Since 2018 (non-lexical lifetimes, RFC 2094) a borrow lasts until its last use, not to the end of the block.

**Speed.** As fast as C++, with predictable costs: no hidden counting. Iterators and slices (`&[T]`, a pointer and a length) compile down to plain loops *(from memory)*.

**Syntax.** Braces, `let` and `let mut`, `fn`, expressions everywhere. Dense: `&mut`, `'a`, `::<>`, `impl Trait`.

**Errors.** `Result<T, E>` values and the `?` operator, which returns the error to the caller: the same "errors are values" idea as Caracal, with a mark on each line. Panics for bugs.

**Generics.** Traits, with a fast copy of the code for each type (monomorphisation), the same strategy as Caracal's silent generics. Fixed-size arrays as generic parameters (`[f32; N]`) came only with const generics in Rust 1.51, 2021 *(from memory)*.

**Arrays and numbers.** Slices are first-class; multi-dimensional arrays live in libraries (`ndarray`, `nalgebra`) *(from memory)*. No silent number conversion, as in Caracal.

**REPL.** None official; the community's evcxr runs in Jupyter *(from memory)*.

**What went wrong, by its own users' account:**

- **Compile times, above all.** The 2024 survey: "slow compilation was at the top of the list" of what hinders productivity. The 2025 compiler-performance survey (3,700+ answers): satisfaction 6 out of 10; 55% wait over ten seconds for a rebuild; and "about 45%" of people who stopped using Rust gave compile times as a reason. Incremental rebuilds after a small change were "by far the most common complaint".
- **Complexity.** In both the 2024 and 2025 surveys (about 7,000 answers each), a top worry is the language "becoming more and more complex".
- **The borrow checker for beginners.** The Rust team's 2026 interview study: beginners struggle; experts say the difficulty "goes away with experience".
- **The checker rejects correct code.** The 2026 roadmap "The Borrow Checker Within" works on four gaps: conditional borrows and *lending iterators* ("simply inexpressible without Polonius"), borrowing two fields of a struct at once (`&mut self` borrows all of it), structs that point into themselves, and lifetimes named after places to make errors readable.
- **Games in particular.** A two-person studio's account of three years (LogLog Games, 2024): "the borrow checker forces a refactor at the most inconvenient times"; lifetimes in types spread, so small changes cascade; slow incremental builds ("8 second to compile 1600 lines"); no hot reloading; ECS often used only to dodge the borrow checker, when generational arenas would do.

### What it means for Caracal

**What Caracal's design already avoids:**

- **Lifetime annotations, and lifetimes spreading through struct types:** a struct can't hold a borrow, so there is nothing to spread.
- **Most refactor-forcing errors:** a borrow can't outlive a call, so it can't block code far away.
- **Self-referential structs:** not expressible, and not needed, since structs use indices, `shared` or arenas, the workaround Rust users settle on.
- **Async colouring:** Caracal has no `async` yet.

**What it does not avoid by itself:**

- **Compile times.** Silent generics make a fast copy per type, exactly what makes Rust and C++ slow to build. The REPL, notebooks and games' tweak-and-rerun loop all need fast rebuilds: the planned fast debug back end and caching compiled copies matter.
- **Two borrows in one call.** `self.update(mut self.particles)` or `swap(mut a[i], mut a[j])` still conflict; Caracal needs a rule like Swift's law of exclusivity, and a split of an array into two halves. Rust's two-fields problem shows up here in a smaller form, only within one call's arguments.
- **Hot reloading.** A wish of game developers in every language; decided nowhere yet.
- **The views wall above:** if Caracal adds local views, it must also check they don't outlive their array, a small borrow checker after all, kept to one function.

---

## Sources

**Swift**

- [Ownership Manifesto (2017)](https://github.com/swiftlang/swift/blob/main/docs/OwnershipManifesto.md), "Limitations of shared values" and iteration by generators
- [Groff: a roadmap for performance predictability (Dec 2021)](https://forums.swift.org/t/a-roadmap-for-improving-swift-performance-predictability-arc-improvements-and-ownership-control/54206)
- [SE-0377 borrowing and consuming](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0377-parameter-ownership-modifiers.md); [SE-0390 non-copyable](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0390-noncopyable-structs-and-enums.md)
- [SE-0446 non-escapable](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0446-non-escapable.md); [SE-0447 Span](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0447-span-access-shared-contiguous-storage.md); [SE-0456 span properties](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0456-stdlib-span-properties.md); [SE-0467 MutableSpan](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0467-MutableSpan.md)
- [SE-0474 yielding accessors](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0474-yielding-accessors.md); [SE-0453 InlineArray](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0453-vector.md); [SE-0413 typed throws](https://github.com/swiftlang/swift-evolution/blob/main/proposals/0413-typed-throws.md)
- [Experimental lifetime dependencies in 6.2](https://forums.swift.org/t/experimental-support-for-lifetime-dependencies-in-swift-6-2-and-beyond/78638); [pitch #3: lifetime annotations (Feb 2026)](https://forums.swift.org/t/pitch-3-compile-time-lifetime-dependency-annotations/84968)
- Type checker: [SR-10161](https://bugs.swift.org/browse/SR-10161), [SR-10229](https://bugs.swift.org/browse/SR-10229), [forums: replacing the type checker](https://forums.swift.org/t/replacing-the-type-checker/79518)
- [Swift for TensorFlow repository (archived)](https://github.com/tensorflow/swift)

**Hylo**

- [hylo-lang.org](https://hylo-lang.org/); [tour: subscripts](https://docs.hylo-lang.org/language-tour/subscripts); [tour: bindings](https://docs.hylo-lang.org/language-tour/bindings)
- [Remote parts design note (2022)](https://github.com/val-lang/val/blob/8d4dadc3ecb3d8f098a4e4f12139eb8bcd3950e4/Docs/RemoteParts.md); [Scattered Thoughts: ruminating about mutable value semantics](https://www.scattered-thoughts.net/writing/ruminating-about-mutable-value-semantics)

**Rust**

- [RFC 2094, non-lexical lifetimes](https://rust-lang.github.io/rfcs/2094-nll.html)
- [2024 State of Rust survey](https://blog.rust-lang.org/2025/02/13/2024-State-Of-Rust-Survey-results/); [2025 State of Rust survey](https://blog.rust-lang.org/2026/03/02/2025-State-Of-Rust-Survey-results)
- [Compiler performance survey 2025 results](https://blog.rust-lang.org/2025/09/10/rust-compiler-performance-survey-2025-results)
- [What we heard about Rust's challenges (Mar 2026)](https://blog.rust-lang.org/2026/03/20/rust-challenges)
- [The Borrow Checker Within, 2026 roadmap](https://goals.rust-lang.org/2026/roadmap-borrow-checker-within.html)
- [LogLog Games: leaving Rust gamedev after 3 years (Apr 2024)](https://loglog.games/blog/leaving-rust-gamedev/)
