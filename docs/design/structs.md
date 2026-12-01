# Structs, methods and interfaces

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

Caracal is object-oriented, with objects and methods, but has **no inheritance**. (The user first picked classes with inheritance, then reopened it and chose this.)

```
Circle := struct
    radius: f64
    position: Vec2

    area(self) := pi * self.radius^2
    moveBy(self: mut, d: Vec2) := self.position += d

HasArea := interface
    area(self) -> f64

c := Circle(radius = 2, position = Vec2(0, 0))
c.moveBy(Vec2(1, 0))
```

- **Structs are values,** packed side by side in a list.
- **Interfaces** say what a type can do; any struct with the right methods can be used where the interface is asked for. A struct can keep several interfaces at once.
- **Reuse by embedding:** `use Body` inside a struct lends it `Body`'s fields and methods (Go's embedding).
- **Explicit `self`,** as in Python. For cleaner formulas, unpack first: `r := self.radius`.
- **Rule (the user's): `private` hides a field or a method; both are public unless they say so.**

  ```
  Account := struct
      private balance: f64
      private logChange(self, amount: f64) := ...   # a helper only Account uses
      deposit(self: mut, amount: f64) :=
          self.balance += amount
          self.logChange(amount)

  acct.balance = 1000000    # error: balance is private
  acct.logChange(5)         # error: logChange is private
  ```

  A private field or method can be used only in its struct's file, which is its [module](modules.md). **Why:** the code that uses the field stays clean (`self.balance`, not Python's `self._balance`), as in C++, Java and Swift; public by default keeps the Python feel; one keyword for fields and methods means one rule to learn, and a struct shows the outside only what's meant to be used.

**Why no inheritance:** inheritance is best at "this is a kind of that"; interfaces are best at "this can do that", which is what games and simulations mostly ask. A `FlyingEnemy` is simply both `Flies` and `Enemy`, with no single parent to choose. It's also how Mewton's ECS and Whisker's driver tables already work.

## Reflection while compiling

**Rule (the user's): code can loop over a struct's fields, and the compiler unrolls the loop while compiling.**

```
save(thing, file) :=
    for field in fieldsOf(thing):
        file.write(field.name, field.value)

save(settings, file)      # works for any struct
```

- **No cost while running:** the result is exactly the hand-written version, one line per field.
- **Not Python's and Java's reflection while running**: that would make every struct carry a description of itself in memory and look fields up slowly, a hidden cost.

**Why:** saving, printing, hashing and settings menus are written once for every struct, and never forget a field that was added later. Zig and C++26 do this; Jai too, though it also keeps type information in the running program.

**Kept after the research (the user's choice, Dec 1 2026): no opt-in run-time table either.** Odin's creator argues one table per type grows more slowly than compile-time copies, which cost compile time and program size with many structs ([Odin, Jai and Zig](../research/COMPARE_ODIN_JAI_ZIG.md)). Running speed is the same either way, and a marked opt-in table could be added later without breaking any code, so it waits until a real inspector panel needs it.
