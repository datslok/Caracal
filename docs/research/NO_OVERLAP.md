# Telling LLVM what can't overlap

Research for phase 4's step on `noalias` (ROADMAP.md), Dec 29 2026, on the laptop. Built: by name ([no-overlap.md](../architecture/no-overlap.md)) and by number type ([number-promise.md](../architecture/number-promise.md)). What the attribute is among the others: [STRUCTS_IN_LLVM.md](STRUCTS_IN_LLVM.md).

When a loop writes to one place and reads another, LLVM must know they are apart before it may read once instead of every round, or work on several numbers at once. Caracal's rules often know; this is about saying so.

## What can be promised

- **By name, `noalias` on a parameter.** Memory reached through it and changed during the call is reached no other way: "If there are other accesses not based on the argument or return value, the behavior is undefined" ([LangRef](https://llvm.org/docs/LangRef.html#noalias)). The overlap rule ([parameters](../design/parameters.md)) promises that of what a function is given by address.
- **It stops at a list's three numbers.** The rules for "based on" name address arithmetic and casts, not an address read from memory ([LangRef](https://llvm.org/docs/LangRef.html#pointeraliasing)). A `mut` list is given by the address of its address, length and room, so its elements are outside the promise.
- **By number type.** A place holding an `f64` never holds an `i64`, so a write to one can't change the other. That is C++'s strict aliasing, LLVM's TBAA marks. Caracal had two kinds of mark, a list's three numbers and all other numbers; this splits the second by type, with a whole struct or tuple meeting all of them.
- **By list,** each list's elements marked as its own (`alias.scope`). Not true for a whole function: after `u, v = v, u` in a loop, `u`'s elements lie where `v`'s did a round before.

## What each gains

A trial compiler, never committed, best of 7 rounds, in ms. Every program printed the same in every column.

| Loop | Now | By name | By number type | By list |
|---|---|---|---|---|
| `v[i] += 0.5 * u[order[k]][i]`, `order` whole numbers | 199 | 196 | **58** | 55 |
| Two `mut` structs, `a.vx += (b.x - a.x) * 0.001` and five more such lines | 787 | **355** | 786 | 360 |
| One list into another, 1000 long | 133 | 131 | 136 | 138 |
| The same, 8 long | 178 | 179 | 175 | 172 |
| `counts[bin[i]] += 1.0` | 138 | 137 | 138 | 137 |
| A sum kept in a struct while a list is read | 343 | 342 | 343 | 346 |
| Matrices, `c[i][j] += a[i][k] * b[k][j]` | 90 | 90 | 90 | 102 |

- **The benchmark's ten rows** are as they were, within 5%, with any of the three.
- **By number type, once built** (best of 9): the first loop 193 to 56 ms, the seven others and the benchmark's ten rows within 3%, but for one list into another, 1000 long, 161 to 149, not looked into.
- **By list adds nothing** the other two don't give in these loops, and is the unsafe one.
- **Particles in columns, six lists of numbers, seemed 14% slower by name.** They aren't: timed again it was level, and the two programs' machine code differs only in the length of the file's name. A single difference of that size on the laptop says nothing.
- **Why the plain list loops don't gain:** *(inferred)* LLVM compares the lists' addresses once before the loop, which costs too little to see.
- **Compile time** by name, once built: LLVM's part of five examples within 3% of before, best of 15.

## Tried for wrong answers

Each at `-O0` and `-O2` without, and at `-O2` and `-O3` with both promises, all the same:

- a large struct from a list given beside that list, and one element given twice, `pull(all[i], all[i])`: small values are copied first, as the overlap rule says;
- two `mut` structs trading places inside the function, and two lists trading in a loop;
- blocks freed and used again for another number type.

## Where the promise could break later

- **A function used on the spot that looks at a list** ([function-values](../design/function-values.md), before sorting): in `apply(i => xs[i], xs)`, with the second input `mut`, the function sees `xs` another way. Refused today, as such a function can't keep a list yet. A large struct is copied into the function (run), so it is safe.
- **`shared`:** two names of one object. Its places can't have the promise by name, as Rust leaves it off where changes from elsewhere are allowed.
- **Reading a number's bits as another type,** if Caracal ever has it, must go through a copy, not through the same place.

## How others do it

- **Rust:** `noalias` on `&mut T`, and on `&T` without inner changes ([abi.rs](https://github.com/rust-lang/rust/blob/main/compiler/rustc_ty_utils/src/abi.rs)). It was off for years over LLVM's own bugs: with unwinding ([31545](https://github.com/rust-lang/rust/pull/31545)), with unrolled loops ([54878](https://github.com/rust-lang/rust/issues/54878)) and with inlining ([84958](https://github.com/rust-lang/rust/issues/84958)). It is on by default since LLVM 12 ([82834](https://github.com/rust-lang/rust/pull/82834)). So tests must run whole programs, not only look for the mark.
- **Swift:** `noalias` on `inout`: "Thanks to exclusivity checking, it is not possible to alias inouts except those that are inout_aliasable" ([GenCall.cpp](https://github.com/swiftlang/swift/blob/main/lib/IRGen/GenCall.cpp)). A post of 2015 saying it doesn't is out of date.
- **C++:** by type, `-fstrict-aliasing`. In GCC it is among the flags `-O2` turns on ([GCC](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html)). Clang has it on by default, but not on Windows' MSVC platforms ([Clang](https://clang.llvm.org/docs/UsersManual.html)); from which `-O` level wasn't found. By name only with `__restrict`, an extension.
- **LLVM keeps the promise when it inlines a call,** turning each such parameter into scopes of its own for that call ([InlineFunction.cpp](https://github.com/llvm/llvm-project/blob/main/llvm/lib/Transforms/Utils/InlineFunction.cpp)).
- **Mojo:** not found.
