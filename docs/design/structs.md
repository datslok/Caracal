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
- **Reuse by embedding:** `use Body` inside a struct lends it `Body`'s fields and methods (Go's embedding *(from memory)*).
- **Explicit `self`,** as in Python. For cleaner formulas, unpack first: `r := self.radius`.
- **Rule (the user's): `private` hides a field; fields are public unless they say so.**

  ```
  Account := struct
      private balance: f64
      deposit(self: mut, amount: f64) := self.balance += amount

  acct.balance = 1000000    # error: balance is private
  ```

  A private field can be used only in its struct's file (how that fits with modules is decided with modules). **Why:** the code that uses the field stays clean (`self.balance`, not Python's `self._balance`), as in C++, Java and Swift *(from memory)*; public by default keeps the Python feel.

**Why no inheritance:** inheritance is best at "this is a kind of that"; interfaces are best at "this can do that", which is what games and simulations mostly ask. A `FlyingEnemy` is simply both `Flies` and `Enemy`, with no single parent to choose. It's also how Mewton's ECS and Whisker's driver tables already work.
