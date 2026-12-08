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

- **Rule (the user's, Dec 8 2026): a field and a method never share a name.** With a field `area`, a method `area(self)` is an error, "`Circle` already has a field `area`".

  **Why:** things that aren't the same shouldn't have the same name; names should be descriptive (the user's reason). And brackets forgotten in `c.area()` give an error, not a different number. Go and Zig do the same. Allowing it, the brackets telling them apart (Rust), was weighed: a stored value and the method giving it could share the natural name, but a forgotten `()` would silently read the stored one, and `c.area()` would mean either once a field can hold a function. Allowing it later breaks no program ([research](../research/STRUCTS.md)).
- **As built** (told to the user, Dec 8 2026): `self` is always the first parameter and needs no type; fields and methods may come in any order; a struct needs at least one field.

**Why no inheritance:** inheritance is best at "this is a kind of that"; interfaces are best at "this can do that", which is what games and simulations mostly ask. A `FlyingEnemy` is simply both `Flies` and `Enemy`, with no single parent to choose. It's also how Mewton's ECS and Whisker's driver tables already work.

## Building one

**Rule (the user's, Dec 8 2026): building a struct follows a function call's rules:** `Particle(mass = 2.0, charge = 0.5)` or `Particle(2.0, 0.5)`, in the order the fields are written. Leaving out a field without a default is an error, "`charge` is missing", never a silent zero; a field may have a default, `charge: f64 = 0.0`, under the [rules for parameters](functions.md).

**Why:** one rule for functions and structs, and `Vec2(1, 2)` stays short; names are there whenever they help. Python and Mojo do the same. Names required unless the struct is marked (near Swift's and Nim's always) was weighed: mass and charge can't be mixed up silently, nor change meaning when the struct's lines are swapped, but it needs a mark for types like `Vec2`, and functions would still allow the same mix-up ([research](../research/STRUCTS.md)).

## Printing and `==`

**Every struct prints by itself, as it is written** (told to the user with the rule below, Dec 8 2026): `Particle(mass = 2.0, charge = 0.5)`, so it can be pasted back, as a [tuple](tuples.md) can. Whether private fields show is still open.

**Rule (the user's, Dec 8 2026): `==` works on every struct by itself, field by field;** one written by hand, `(a: Account) == (b: Account) := a.number == b.number`, is used instead. `!=` always follows from `==`.

**Why:** two vectors are equal when their components are, as in maths and as tuples already compare; there is nothing to write, and it never forgets a field added later. Python's dataclasses and Nim do the same. Asking for it (Swift, Rust) was weighed: `==` exists only where someone thought about what "equal" means, as two accounts with one balance aren't the same account, but nearly every struct would write it, and one written by hand goes quietly wrong when a field is added. A struct holding `nan` isn't equal to itself, as `nan` isn't ([research](../research/STRUCTS.md)).

## Operators on your own types

**Rule (the user's, Dec 8 2026): an operator may have several versions, picked by the types beside it; a function's name never does.** `v * 2` and `v * w` are two versions of `*`, while a second `area(...)` in a file is "`area` is already defined on line 3"; each shape has its own method, `c.area()` and `s.area()`.

**Why:** vectors need more than one `*`, while a function's name keeps meaning one thing, so a reader or an agent finds its one definition, an accidental second one is caught, and errors stay short. Versions of every function (Julia, C++) were weighed: `area(c)` reads like maths and anyone can teach `sqrt` a type of their own, but a reader must know `x`'s type to find the `area(x)` that runs, "none of the 9 versions of `area` fits" is a long error, and rules are needed for which wins when two fit. Moving to it later breaks no program; moving back would. One `*` asking the type inside itself was left out: a new type could join only by editing someone else's code ([research](../research/STRUCTS.md)).

**Rule (the user's, Dec 8 2026): an operator is defined the way it's used,** each side in brackets with its type:

```
(v: Vec2) * (k: f64) := Vec2(v.x * k, v.y * k)
(k: f64) * (v: Vec2) := v * k
(a: Vec2) + (b: Vec2) := Vec2(a.x + b.x, a.y + b.y)
-(v: Vec2) := Vec2(-v.x, -v.y)
```

- **Each order is its own line:** without the second, `3.0 * v` is an error whose help gives that line. Caracal never swaps the sides itself: for matrices AB isn't BA, and no language studied does it.

**Why:** it's how a maths book defines an operation, **v** · k ≔ (v₁k, v₂k), both sides alike, and the left side looks like the code that uses it. Weighed: inside the struct with `self`, `self * (k: f64) := …`, which keeps all a `Vec2` can do in one place but fills formulas with `self.`, and a matrix times a vector belongs to two structs; and the symbol as a function's name, `*(v: Vec2, k: f64) := …` (much as Julia and Swift), the shape of every other function but the least like maths. Against it: a new shape of definition, starting with a bracket ([research](../research/STRUCTS.md)).

**Rule (the user's, Dec 8 2026): `a += b` is always `a = a + b`,** and so for `-=`, `*=` and the rest; a type never defines its own.

**Why:** `+` is written once and `+=` comes free, and the two can never disagree. A `+=` of a type's own, `(a: mut Matrix) += (b: Matrix) := …`, was weighed: a huge matrix could add in place, with no second one built first, but someone could write one that doesn't match their `+`. Adding it later breaks no program, so it waits until big matrices exist and the gain can be measured ([research](../research/STRUCTS.md)).

**Rule (the user's, Dec 8 2026): a typed whole number meets a decimal in an operator of your own too,** as in `n * 0.5`: with `(v: Vec2) * (k: f64)` and `n := 3`, `v * n` takes `n` as `3.0`, for that sum only.

- **A version that fits as it is wins:** with one for `i64` too, `v * n` is that one.
- **Only an `f32` and an `f64` version:** an error, asking which. An `f32` never becomes an `f64`, as between numbers.

**Why:** 3**v** is fine in maths whether 3 is a count or a measurement, operators keep one rule, and `start + step * i` is everyday simulation code. It costs what a written `->` costs. Weighed: writing `v * (n -> f64)`, every conversion visible, but then `n * 0.5` works and `v * n` doesn't.

**As built** (told to the user, Dec 8 2026):

- **`+ - * / // % ^ ==` and `-v` can be defined,** one side at least a struct; `==` between two of one struct. `<` and `@` wait.
- **A written number takes the version's type:** `v * 2`.
- **A written number fitting two versions** takes the one for its own type, `2` an i64 and `2.0` an f64; if neither is that, it's an error.

## Fitting an interface

**Rule (the user's, Dec 8 2026): a struct with the right methods fits an interface, nothing written; it may also say so, and then it's checked at the struct.** A `Square` that says it is `HasArea` but spells its method `aera` is an error there, "`Square` implements `HasArea`, but has no `area`".

**Why:** scripts stay as light as Python, and a new interface fits structs already written, in other people's files too (Go); where it's written, a typo is caught at the struct, and a reader or an agent sees what the struct is for. All of it is checked while compiling, so it costs nothing at run time. Weighed: never written, one way only, but the typo shows only where the struct is used; and always written (Rust, Swift, and Mojo, which removed fitting by shape), where nothing fits by accident, but there is more to write and someone else's struct can't fit your interface without one more feature. Against it: two ways to write a struct, and a chance fit stays possible, a `Card` whose `draw()` draws from the deck fitting `Drawable`; rare, as the parameters and the result must match too ([research](../research/STRUCTS.md)).

**Rule (the user's, Dec 8 2026): a struct says it with `implements`, on a line of its own inside,** commas between several, or more lines:

```
Player := struct
    implements Drawable, Movable
    implements Saveable
    health: f64
```

**Why:** it stays readable however long the list grows, and sits beside `use Body`, a line of the same kind; Elixir's `@behaviour` is near it *(from memory)*. Weighed: `Player := struct(Drawable, Movable)`, which Python's readers know and brackets can split, but which there means inheritance; and `Player: Drawable, Movable := struct`, the `:` of `T: Ordered`, but only brackets join lines, so a long list couldn't be split, and `(A, B)` after a `:` is a tuple.

**Why `implements`:** it's descriptive and honest (the user's reason), Java, TypeScript and PHP use it for just this, and nobody wants it as a variable's name. Weighed: `fits`, shorter and plainer, but a name for curve fits; `is`, the shortest, but Python's "the same object", and `is HasArea` reads badly; `promises`, but JavaScript's are something else.

**Rule (the user's, Dec 8 2026): in an interface, `ThisType` is the type that fits it,** the same one everywhere it stands; an interface may ask for operators, written as they are defined:

```
Ordered := interface
    (a: ThisType) < (b: ThisType) -> bool

Shape := interface
    area(self) -> f64
    flipped(self) -> ThisType       # a Circle flipped is a Circle
```

For `Mass`, `Ordered` asks for `(a: Mass) < (b: Mass) -> bool`, so a mass never compares with a length.

**Why:** it's the one that reads as a sentence, "a is of this type", also where it stands once. A capital, as types have. Weighed: `Self` (Rust, Swift, Mojo, newer Python), short and known to agents, but it doesn't say what it means and is one capital from `self`; `SameType`, which names the rule but reads oddly, "a is of same type"; `Type`, short, but read as "any type", and the natural name if a type is ever passed to a function; `type`, also taking `enemy.type`; and a name of your own, `Ordered[T] := interface`, nearest maths (Haskell), but in a `Container[T]` the `T` is what's inside. The interface's own name, `(a: Ordered) < (b: Ordered)`, was left out: it would let a mass meet a length.

**As built** (told to the user, Dec 8 2026):

- **An interface is a parameter's type,** `show(shape: HasArea)` or `grow(shape: mut HasArea)`: one fast version per type. Two such parameters may be two types, a `Circle` and a `Square`. A field, a list or a return type of one waits.
- **A method fits** with as many parameters as asked, each taking the type asked (an `f64` takes an `i64`) or any, and giving the type asked. One without `->` in the interface gives nothing. It may only look where the interface allows a change, never the other way.
- **Numbers, bools and tuples fit too,** by their built-in operators: an `i64` has `+` giving an `i64`, but its `/` gives an `f64`.
- **An interface's line** has every type written and no default.

**The message says "an i64 doesn't implement `HasArea`: it has no `area`"** (the user's choice, Dec 8 2026), its kind `doesnt-implement`. **Why:** it's the word seen in the code, and it holds however many things are missing; what follows the colon says what to fix, so it isn't read as a forgotten `implements` line. Weighed: "doesn't fit", a word seen nowhere in the code; and "`HasArea` needs an `area`, but an i64 has none", plainest for one thing, clumsy for several.

**Rule (the user's, Dec 8 2026): a function taking an interface uses only what the interface asks for,** checked where the function is written, called or not. Not built yet:

```
describe(shape: HasArea) :=
    print(shape.area())
    print(shape.radius)      # error: not everything with an area has a radius
```

**Why:** the first line is then true: whatever implements `HasArea` works. The mistake is in the function, so the error is there too, as a proof "for all shapes with an area" can't use a radius. Rust and Swift do the same. Weighed: complaining only when someone passes a `Square` (C++), looser, but the first line promises more than the function keeps. A script may still leave the type out, `describe(shape)`, and use anything. It follows that `a + b` with `a: Adds, b: Adds` is an error, as the two may be two types; one type for both is `[T: Adds](a: T, b: T)` ([functions](functions.md)).

**Rule (the user's, Dec 8 2026): a helper with no types written may be called there, and is checked too,** as if its `x` were "something with an area". With `describe(shape: HasArea) := showSize(shape)`, `x.radius` in `showSize(x)` is an error at its line, with a note at `describe`'s call. Not built yet.

**Why:** helpers stay as light as in Python, and the first line stays true. Weighed: refusing it until the helper says `x: HasArea` (Rust and Swift, where every function does), each function then checked by itself, but one written type would force types on every helper below it. Against it: a change inside `showSize` can be an error because of how `describe` uses it. Letting the helper do anything was left out: it breaks the rule above ([research](../research/GENERICS.md)).

**Rule (the user's, Dec 8 2026): `print` takes anything, there too:** `print(shape)` in `describe` shows the value it was given, `Circle(radius = 2.0)`, with nothing asked for. Not built yet; `==` must be asked for.

**Why:** a quick `print` shows what's going on without changing the first line, and every struct prints by itself, so it can never fail. Swift does the same. Weighed: asking, `where S: Printable` (Rust), with no exception to the rule above, and a type such as a password could refuse, but one debugging `print` changes the first line, and those of the functions calling it. Against it: every type added later must print, functions too ([research](../research/GENERICS.md)).

**Rule (the user's, Dec 8 2026): an interface may ask, in one line, that a written whole number can be a `ThisType`.** With `x: Numeric`, the `2` in `2 * x` is then of `x`'s type, as is the 1 in `x + 1` and the 0 in `total: T = 0`. Not built yet.

**Why:** one line covers every operator, and it's the maths: the whole, real and complex numbers each have their own 2, 1 + 1. Swift's `Numeric` does the same. Weighed: a line for each operation, `2 * (x: ThisType) -> ThisType`, which a vector fits too, but `x + 1` and `x > 0` each need one and a sum can't start at 0. Against it: a vector isn't `Numeric`; an interface for vectors asks for `(k: f64) * (v: ThisType)` ([research](../research/GENERICS.md)).

**Rule (the user's, Dec 8 2026): that line is `writtenWhole -> ThisType`,** and `writtenDecimal -> ThisType` for decimals, as in `0.5 * x`, which an `f64` fits and an `i64` doesn't.

**Why:** it's understood the first time it's read, for any whole number, with the arrow of `2 -> f32`. Weighed: by example, `2 -> ThisType`, shortest, but why 2, and does 3 work too; and no line, `Numeric` built in, nothing to learn, but nobody could see what it promises or write one like it. Against it: two special words.

**Rule (the user's, Dec 8 2026): an interface may ask for a field,** as for a method:

```
HasPosition := interface
    position: Vec2

show(thing: HasPosition) := print(thing.position)
moveHome(thing: mut HasPosition) := thing.position = Vec2(0, 0)
```

- **A stored field of that name and exactly that type;** a method of the name doesn't count. A named tuple's part does (told to the user, Dec 8 2026).
- **A `private` field won't count,** so no interface gets round a struct's rule.

**Why:** plain data needs no getter or setter in every struct, and games and simulations are full of things that have a position or a mass; a value with a rule or a calculation is asked for as a method. A read costs what any field's does. Swift allows both *(from memory)*. Weighed: methods only (Rust, Go), one kind of thing to ask for, and a struct may store it or work it out, but each struct then writes a method only handing a field over, under another name, as the two can't share one. Against it: a circle storing its diameter can't implement `radius: f64`; a calculated value that looks like a field (Python, Swift) could be added later and break no program.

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
