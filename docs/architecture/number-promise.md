# The number promise

Covers: `tests/number_promise_test.cpp`

A list is three numbers: where its elements lie, how many there are, and room for how many. A loop that writes numbers used to make LLVM read them all again at every step, as for all it knew one of the writes had landed on a list's address. No line of Caracal can do that, so the compiler now says so ([what it gains](../research/CHECKS_COST.md)).

- **Two kinds of memory:** numbers and bools are one, lists' addresses, lengths and rooms the other. Writing one never changes the other. LLVM's form of it is TBAA metadata, C++'s strict aliasing ([LangRef](https://llvm.org/docs/LangRef.html#tbaa-metadata)).
- **Decided by type, in one place:** `Types::promise` (`src/lower/types.h`). A list has the lists' mark, a type with no list in it the numbers', and a struct or tuple holding both has none, as copying it whole writes both kinds.
- **Put on by `BodyLowerer`'s `load` and `store`,** and `loadListPart` and `storeListPart` for one of a list's three numbers. Copies of whole elements (`memcpy`, `memmove`) have it too. A read or write made any other way has no mark, and LLVM stays careful with it: forgetting one costs speed, never a right answer.
- **A block used again for another type is safe:** what were numbers may become a list's address once a freed block is handed out again. In between lie the calls that freed and gave it, and the heap's functions are finished machine code, which LLVM can't look into, so it moves nothing past them. **If the heap is ever given to LLVM as bitcode, this has to be thought through again.**
- **The runtime's own C++** has marks from Clang under another root, and LLVM promises nothing between two roots, so it may read and write what the program made.
- **What it doesn't do:** where an index check stands before a row's first use, LLVM may not read the row's address ahead of the loop, as the program might have stopped before it. The drum still reads some of its rows at each point for that. The next step, one test in front of the loop, takes those checks away.
- **Cost:** a mark for each read and write lowered, a type's own found from what the type table already knows.

**The tests:** one optimises a program and counts the list addresses read in loops that change only numbers, which must be none. The others run programs that change numbers and lists together, compared with Python. A struct with both, promised to be only numbers, was missed by every one of them until `aStructSwappedIsReadAgain`: a swap writes structs whole with no call between, where replacing one frees its old list first and so hides the mistake.
