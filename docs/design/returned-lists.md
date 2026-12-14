# Lists given back by functions

Part of [Caracal's design](../DESIGN.md). What a function gives back when it is big, a list or a value holding one; what "big", a move and a look are: [memory](memory.md). Research: [RETURNED_LISTS.md](../research/RETURNED_LISTS.md).

- **Rule (the user's, Dec 14 2026): a function may give back one of the big values it was given, as a look.** Nothing is copied:

  ```
  longest(a, b) := if len(a) > len(b) then a else b

  best := longest(monday, tuesday)     # looks at one of them
  print(best)                          # fine
  best.append(5.0)                     # error: best only looks at monday or tuesday
  monday.append(5.0)                   # error if best is used further down
  ```

  Both lists can't change size until `best`'s last use, as the compiler can't know which was picked. A list of your own is `longest(monday, tuesday).copy()`. **Why:** it is what `row := grid[0]` does, reading being the common case and costing nothing, and the same `if` written without a function. It loosens "a borrow never outlives the function it's made in" for what the caller gave. Weighed: an error until the function says `.copy()`, so a list from a function is always yours to change, but a copy paid even to read (Swift's way); a silent copy was out, as big values are [never copied so](memory.md).
- **Rule (the user's, Dec 14 2026): a written return type says when the result is a look,** `-> look List[f64]`; with no type written, the compiler works it out:

  ```
  longest(a, b) := if len(a) > len(b) then a else b                                      # worked out
  longest(a: List[f64], b: List[f64]) -> look List[f64] := if len(a) > len(b) then a else b
  doubled(a: List[f64]) -> List[f64] := ...                # always a list of the caller's own
  ```

  So `doubled` giving back `a` itself is an error inside `doubled`. `look` becomes a keyword. **Why:** the first line says the whole promise, as with [`keep`](parameters.md): a change inside a function can't break its callers in silence, and an interface has no body to read. Weighed: `-> List[f64]` for both, nothing new to learn, but the first line doesn't say whether the list is yours, and the mistake then shows in another file. Asking for the word on every function would stop the one-liner above.
