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
- **Field order:** Swift keeps the written order ([TypeLayout](https://github.com/swiftlang/swift/blob/main/docs/ABI/TypeLayout.rst)), as C must. Rust promises none unless `repr(C)` ([layout](https://doc.rust-lang.org/reference/type-layout.html#the-rust-representation)), Zig none unless `extern` ([docs](https://ziglang.org/documentation/master/#struct)). `(u8, f64, u8)` takes 24 bytes as written, 16 sorted by size.
- **Comparing:** field by field, never `memcmp`: padding holds anything, `0.0 == -0.0`, and `nan != nan`.
