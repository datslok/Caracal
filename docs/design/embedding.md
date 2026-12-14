# Embedding: `use body: Body`

Part of [Caracal's design](../DESIGN.md). A field written `use body: Body` lends its struct `Body`'s fields and methods (Go's embedding; [structs](structs.md)). Every decision here is the user's, made on Dec 9 2026; [research](../research/EMBEDDING.md).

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

  Ball may also choose once, with a name of its own that wins: `position(self) := self.motion.position`, read `b.position()`, brackets and all, as every calculation ([structs](structs.md)). **Why:** two parts sharing a plain name like `position` is common, and both stay usable; a name a library adds breaks nothing unless used (Go's way). Weighed: an error in the struct (Odin, C11), told at once, but `Ball` couldn't use both parts, and a library's new name could break it ([research](../research/EMBEDDING.md)).
- **Rule (the user's, Dec 9 2026): lent methods and fields count for interfaces by themselves:** with `use shape: Circle`, a `Ball` fits `HasArea` through Circle's `area`, as `b.area()` works. **Why:** one rule, a struct fits by having what is asked; an `implements` line still checks it. Weighed: counting only with an `implements` line, no fitting by accident, but two rules, and `b.area()` working while `Ball` isn't `HasArea`. Go's accident (a lent method telling how to read a type from a file took over the outer struct, [research](../research/EMBEDDING.md)) came from a hook the language calls; whether such a hook is lent is decided when Caracal gets one, custom printing first.
- **Rule (the user's, Dec 9 2026): a `Ball` never goes where a `Body` is asked; the part is written,** `simulate(b.motion, 0.01)`. A function for anything that moves takes an interface, which a `Ball` fits through its lent fields:

  ```
  Moves := interface
      position: Vec2
      velocity: Vec2

  simulate(x: mut Moves, dt: f64) := ...
  simulate(b, 0.01)          # fine: Ball fits Moves
  ```

  **Why:** what is passed is seen, with no hidden conversion and no half-inheritance ("a Ball is a Body" for calls but not for its methods); allowing it later breaks no program. Weighed: the ball passed as its part (Odin, Jai's `#as`, Carbon), shorter, but needing rules for two parts of one type and for operators (`b1 + b2` giving a `Body`, the radius lost) ([research](../research/EMBEDDING.md)).
- **Rule (the user's, Dec 9 2026): building names lent fields directly, or the whole part, never both:**

  ```
  b := Ball(position = Vec2(0, 5), radius = 0.5)             # velocity from Body's default
  b := Ball(motion = Body(Vec2(0, 5)), radius = 0.5)         # the whole part, also fine
  b := Ball(Body(Vec2(0, 5)), 0.5)                           # by position, the part is one argument
  b := Ball(motion = m, position = Vec2(0, 5), radius = 0.5) # error: position is set twice
  ```

  A name two parts lend is set through its part. **Why:** building matches reading, `b.position`, and the writer needn't know or track which part a field comes from (the user's reason). Go users asked for this about ten years ([#9859](https://github.com/golang/go/issues/9859)) until Go 1.27; V does it too. Weighed: only the whole part (Go before 1.27), one rule, but `Body(...)` nested each time ([research](../research/EMBEDDING.md)).

## As built (told to the user, Dec 9 2026)

- **The warning counts a hidden field too,** not only a method: Body's `step` changing `self.position` while `b.position` reads Ball's own is the same surprise. It follows the part's own methods called on `self`, so `run` calling `step` calling on `position` is warned.
- **A part lends what `b.motion.x` reaches,** its own parts' names included. Two parts reaching one name is an error where used alone, whatever their depth (Go would take the shallower).
- **`use Body` without a name** is an error, its fix naming the part after its type, `use body: Body`.
- **A bare `T` lends nothing,** `use inner: T`, as it may be any type; `use limits: Pair[T]` lends.
