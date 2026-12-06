# True and false: how other languages spell them

For the roadmap step "`true` and `false` built in, printed, and their type's spelling" (phase 3). Until decided, the checker's type is `Type::boolean`, its messages say "true or false", and the values can't be written ([names](../design/names.md)).

## The type's name and the values

| Language | Type | Values | Its numbers |
|---|---|---|---|
| Python | `bool` | `True`, `False` | `int`, `float` *(from memory)* |
| Mojo | `Bool` | `True`, `False` | `Int`, `Float64` ([Mojo's Bool](https://docs.modular.com/mojo/std/builtin/bool/Bool)) |
| Julia | `Bool` | `true`, `false` | `Int64`, `Float64` ([Exercism's Julia track](https://exercism.org/tracks/julia/concepts/booleans)) |
| Swift | `Bool` | `true`, `false` | `Int`, `Double` ([Bool.swift](https://sources.debian.org/src/swiftlang/6.0.3-2/swift/stdlib/public/core/Bool.swift)) |
| Rust | `bool` | `true`, `false` | `i64`, `f64` ([Rust reference](https://doc.rust-lang.org/reference/types/boolean.html)) |
| Odin | `bool`, also `b8` `b16` `b32` `b64` | `true`, `false` | `i64`, `f64` ([Odin wiki](https://github.com/odin-lang/Odin/wiki/Core-Library/82d7d77cbda32b1c3f2cf1af3cec36fa0756e611), [Odin's data types](https://brianwill.github.io/languages/odin/odin_data_types.html)) |
| Zig, Jai, Nim, Go, C++ | `bool` | `true`, `false` | lowercase *(from memory)* |

- **The pattern:** a language whose number types are lowercase (`i64`) spells its boolean lowercase (`bool`); one whose numbers are capitalized (`Int64`) capitalizes it (`Bool`). Python is the odd one: lowercase `bool`, capitalized values.
- **Capitalized values look like types** under a PascalCase-for-types rule (Caracal's, [names](../design/names.md)): `True` reads as a type's name. Swift kept lowercase values for the same reason: early enum cases would have made them `.True`, `.False` ([Swift forums](https://forums.swift.org/t/why-is-bool-implemented-as-a-struct-instead-of-as-an-enum/23250)).
- **Odin's `b8` … `b64`** exist for C's APIs that pass a boolean as a 32-bit int; Odin's own code uses `bool` ([tutorial](https://brianwill.github.io/languages/odin/odin_data_types.html)). Caracal's C calls are undecided (DESIGN.md "Still open").

## Printing

- Python prints `True`; Rust, Swift and Julia print `true`, each as its values are written *(from memory)*.
- **Julia's surprise:** `Bool` is a number there (`Bool <: Integer`, `true == 1`), so some containers print `1` and `0` ([Julia discourse](https://discourse.julialang.org/t/why-are-booleans-printed-as-numbers/117164)). Caracal keeps true or false apart from numbers (conditions take only true or false, [syntax](../design/syntax.md)), so printing stays as written.

## In LLVM

- **A value is an `i1`, memory an `i8`:** Clang keeps a bool `i1` in registers and `i8` in memory, `zext` on store and `trunc` on load ([clangir #480](https://github.com/llvm/clangir/issues/480), [Clang's bool-init test](https://llvm.googlesource.com/llvm-project/clang/+/refs/heads/main/test/CodeGen/bool-init.c)). Storing an `i1` directly leaves 7 undefined bits that a `memcpy` copies ([nac3's fix](https://git.m-labs.hk/M-Labs/nac3/src/commit/31dcd2dde9ac088adfadec4b8ddc844276306c55/nac3core)); Zig moved to `i8` in memory for this ([Zig PR 36276](https://codeberg.org/ziglang/zig/pulls/36276)).
- **Returned as `zeroext i1`** by Clang ([LLVM bug 51163](https://lists.llvm.org/pipermail/llvm-bugs/2021-July/093737.html)).
- **Any byte but 0 or 1 is undefined** in Clang's bool, which adds range metadata on loads; `-fno-strict-bool` turns that off ([LLVM commit 5659f86a](https://app.semanticdiff.com/gh/llvm/llvm-project/commit/5659f86af5ab6b1c32d7923390ca926cf09dc381)). Caracal makes its bools itself, so only 0 and 1 are ever stored.
