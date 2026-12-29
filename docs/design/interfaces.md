# Interfaces

Part of [Caracal's design](../DESIGN.md). What a struct must have to fit one, and what a function taking one may use. What an interface is: [structs](structs.md).

**Rule (the user's, Dec 8 2026): a struct with the right methods fits an interface, nothing written; it may also say so, and then it's checked at the struct.** A `Square` that says it is `HasArea` but spells its method `aera` is an error there, "`Square` implements `HasArea`, but has no `area`".

**Why:** scripts stay as light as Python, and a new interface fits structs already written, in other people's files too (Go); where it's written, a typo is caught at the struct, and a reader or an agent sees what the struct is for. All of it is checked while compiling, so it costs nothing at run time. Weighed: never written, one way only, but the typo shows only where the struct is used; and always written (Rust, Swift, and Mojo, which removed fitting by shape), where nothing fits by accident, but there is more to write and someone else's struct can't fit your interface without one more feature. Against it: two ways to write a struct, and a chance fit stays possible, a `Card` whose `draw()` draws from the deck fitting `Drawable`; rare, as the parameters and the result must match too ([research](../research/STRUCTS.md)).

**Rule (the user's, Dec 15 2026): a method fits by its name and by what it takes and gives back; the name alone is an error.** So one that gives an answer doesn't fit a line that gives nothing:

```
Drawable := interface
    draw(self)

Deck := struct
    cards: List[i64]
    draw(self) -> i64 := self.cards[last]

show(thing: Drawable) := thing.draw()
show(Deck([7, 12]))      # error: its `draw` gives an i64, not nothing
```

**Why:** the name is an easy way to find what a thing does, and if only the name matches, it is the wrong thing (the user's reason). Java, Go and Kotlin do the same. Weighed: dropping the answer, as where a function is [given](function-values.md) for `f64 -> nothing`; a `move` that also says whether it hit a wall would then fit as it is, but `show(deck)` would run and show nothing, with no word why. Loosenable later without breaking a program ([research](../research/BLANKS_IN_FUNCTION_TYPES.md)).

**Rule (the user's, Dec 8 2026): a struct says it with `implements`, on a line of its own inside,** commas between several, or more lines:

```
Player := struct
    implements Drawable, Movable
    implements Saveable
    health: f64
```

**Why:** it stays readable however long the list grows, and sits beside `use body: Body`, a line of the same kind; Elixir's `@behaviour` is near it *(from memory)*. Weighed: `Player := struct(Drawable, Movable)`, which Python's readers know and brackets can split, but which there means inheritance; and `Player: Drawable, Movable := struct`, the `:` of `T: Ordered`, but only brackets join lines, so a long list couldn't be split, and `(A, B)` after a `:` is a tuple.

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

**Rule (the user's, Dec 8 2026): `Ordered` is built in, no import,** as `sqrt` and `print` are, holding just the line above. Numbers are `Ordered`, and every struct with a `<`:

```
biggest[T: Ordered](a: T, b: T) :=
    if a > b then return a
    return b
```

**Why:** `<` is built in, so the word for "has a `<`" is too; everyone's means the same, and a message can offer it, "give `T` a condition: `[T: Ordered]`". Weighed: the standard library, imported, where the file shows where it comes from and the built-in names stay few, but with one more line atop every file using it. Against it: a name nobody in the file wrote. It gives `>`, `<=` and `>=` too ([comparisons](comparisons.md)), but `==` must be asked for ([research](../research/ORDERED.md)).

**As built** (told to the user, Dec 8 2026):

- **An interface is a parameter's type,** `show(shape: HasArea)` or `grow(mut shape: HasArea)`: one fast version per type. Two such parameters may be two types, a `Circle` and a `Square`. A field, a list or a return type of one waits.
- **A method fits** with as many parameters as asked, each taking the type asked (an `f64` takes an `i64`) or any, and giving the type asked. One without `->` in the interface, or with `-> nothing`, gives nothing. It may only look where the interface allows a change, or hands the value over (`keep`), never the other way ([parameters](parameters.md)). One giving a big value only to look at fits where `-> look` asks for it ([returned lists](returned-lists.md)), and one giving a part to change where `-> mut` does ([given back to change](given-back-to-change.md)).
- **Numbers, bools and tuples fit too,** by their built-in operators: an `i64` has `+` giving an `i64`, but its `/` gives an `f64`.
- **An interface's line** has every type written and no default.

**The message says "an i64 doesn't implement `HasArea`: it has no `area`"** (the user's choice, Dec 8 2026), its kind `doesnt-implement`. **Why:** it's the word seen in the code, and it holds however many things are missing; what follows the colon says what to fix, so it isn't read as a forgotten `implements` line. Weighed: "doesn't fit", a word seen nowhere in the code; and "`HasArea` needs an `area`, but an i64 has none", plainest for one thing, clumsy for several.

**Rule (the user's, Dec 8 2026): a function taking an interface uses only what the interface asks for,** checked where the function is written, called or not:

```
describe(shape: HasArea) :=
    print(shape.area())
    print(shape.radius)      # error: not everything with an area has a radius
```

**Why:** the first line is then true: whatever implements `HasArea` works. The mistake is in the function, so the error is there too, as a proof "for all shapes with an area" can't use a radius. Rust and Swift do the same. Weighed: complaining only when someone passes a `Square` (C++), looser, but the first line promises more than the function keeps. A script may still leave the type out, `describe(shape)`, and use anything. It follows that `a + b` with `a: Adds, b: Adds` is an error, as the two may be two types; one type for both is `[T: Adds](a: T, b: T)` ([functions](functions.md)).

**Rule (the user's, Dec 8 2026): a helper with no types written may be called there, and is checked too,** as if its `x` were "something with an area". With `describe(shape: HasArea) := showSize(shape)`, `x.radius` in `showSize(x)` is an error at its line, with a note at `describe`'s call.

**Why:** helpers stay as light as in Python, and the first line stays true. Weighed: refusing it until the helper says `x: HasArea` (Rust and Swift, where every function does), each function then checked by itself, but one written type would force types on every helper below it. Against it: a change inside `showSize` can be an error because of how `describe` uses it. Letting the helper do anything was left out: it breaks the rule above ([research](../research/GENERICS.md)).

**Rule (the user's, Dec 8 2026): `print` takes anything, there too:** `print(shape)` in `describe` shows the value it was given, `Circle(radius = 2.0)`, with nothing asked for. `==` must be asked for.

**Why:** a quick `print` shows what's going on without changing the first line, and every struct prints by itself, so it can never fail. Swift does the same. Weighed: asking, `where S: Printable` (Rust), with no exception to the rule above, and a type such as a password could refuse, but one debugging `print` changes the first line, and those of the functions calling it. Against it: every type added later must print, functions too ([research](../research/GENERICS.md)).

**Rule (the user's, Dec 8 2026): an interface may ask, in one line, that a written whole number can be a `ThisType`.** With `x: Numeric`, the `2` in `2 * x` is then of `x`'s type, as is the 1 in `x + 1` and the 0 in `total: T = 0`.

**Why:** one line covers every operator, and it's the maths: the whole, real and complex numbers each have their own 2, 1 + 1. Swift's `Numeric` does the same. Weighed: a line for each operation, `2 * (x: ThisType) -> ThisType`, which a vector fits too, but `x + 1` and `x > 0` each need one and a sum can't start at 0. Against it: a vector isn't `Numeric`; an interface for vectors asks for `(k: f64) * (v: ThisType)` ([research](../research/GENERICS.md)).

**Rule (the user's, Dec 8 2026): that line is `writtenWhole -> ThisType`,** and `writtenDecimal -> ThisType` for decimals, as in `0.5 * x`, which an `f64` fits and an `i64` doesn't.

**Why:** it's understood the first time it's read, for any whole number, with the arrow of `2 -> f32`. Weighed: by example, `2 -> ThisType`, shortest, but why 2, and does 3 work too; and no line, `Numeric` built in, nothing to learn, but nobody could see what it promises or write one like it. Against it: two special words.

**As built, what such a function may do** (Claude's choices, told to the user Dec 8 2026):

- **A `[T]` with no condition** can be any type, so only `print`, handing it on and storing it work.
- **What asks for a written decimal takes a whole number too,** `2 * x` beside `0.5 * x`.
- **A method asked for takes no argument by name,** as each struct names its parameters itself.
- **`x^-1` is refused:** for a whole number it is a decimal, whatever the interface says `^` gives.
- **Not yet, as no interface can ask for them:** `x in 0 .. 1`, and `n -> T` with a variable. `sqrt(x)` is asked for as a method, `sqrt(self) -> ThisType`.
- **`print(x, width = 8)`** is allowed, and an error at a call giving a struct.

**Rule (the user's, Dec 8 2026): an interface may ask for a field,** as for a method:

```
HasPosition := interface
    position: Vec2

show(thing: HasPosition) := print(thing.position)
moveHome(mut thing: HasPosition) := thing.position = Vec2(0, 0)
```

- **A stored field of that name and exactly that type;** a method of the name doesn't count. A named tuple's part does (told to the user, Dec 8 2026).
- **A `private` field won't count,** so no interface gets round a struct's rule.

**Why:** plain data needs no getter or setter in every struct, and games and simulations are full of things that have a position or a mass; a value with a rule or a calculation is asked for as a method. A read costs what any field's does. Swift allows both *(from memory)*. Weighed: methods only (Rust, Go), one kind of thing to ask for, and a struct may store it or work it out, but each struct then writes a method only handing a field over, under another name, as the two can't share one. Against it: a circle storing its diameter can't implement `radius: f64`; a calculated value that looks like a field (Python, Swift) could be added later and break no program.
