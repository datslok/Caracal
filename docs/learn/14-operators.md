# Operators

On paper you add two vectors with `+` and stretch one with `·`. Your own types can do the same: you say what `+` means for them.

## Defined the way it is used

```car
Vec2 := struct
    x: f64
    y: f64

(a: Vec2) + (b: Vec2) := Vec2(a.x + b.x, a.y + b.y)
(v: Vec2) * (k: f64) := Vec2(v.x * k, v.y * k)
-(v: Vec2) := Vec2(-v.x, -v.y)

position := Vec2(0, 10)
velocity := Vec2(2, 0)
for step in 1 .. 3 do
    position += velocity * 0.5
print(position)
print(-position)
```

```output
Vec2(x = 3.0, y = 10.0)
Vec2(x = -3.0, y = -10.0)
```

- **Each line reads like a maths book's definition:** **a** + **b** ≔ (a₁ + b₁, a₂ + b₂). Both sides are written in brackets, each with its type.
- **`+=` comes free** from `+`: `position += v` is always `position = position + v`.
- **`*` can have several versions,** picked by the types beside it: `v * 2.0` and `v * w` could both exist. A function's name has only one.

## Each order is its own line

`velocity * 2` works. Predict what `2 * velocity` does:

```car
Vec2 := struct
    x: f64
    y: f64

(v: Vec2) * (k: f64) := Vec2(v.x * k, v.y * k)

velocity := Vec2(2, 0)
print(2 * velocity)
```

```error
error: `*` isn't defined for a whole number and a Vec2
 --> program.car:8:9
  |
8 | print(2 * velocity)
  |         ^
  |
help: each order is its own line: add `(k: f64) * (v: Vec2) := v * k`
lesson: caracal learn operators

found 1 error
```

Caracal never swaps the two sides by itself: for matrices, AB isn't BA. Add the line from the help, and both orders work.

## Comparing

Write `<`, and you get `>`, `<=` and `>=` with it:

```car
Mass := struct
    kg: f64

(a: Mass) < (b: Mass) := a.kg < b.kg

rock := Mass(5)
feather := Mass(0.01)
print(feather < rock, feather > rock)
print(rock <= Mass(5))
```

```output
true false
true
```

`a <= b` means "`a < b` or `a == b`", as ≤ does in maths, and `==` already works on every struct.

## Maths functions too

`√`, `sin` and the other maths functions of one number take your type as well: give it a method of the same name.

```car
# A number and its slope: f(x) and f′(x) carried together
Dual := struct
    value: f64
    slope: f64
    sqrt(self) := Dual(√(self.value), self.slope / (2 * √(self.value)))

x := Dual(9, 1)
print(√(x))
```

```output
Dual(value = 3.0, slope = 0.16666666666666666)
```

`√(x)` is `x.sqrt()`, and so is `sqrt(x)`. The same goes for `sin`, `cos`, `floor`, `round` and `trunc`. So a method called `sqrt` had better be a square root.

## Try it

- Add the missing line to the second program, and print `2 * velocity`.
- Define `(a: Vec2) - (b: Vec2)`. Then try `position -= velocity`.
- Give `Mass` a second field, `name: i64`, and compare two masses of 5 kg with `<=`. Read the warning.
- Give `Dual` a method `sin(self)`, whose slope is `cos(self.value) * self.slope`, and print `sin(Dual(0, 1))`.

**Next:** [Interfaces](15-interfaces.md)
