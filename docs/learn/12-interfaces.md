# Interfaces

A circle and a square are different structs, but both have an area. An interface names what they share, so one function can take either.

## What a type can do

```car
Circle := struct
    radius: f64
    area(self) := π * self.radius^2

Square := struct
    side: f64
    area(self) := self.side^2

HasArea := interface
    area(self) -> f64

describe(shape: HasArea) := print(shape, shape.area(), decimals = 2)

describe(Circle(1))
describe(Square(3))
```

```output
Circle(radius = 1.00) 3.14
Square(side = 3.00) 9.00
```

- **`HasArea := interface`** lists what a type must have: here a method `area` giving a decimal.
- **A struct with that method fits,** with nothing more written. `Circle` never mentions `HasArea`.
- **`describe` may use only what `HasArea` asks for,** plus `print`. `shape.radius` there is an error, as a square has none.

## Saying so

A struct may say which interfaces it means to fit, on a line of its own. Then Caracal checks it right there:

```car
HasArea := interface
    area(self) -> f64

Square := struct
    implements HasArea
    side: f64
    aera(self) := self.side^2
```

```error
error: `Square` implements `HasArea`, but it has no `area`
 --> program.car:5:16
  |
5 |     implements HasArea
  |                ^^^^^^^
  |
help: is `aera` meant to be `area`?
help: `HasArea` asks for `area(self) -> f64`
lesson: caracal learn interfaces

found 1 error
```

Without the `implements` line, the typo would only show where a `Square` is passed as `HasArea`. With it, the struct tells the reader what it is for.

## Asking for a field

An interface may ask for a field too. Anything with a `position` can be sent home:

```car
Vec2 := struct
    x: f64
    y: f64

HasPosition := interface
    position: Vec2

Ball := struct
    position: Vec2
    radius: f64

Bird := struct
    position: Vec2
    flaps: i64

moveHome(thing: mut HasPosition) := thing.position = Vec2(0, 0)

ball := Ball(Vec2(3, 4), 0.5)
bird := Bird(Vec2(10, 7), 2)
moveHome(ball)
moveHome(bird)
print(ball)
print(bird)
```

```output
Ball(position = Vec2(x = 0.0, y = 0.0), radius = 0.5)
Bird(position = Vec2(x = 0.0, y = 0.0), flaps = 2)
```

An interface may also ask for an operator, written as it is defined: `(a: ThisType) + (b: ThisType) -> ThisType`. **`ThisType`** is whichever type fits, so a `Vec2` adds to a `Vec2`, never to a `Mass`.

## Try it

- Add `print(shape.radius)` to `describe` and read the message.
- Write a `Triangle` with a base and a height that fits `HasArea`, and describe one.
- Fix the typo in the second program, then change `-> f64` in `HasArea` to `-> i64`. What does it say now?

**Next:** [Blanks](13-blanks.md)
