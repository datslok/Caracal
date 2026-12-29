# Structs in LLVM

How structs, borrows and copies are told to LLVM: the last part of [ownership in detail](OWNERSHIP.md), checked Dec 8 2026 with it; *(from memory)* marks what wasn't re-read. What was built: [large structs](../architecture/large-structs.md).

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
- **Field order:** Swift keeps the written order ([TypeLayout](https://github.com/swiftlang/swift/blob/main/docs/ABI/TypeLayout.rst)), as C must. Rust promises none unless `repr(C)` ([layout](https://doc.rust-lang.org/reference/type-layout.html#the-rust-representation)), Zig none unless `extern` ([docs](https://ziglang.org/documentation/master/#struct)). `(u8, f64, u8)` takes 24 bytes as written, 16 sorted by size. More, and what it's worth: the last section.
- **Comparing:** field by field, never `memcmp`: padding holds anything, `0.0 == -0.0`, and `nan != nan`.

## Field order: sizes and times (Dec 29 2026)

- **Who sorts:** Rust, "The ordering does not have to be the same as the order in which the fields are specified", `repr(C)` keeping it ([layout](https://doc.rust-lang.org/reference/type-layout.html)). C#'s runtime may (`Auto`), but its compiler asks for the written order for structs ([LayoutKind](https://learn.microsoft.com/en-us/dotnet/api/system.runtime.interopservices.layoutkind)). Swift lays fields "in var declaration order" ([TypeLayout](https://github.com/swiftlang/swift/blob/main/docs/ABI/TypeLayout.rst)). Mojo's manual promises nothing ([structs](https://mojolang.org/docs/manual/structs/)).
- **Go has a lint for it, `fieldalignment`,** left out of its standard checks: what it finds "very rarely indicate a significant problem", and "the most compact order is not always the most efficient" ([fieldalignment](https://pkg.go.dev/golang.org/x/tools/go/analysis/passes/fieldalignment)). So no warning in Caracal.
- **Rust's change had none of its gains measured** on its page, and broke code that counted on the order ([PR 37429](https://github.com/rust-lang/rust/pull/37429)). Caracal has no such code: nothing in it can see where a field lies.

Timed on the laptop, both orders written by hand in Caracal, best of 5, ns an element. `Enemy` is `alive: bool, x: f64, y: f64, team: u8, speed: f64, health: i32, angry: bool, target: i64`: 56 bytes as written, 40 sorted. The other has its busy fields first, then 14 cold `f64`s and a `bool`: 144 and 136 bytes, the sort moving two busy fields to the far end. Each step reads four fields and changes one of them.

| Elements | `Enemy`, written / sorted | Busy fields first, written / sorted |
|---|---|---|
| 300, in order | 0.51 / 0.52 | 0.56 / 0.55 |
| 300, jumping around | 2.18 / 2.27 | 2.29 / 2.26 |
| 10,000, in order | 0.75 / 0.67 | 1.43 / 1.36 |
| 10,000, jumping | 2.29 / 2.47 | 2.81 / 2.62 |
| 1,000,000, in order | 5.50 / 4.07 | 11.98 / 10.48 |
| 1,000,000, jumping | 17.91 / 15.10 | 20.88 / 23.18 |

- **Sorting pays once the list is past the cache,** up to 35%, and costs 11% in the one case made to be bad for it. On small lists jumped around in, the sorted `Enemy` is 4 to 8% slower, and was again once the compiler sorted; why wasn't looked at.
- **Built, both ways of writing it take the sorted one's time:** within 3%, but for one row at 6%.
- **No struct in `examples/` changes size,** their fields being nearly all 8 bytes.
