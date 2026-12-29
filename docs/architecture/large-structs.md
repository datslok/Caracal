# Large structs in the compiler

Covers: `src/lower/types.h`, `src/lower/types.cpp`, `src/lower/large_values.h`, `src/lower/large_values.cpp`, `tests/large_struct_test.cpp`

How a large tuple or struct is passed, given back and copied. Nothing in Caracal shows it: a program prints the same whatever the limits. The research: [OWNERSHIP.md](../research/OWNERSHIP.md), section 4, and [structs in LLVM](../research/STRUCTS_IN_LLVM.md).

- **Large** is past 32 bytes (`largestValueBytes`) or 8 numbers (`largestValueNumbers`), both settings. Below, a value is LLVM's own, its numbers in registers. `Types` works each type out once, so a struct's fields aren't walked at every instruction.
- **A large value is an address.** Reading a variable or a part of one gives where it lies; a call hands that on, so a look costs the same whatever the size. A copy into a variable is one `llvm.memcpy`.
- **A read is a copy only when it must be** (`findLargeValues`): when the same part of the variable changes between the read and the value's last use, as in `f(world, change(world))`, or through a `mut` parameter of the very call that looks at it, `w.take(w.first)`. Another part changing copies nothing. The checker has already put the reads in the order the line is written ([methods.md](methods.md)).
- **One read from a list is its place in the list's block,** copied only if the list changes before its last use: through a look, by `xs[i] = v`, by writing or filling a window into it, named or not, by a move or an `=` of the list, as in `xs, big = ys, ys[0]`, by giving a field a new list or moving its list out, by a trade of places or slices (`tradePlaces`, `tradeWindows`), by taking elements out (`removeFromList`, `moveElementDown`, `cutList`), or by `append`, whose growing frees the block before the new element is written, so `ps.append(ps[0])` copies first. Which element changes is known only as the program runs, so any change counts, anywhere in a list of lists (`variableOf`).
- **What an instruction takes** is named once for each, in `eachOperand` (`src/program/operands.h`); one left out would end its value's place too early.
- **A large result goes to a place the caller gives** (`sret`, the first parameter), always a fresh one, then is copied to its variable: `w = turned(w)` never writes over what `turned` still reads, Zig's trap.
- **One given back by where it lies,** a struct holding lists that a function was given, is neither: its address comes back ([returned-lists.md](returned-lists.md)).
- **Places end** (`newPlace`, `endPlaces`): each large value made has a slot in the frame, marked for LLVM as free again after its last use; a part keeps the whole it lies in.
- **The data layout is set before lowering** (`lowerProgram`), as a struct's size depends on it.

## Why 32 bytes and 8 numbers

Measured Dec 8 2026 on calls LLVM can't inline (a function calling itself), in ms. Inlined calls run alike either way.

| | By address | As numbers |
|---|---|---|
| Looked at, 24 / 32 bytes | 59 / 71 | 58 / 59 |
| Looked at, 40 / 64 / 320 bytes | 71 / 71 / 71 | 119 / 146 / 636 |
| Two looked at, 24 / 32 / 64 bytes each | 59 / 59 / 61 | 93 / 134 / 343 |
| Given back, 24 / 32 bytes | 98 / 77 | 21 / 25 |
| Given back, 40 / 64 / 320 bytes | 62 / 43 / 15 | 52 / 37 / 53 |
| Given back, 8 / 16 / 32 `u8`s | 36 / 20 / 14 | 36 / 38 / 38 |
| Building 200 functions taking and giving one of 320 / 1600 bytes | 130 / 350 | 477 / 72,054 |

- **The limit weighs both ways:** up to 32 bytes (`Vec3`, `Vec4`, a quaternion) giving back as numbers is 3 to 4 times as fast, which is what vector maths does most.
- **What it gives up:** two 32-byte structs looked at by a function too big to inline cost about 1 ns more a call than by address.
