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
