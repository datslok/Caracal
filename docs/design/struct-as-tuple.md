# A struct as a tuple

Part of [Caracal's design](../DESIGN.md), beside [tuples](tuples.md) and [structs](structs.md). Research: [STRUCT_AS_TUPLE.md](../research/STRUCT_AS_TUPLE.md).

**Rule (the user's, Dec 30 2026): a struct with exactly the fields of a tuple with names passes where that tuple is expected,** by itself:

```
at(center: (x: f64, y: f64)) := center.x + center.y

p := Vec2(1, 2)
at(p)                                 # instead of at((p.x, p.y))
trail: List[(x: f64, y: f64)] = []
trail.append(p)
```

**Why:** nobody takes `p.position` apart to put it together again. Against it: a velocity with an `x` and a `y` is drawn as a place, but we don't know whether someone wants that, and "we don't babysit" ([errors](errors.md)). Weighed: a method written in the struct, `p.position.asTuple()`, where nothing passes unasked, but a word more in every call. Go has nearly this rule ([research](../research/STRUCT_AS_TUPLE.md)).

**What follows from older rules** (told to the user, Dec 30 2026):

- **Fields go by name,** whatever their order, and a whole number becomes a decimal, as in any tuple.
- **Exactly the tuple's fields:** a `Vec3` is an error, as its `z` would be lost.
- **Not** for a `mut` parameter, a struct holding a list, or a tuple type without names.
- **Never the other way:** a tuple doesn't become a struct.

## As built

Built Dec 30 2026, told to the user, not reviewed:

- **Expected** means a type is written or known for that place: a parameter, a variable's or a const's type, `=`, a field, a default, a written return type, a list's `append`, an element or a slice filled. A struct inside a struct or a tuple passes too.
- **Where two values only stand beside each other nothing is expected,** so each stays an error: `[t, v]`, `if c then t else v`, `v == t`, returns of a function without a written type, and two arguments for one `T`.
- **A list's elements aren't converted:** `ts: List[(x: f64, y: f64)] = [v, v]` is an error, as `ns: List[f64] = [n, n]` is for whole numbers.
- **Blanks take the fields' types:** `f[T](p: (x: T, y: T))` given a `Vec2` has `T` an f64.
- **An operator's version that takes the struct as itself comes first,** as an exact version does for numbers. Two that each make a tuple of a struct are an error naming both.
- **Lent fields don't count:** a `Ball` with `use position: Vec2` has the field `position`, so `ball.position` passes and `ball` doesn't.
- **An interface asking for a tuple field** isn't met by a struct field: it asks for the very type.
