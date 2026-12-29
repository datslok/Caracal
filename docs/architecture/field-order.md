# Where fields lie in memory

Covers: `src/lower/field_order.h`, `src/lower/field_order.cpp`, `tests/field_order_test.cpp`

A struct's fields, and a tuple's parts, lie sorted in memory where that makes it smaller ([decided](../design/structs.md), [measured](../research/STRUCTS_IN_LLVM.md)). Nothing in Caracal shows it: everything else in the compiler counts the parts as they are written.

- **One place decides the order:** `orderInMemory` takes the parts' LLVM types and gives the order they lie in. Those asking for the widest boundary come first, so gaps are left only at the end; those asking for the same one stay as written. If that saves no bytes, all of them do.
- **One place turns a part into its field:** `Types` works a type's order out once, with its LLVM type, and keeps which field each part is. Lowering asks `Types::partAt` for a part's address and `Types::field` for a part of a value in registers. **A part's own number never goes to LLVM:** it would read another field, with no error.
- **A struct inside another** is one field, sorted inside by itself.
- **A sorted struct may stop being large** ([large-structs.md](large-structs.md)), as the limit counts its bytes with the gaps: 48 bytes sorted into 32 go in registers.
- **For the GPU and C later:** a struct whose fields must lie exactly so gets its order from `orderInMemory` too, told which by a word on the struct. If their rules want gaps of their own, those become fields that no part is, which `Types::field` already allows for.
- **Lists' three numbers, intervals and ranges** have fixed fields of their own (`Types::made`), never sorted.
- **Cost:** a sort for each kind of struct or tuple a program uses, nothing as it runs.
