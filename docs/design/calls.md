# Calls: with a dot, around, or no brackets

Part of [Caracal's design](../DESIGN.md). When something is written `x.f()`, when `f(x)`, and when `x.f` without brackets.

## With a dot, or around

**Rule (the user's, Dec 27 2026): what a type itself can do has a dot, and a function on its own goes around,** for built-in types as for your own:

```
xs.append(3)   xs.copy()   xs.len()      # a list's own
circle.area()                            # a struct's own
sqrt(x)   print(x)   myFunction(x)       # functions on their own
```

- **`xs.len()`, not `len(xs)`.** Built Dec 27 2026; `len(xs)` is an error with its fix, and `len` is free as a name.
- **A maths function goes around,** as on paper: `sqrt(x)`, and `sum(xs)` and `max(xs)` once built.

**Why:** a list then works as a struct you write yourself, where `s.size()` has a dot, and `len` was the one exception; nothing had decided it, it came along from Python. Weighed: `len(xs)`, read as maths' |A| beside `max(xs)`, with the rule "a question with a number as its answer goes around", but `circle.area()` gives a number too, and `max` need not. The many tests and lessons using `len(xs)` were no reason ([the rule](../DESIGN.md)).

**A dot calls only the struct's own methods** (the user's choice, Dec 11 2026): `v.rotated(0.3)` never finds a free `rotated(v, a)`; that is `rotated(v, 0.3)`. **Why:** one spelling, and nothing added later swaps what `v.f()` runs. Weighed: the method quietly winning (D, Kotlin), silent when a struct gains a method; a clash an error, loud; both reopen the rule that methods are written only inside their [struct](structs.md). A pipe, `v |> rotated(0.3)`, is weighed against real list code ([research](../research/METHOD_CALL_SYNTAX.md)).

## Brackets, or none

**Rule (the user's, Dec 27 2026): a field is a value that stands on its own; what follows from other values is asked for, with brackets:**

| Written | Why |
|---|---|
| `circle.radius` | stands on its own |
| `circle.area()` | follows from the radius |
| `particle.velocity` | stands on its own |
| `particle.kineticEnergy()` | follows from mass and velocity |
| `xs.len()` | follows from what the list holds |

**Why:** `xs.len` would read like a field, something changed directly, while a length changes because an element was appended (the user's reason). Whether it is stored or worked out is no matter: a list does store its length. For your own structs the compiler can't check it; it is how to choose.

**Rule (the user's, Dec 11 2026): a calculation always has brackets,** `c.area()`; nothing calculated reads like a field, `c.area`.

**Why:** what is stored (`c.radius`, free) and what is worked out (`c.area()`, some work) show at a glance, which helps when hunting for speed; one way to write it, and a forgotten `()` is an error. Weighed: a calculated value that looks like a field (Python's `@property`, Swift's computed properties), read like maths, and a field turned calculated changes no code using it, but a slow calculation hides behind a free-looking read, and it is a second way needing rules of its own (`c.area = 5` refused). Adding it later breaks no program.
