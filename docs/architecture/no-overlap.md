# What a function is given never overlaps

Covers: `tests/no_overlap_test.cpp`

A function changing one thing and reading another used to make LLVM read the second again after every change, as for all it knew the two were one. The overlap rule ([parameters](../design/parameters.md)) says they never are, so the compiler now tells LLVM ([what it gains](../research/NO_OVERLAP.md)).

- **`noalias` on every parameter given by its address** (`declareFunctions`, `src/lower/lower.cpp`; which ones, `Types::isByAddress`): a `mut` one, a large struct or tuple only looked at, and one that may be given back by its place. While the function runs, what it changes through one of them is reached through no other.
- **Why it holds:** two that may be one are refused while compiling or compared before the call (`checkApart`, [methods.md](methods.md)). A small value given beside what it is part of is copied first ([large-structs.md](large-structs.md)). Two only looked at may be one, as nothing is changed through either.
- **A function value** keeps a copy of a struct it uses, and can't keep a list yet, so nothing it reaches changes with a `mut` input. Both that and `shared` must hold to the promise when built (ROADMAP.md).
- **Not a list's elements:** the promise is for a list's address, length and room, which are what a `mut` list is given by. LLVM doesn't count an address read from memory as reached through the parameter.
- **A wrong promise is a wrong program,** with nothing told: a new way to give a function something by its address must keep the overlap rule, or leave the mark off.
- **Within one list** LLVM sees much by itself: two elements lie a whole number of structs apart, so one's `a` is never another's `b`. The mark helps with the same field of both, and with things from two lists.
- **Cost:** a mark for each such parameter, nothing while running.

**The tests:** two optimise a program and count the numbers read in a loop, which are fewer with the mark. The others run calls given one thing twice, however structs are passed, at `-O0` and `-O2`, compared with Python.
