# Plain names for elements and fields

Part of [Caracal's design](../DESIGN.md): what `first := ships[0]` gives once `ships[0]` changes. What naming an element is, and `mut`: [memory](memory.md). Research: [READING_THROUGH_NAMES.md](../research/READING_THROUGH_NAMES.md).

- **Rule (the user's, Dec 21 2026): a plain name keeps its value.** A small element is copied, a big one only looked at, and changing what a plain name looks at while the name is still used is an error:

  ```
  first := ships[0]
  ships[0].fuel = 99     # error where a Ship holds a list: `first` still looks at `ships[0]`
  print(first.fuel)
  ```

  The old value is `first := ships[0].copy()`, the live one `first := mut ships[0]`. Where a `Ship` is small nothing changes: `first.fuel` is the old number.

  **Why:** the line gave the old number while a `Ship` was small and the new one once it held a list, so adding a field changed what other lines print, with no message. That is one line quietly meaning two things ([errors](errors.md)). Calls had the rule already: a big value looked at by a call can't be changed by a later argument of it ([parameters](parameters.md)). It costs nothing while running, as reading still copies nothing big. Weighed: kept as it was and taught, nothing ever refused, but the trap stays, in generic functions too. Left out: small names live too, as `old := u[i]` would change under its user; and a silent copy when needed, Nim's way, which breaks [the rule that big values copy only with `.copy()`](memory.md).
- **What it changes:** the path rule of Dec 11 let the numbers inside a look change; through a plain name they no longer may. The rule of Dec 14 stays, as both names say `mut`: two `mut` names may be one ship, and only calls are checked.
- **Not built yet,** but for its first step, `.copy()` on every value.

## Still open

- **`ships[i]` beside `ships[j]`,** which may be one ship. Refusing it because it might be would be babysitting, and letting it through is the two meanings again, so what the rule leaves is a check while running, as calls have ([parameters](parameters.md)): a comparison, only where a big one is still used after the change. Measured in the particle box before it is decided.
- **A word for a live name that only reads.** `first := mut ships[0]` says "I will change this", also when nothing does, so the line doesn't say what it does. The testers' `look ships[0]` is one answer, as `look` is already a word in return types. Until it is decided, `mut` is the only way.
- **How deep:** whether changing `ships[0].crew` counts while only `first.fuel` is read.
- **Loops:** `for ship in ships do`, where `ships[i]` changes inside.
- **Windows:** `part := u[1 .. 3]` is a plain name too, and always live, so it never means two things; whether it stays so.
