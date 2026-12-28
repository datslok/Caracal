# Index checks

Part of [Caracal's design](../DESIGN.md). Every index is checked: `xs[5]` in a list of 5 stops the program with the index, the length and the place ([lists](lists.md), [errors](errors.md)).

- **Before a loop the program asks once whether every index in it will fit** (the user's go, Dec 28 2026). If so, a copy of the loop without checks runs; if not, the loop runs with every check, so an error comes at the same place, with the same message, after the same output:

  ```
  for i in 0 ..< a.len() do a[i] = a[i] + b[i]     # asked once: is b as long as a?
  ```

  Nothing new is written for it. **Why:** the drum took twice C++'s time with the checks in and as long as C++ with this ([measured](../research/CHECKS_COST.md)), and the checks stay. **What it costs:** a second copy of each such loop, 1.5 KB in the drum's program, and some time to compile it.
  - **Innermost loops only, and only those with a check LLVM can't take out itself.** The cost grows with those loops, not with the program.
  - **Two settings:** `checkLoopsAhead` turns it off, `largestLoopCopied` says how large a loop is copied.
  - Left out: overflow checks, as no loop of the benchmark loses by them; loops that print or grow a list may keep some checks, as a length could change on the way.
