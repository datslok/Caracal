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
- **Reuse by embedding:** a field written `use body: Body` lends its struct `Body`'s fields and methods (Go's embedding).
- **Rule (the user's, Dec 9 2026): the lent part is an ordinary field with `use` in front, named by its writer.**

  ```
  Ball := struct
      use motion: Body
      radius: f64

  b.position          # the same as b.motion.position
  b.step(0.01)        # the same as b.motion.step(0.01)
  simulate(b.motion)  # the whole Body
  ```

  **Why:** nothing new to learn, a `use` field is a field; its name is seen where it is written (Zig dropped `usingnamespace` for hiding where names come from); the name can say what the part means here, and `use limits: Pair[f64]` needs no extra rule. Weighed: the part called by its type's name, `b.Body` (Go, V), shortest but a capital field reading like a type, and `b.Pair[f64]`; and `use Body` giving `b.body` by itself, short but a name never written, with a further rule for `Pair[f64]` ([research](../research/EMBEDDING.md)). Odin, Jai and Kotlin name the part too.
- **Rule (the user's, Dec 9 2026): the struct's own name wins over a lent one,** and the lent one stays reachable through the part. A lent method that calls a hidden one gets a warning:

  ```
  Ball := struct
      use motion: Body
      step(self: mut, dt: f64) :=          # hides Body's step
          self.velocity += dt * Vec2(0, -9.81)
          self.motion.step(dt)

  b.step(0.01)       # Ball's step
  b.run(0.01, 100)   # warning: Body's `run` calls `step`, which is Body's own, not Ball's
  ```

  Seen from outside it works like overriding; inside, `self` in Body's methods is only the part, so they keep Body's own (no inheritance). Code wanting any `step` takes an interface. **Why:** a library adding a name to `Body` breaks no program using it, and each program's names keep their meaning (Go's reason; the user's worry about complex libraries). Weighed: an error in the struct (Odin, C11), one meaning per name and loosenable later, but every name a library adds could break its users ([research](../research/EMBEDDING.md)).
- **Rule (the user's, Dec 9 2026): a name two parts lend is an error only where it is used alone,** and the help names the parts:

  ```
  Ball := struct
      use motion: Body       # has position, velocity
      use shape: Circle      # has position, radius

  b.velocity                 # fine: only motion lends it
  b.position                 # error: `position` is lent by both `motion` and `shape`
  b.motion.position          # fine
  ```

  Ball may also choose once, with a name of its own that wins: `position(self) := self.motion.position`, read `b.position()` (a calculated field, still open, would drop the brackets). **Why:** two parts sharing a plain name like `position` is common, and both stay usable; a name a library adds breaks nothing unless used (Go's way). Weighed: an error in the struct (Odin, C11), told at once, but `Ball` couldn't use both parts, and a library's new name could break it ([research](../research/EMBEDDING.md)).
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

  A private field or method can be used only in its struct's file, which is its [module](modules.md). **Why:** the code that uses the field stays clean (`self.balance`, not Python's `self._balance`), as in C++, Java and Swift; public by default keeps the Python feel; one keyword for fields and methods means one rule to learn, and a struct shows the outside only what's meant to be used. Built in phase 5, with `import` (the user's choice, Dec 8 2026): until there is a second file it has nothing to refuse.

- **Rule (the user's, Dec 8 2026): a field and a method never share a name.** With a field `area`, a method `area(self)` is an error, "`Circle` already has a field `area`".

  **Why:** things that aren't the same shouldn't have the same name; names should be descriptive (the user's reason). And brackets forgotten in `c.area()` give an error, not a different number. Go and Zig do the same. Allowing it, the brackets telling them apart (Rust), was weighed: a stored value and the method giving it could share the natural name, but a forgotten `()` would silently read the stored one, and `c.area()` would mean either once a field can hold a function. Allowing it later breaks no program ([research](../research/STRUCTS.md)).
- **As built** (told to the user, Dec 8 2026): `self` is always the first parameter and needs no type; fields and methods may come in any order; a struct needs at least one field.

**Why no inheritance:** inheritance is best at "this is a kind of that"; interfaces are best at "this can do that", which is what games and simulations mostly ask. A `FlyingEnemy` is simply both `Flies` and `Enemy`, with no single parent to choose. It's also how Mewton's ECS and Whisker's driver tables already work.

## Building one

**Rule (the user's, Dec 8 2026): building a struct follows a function call's rules:** `Particle(mass = 2.0, charge = 0.5)` or `Particle(2.0, 0.5)`, in the order the fields are written. Leaving out a field without a default is an error, "`charge` is missing", never a silent zero; a field may have a default, `charge: f64 = 0.0`, under the [rules for parameters](functions.md).

**Why:** one rule for functions and structs, and `Vec2(1, 2)` stays short; names are there whenever they help. Python and Mojo do the same. Names required unless the struct is marked (near Swift's and Nim's always) was weighed: mass and charge can't be mixed up silently, nor change meaning when the struct's lines are swapped, but it needs a mark for types like `Vec2`, and functions would still allow the same mix-up ([research](../research/STRUCTS.md)).

## Structs with a blank

**Rule (the user's, Dec 9 2026): a struct's blank goes after its name,** as a function's does:

```
Pair[T] := struct
    first: T
    second: T
```

**Why:** it is defined the way it's used, `Pair[f64]`, as an operator is, and matches `biggest[T](a: T, b: T) := ...`. Weighed: `Pair := struct[T]`, where every struct starts `Name := struct`, but the blank then sits in another place than in functions and in `Pair[f64]`.

- **`Pair(1, 2.5)` is a `Pair[f64]`** (told to the user, Dec 9 2026): it follows from building being a call, and from a whole number and a decimal for one `T` making it the decimal's type ([functions](functions.md)).

**Rule (the user's, Dec 9 2026): a pair written in place takes the kind it meets:** `p: Pair[f64] = Pair(1, 2)` holds `1.0` and `2.0`, as if it said `Pair[f64](1, 2)`.

```
p: Pair[f64] = Pair(1, 2)    # fine
q := Pair(1, 2)              # a Pair[i64]
p = q                        # error: q is a Pair[i64]
```

**Why:** it does what was meant, and a written `1` takes the type it meets everywhere else. Weighed: an error, so `Pair(1, 2)` means one thing wherever it stands, but easy to trip over, with `f64` written twice on one line. Against it: moving the pair to a line of its own changes the answer. Going from the error to this later would break no program; the reverse would.

**Rule (the user's, Dec 9 2026): a parameter that is just `p: Pair` takes a `Pair` of anything;** `[T]` is only for naming its type:

```
swapped(p: Pair) := Pair(p.second, p.first)
total[T: Adds](p: Pair[T]) := p.first + p.second
```

**Why:** it's short and reads as it is said, "p is a pair", as `double(x: Numeric)` does; Julia does the same *(from memory)*. Both forms are equally fast, one version made per type, and may do only what every type can. Weighed: always `swapped[T](p: Pair[T])`, one way, the line always showing that the pair holds some type, but with `T` written twice even when never used again. Against it: two ways to say "any pair".

**Rule (the user's, Dec 9 2026): an operator's blank comes first on its line,** as it has no name to put it after:

```
[T: Adds](a: Pair[T]) + (b: Pair[T]) := Pair(a.first + b.first, a.second + b.second)
```

A long condition goes in a `where` before the `:=`, as in functions: `[T](a: Pair[T]) + (b: Pair[T]) where T: Adds := …`.

**Why:** it's a function's first line with the name left out, `T` named before it's used, and reads like maths' "for every T that adds: a + b ≔ …". `(a: Pair) + (b: Pair)` isn't enough, as the two could be two kinds. Weighed: only a `where T: Adds` at the end, much as Julia *(from memory)*, the line starting the way it's used, but `T` is met before it's explained and `where` gets a second job; and inside the first side, `(a: Pair[T: Adds]) + (b: Pair[T])`, the shortest, but two sides of one kind look different. Against it: the line starts with the blank, before the operator is seen.

**Rule (the user's, Dec 9 2026): a method may ask more of `T` than its struct does, with a `where` of its own:**

```
Pair[T] := struct
    first: T
    second: T

    total(self) where T: Adds := self.first + self.second
```

`Pair(true, false)` is fine, and `Pair(true, false).total()` is an error: a bool has no `+`. A condition on the whole struct, `Pair[T: Adds] := struct`, is for when a pair of anything else makes no sense.

**Why:** all a pair can do stays in one place, called like any method, with the `where` functions have; `numbers.sort()` needs a `<`, while a list of things without one is still allowed. Swift allows it too ([research](../research/STRUCT_BLANKS.md)), and Rust *(from memory)*. Weighed: no conditions on methods, a function outside instead, `total[T: Adds](p: Pair[T])`, so every method works on every pair, but then some things are `p.swapped()` and others `total(p)`, and a function's name has one version, so pairs would take `total`, and lists `sort`, from everything else. Against it: some methods work only for some pairs.

**Rule (the user's, Dec 9 2026): `implements` in a struct with a blank promises every kind; a `where` on its line promises only the kinds that meet it:**

```
Pair[T] := struct
    implements Adds where T: Adds
    implements Swaps
    first: T
    second: T
```

Each is checked at the struct, used or not, `T` standing for any type that meets the `where`: "pairs add, wherever their parts add". `Pair(true, false)` is still fine; it just doesn't add.

- **As built** (told to the user, Dec 9 2026): a `where` holds for every interface on its line; it names only the struct's blanks, and a struct without one has none. A kind outside the `where`, a `Sum[bool]`, is told at the call, with "`Sum` implements `Adds` only where `T: Adds`"; one inside it, never again after the struct's own message. A promise with no `where` that `T: Adds` would make true says so in its help (the user's go, Dec 9 2026).

**Why:** the same `where` methods have, and a promise true only for some pairs can be written instead of dropped with its check. Rust, Swift and Mojo allow the same ([research](../research/STRUCT_BLANKS.md)). Weighed: every kind only, the condition then on the whole struct, `Pair[T: Adds]`, one meaning, but banning pairs of bools or losing the check. Left out: checking each kind only where it's used (C++), as an unused struct would go unchecked. Against it: one more thing a line can say.

**As built** (told to the user, Dec 9 2026):

- **Every blank is in some field's type,** `first: T` or `sides: (T, T)`, or `Pair(1, 2)` couldn't say what it is; a struct can't hold its own kind, `Pair[Pair[T]]` inside `Pair[T]`.
- **A variable's pair stays what it is:** with `join[T](p: Pair[T], x: T)`, `join(wholes, 2.5)` is an error for a `Pair[i64]` variable, while `join(Pair(1, 2), 2.5)` makes both decimals.
- **`Pair` alone is a whole parameter's type only,** not inside another, `(Pair, i64)`; `p: Pair, q: Pair` may be two kinds. With a condition on the struct, `Sum[T: Adds]`, a `s: Sum` may add.
- **A method's `T` is its struct's,** with the struct's conditions; `self: Pair[T]` may be written, `self: Pair[f64]` is an error, and `[T]` after a method's name is already defined. A method may have blanks of its own, `withOther[U](self, x: U)`. In a method, the help for a `T` asked too little says `where T: Asks` (told to the user, Dec 9 2026).
- **An operator with a blank** (told to the user, Dec 9 2026): `[T](a: T) * (b: T)` takes no struct, so it is refused; two that take the same sides, `T` renamed, are one defined twice. A hand-written `(a: Pair[f64]) + (b: Pair[f64])` beside `[T: Adds](a: Pair[T]) + …` is used for exactly a `Pair[f64]`, as the version of the exact types is between numbers; two with a blank that both take the sides are an error at the use. Asked, no answer yet: whether such an overlap is refused where defined instead.
- **In place means everywhere a written number takes a type:** a variable, an argument, a field, a `return`, beside `==` or an operator whose other side is a pair; whole-number variables too, `Pair(n, 2)`. Not yet through an `if`: `p: Pair[f64] = Pair(1, 2) if c else Pair(3, 4)` is an error.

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

- **`+ - * / // % ^ == < <=` and `-v` can be defined,** one side at least a struct; `==`, `<` and `<=` ([comparisons](comparisons.md)) between two of one struct. `@` waits.
- **A written number takes the version's type:** `v * 2`.
- **A written number fitting two versions** takes the one for its own type, `2` an i64 and `2.0` an f64; if neither is that, it's an error.

## Fitting an interface

How a struct fits one, what an interface may ask for, and what a function taking one may do: [interfaces](interfaces.md).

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
