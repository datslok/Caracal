# Structs

A ball has a height and a speed. With ten balls, twenty loose variables get messy fast. A struct keeps one ball's numbers together, under one name.

## A type of your own

```car
Ball := struct
    height: f64
    speed: f64 = 0.0

ball := Ball(height = 20)
print(ball)
print(ball.height)
ball.speed = -3
print(ball)
print(ball == Ball(20, -3))
```

```output
Ball(height = 20.0, speed = 0.0)
20.0
Ball(height = 20.0, speed = -3.0)
true
```

- **`Ball := struct`** makes a new type, and each indented line is a field with its type. `speed` has a default, so it may be left out.
- **`Ball(height = 20)`** builds one like a function call: by name, or in the fields' order, `Ball(20, -3)`. A field without a default can't be left out.
- **`ball.height`** reads a field, and `ball.speed = -3` changes one.
- **`print`** shows a struct as you would write it, and **`==`** compares it field by field.

## Methods

A function that belongs to a ball goes inside the struct. Predict the three lines:

```car
Ball := struct
    height: f64
    speed: f64 = 0.0

    falling(self) := self.speed < 0
    fall(mut self, dt: f64) :=
        self.speed -= 9.81 * dt
        self.height += self.speed * dt

ball := Ball(height = 20)
for step in 1 .. 3 do
    ball.fall(0.1)
    print(ball.height, ball.speed, decimals = 3)
print(ball.falling())
```

```output
19.902 -0.981
19.706 -1.962
19.411 -2.943
true
```

`self` is the ball the method was called on. **`mut self`** says the method may change it; the call writes nothing extra, just `ball.fall(0.1)`. Without `mut` a method may only look:

```car
Ball := struct
    height: f64
    speed: f64 = 0.0

    stop(self) := self.speed = 0
```

```error
error: `self` is a parameter, which can't change
 --> program.car:5:19
  |
5 |     stop(self) := self.speed = 0
  |                   ^^^^^^^^^^
  |
help: to change the caller's own, write `mut self`
  |
5 |     stop(mut self) := self.speed = 0
  |          ++++
lesson: caracal learn structs

found 1 error
```

A plain function works the same way: `stop(mut b: Ball) := b.speed = 0` may change the ball it is given, and `stop(b: Ball)` may not. So when a function you call has no `mut`, your value comes back as it went in. The one exception says so too: a function that stores a list for good writes `keep`, and then the list is no longer yours.

## Values that make sense

Some values never make sense: a ball's radius below 0, or a range whose low end is above its high end. A `check` line says so once, inside the struct:

```car exit=101
Bounds := struct
    low: f64
    high: f64
    check low <= high

    shift(mut self, amount: f64) :=
        self.high += amount
        self.low += amount

b := Bounds(0, 1)
b.shift(-5)
print(b)
b.low = 7
print(b)
```

```output
Bounds(low = -5.0, high = -4.0)
```

```error
error at run time: check failed: low <= high
 --> program.car:4:11 in Bounds.check
called from program.car:13:1
```

- **The check runs after every build** and after every change: a line changing a field, or a `mut` method or function once it returns.
- **In between, it may break.** `shift` moves `high` down first, so for a moment `low` is above it; only the end counts.
- **A failed check is a bug,** so the program stops there, showing the check and the line that broke it.

## A struct inside a struct

Anything that falls has a height and a speed, not only balls. Write that once, as a `Body`, and let a ball use it:

```car
Body := struct
    height: f64
    speed: f64 = 0.0

    fall(mut self, dt: f64) :=
        self.speed -= 9.81 * dt
        self.height += self.speed * dt

Ball := struct
    use motion: Body
    radius: f64

ball := Ball(height = 20, radius = 0.1)
ball.fall(0.1)
print(ball.height, ball.radius)
print(ball.motion, decimals = 3)
```

```output
19.9019 0.1
Body(height = 19.902, speed = -0.981)
```

- **`use motion: Body`** is a field like any other, and it lends the ball Body's fields and methods: `ball.height` means `ball.motion.height`, and `ball.fall(0.1)` means `ball.motion.fall(0.1)`.
- **Building** names the lent fields directly, as above, or the whole part: `Ball(motion = Body(20), radius = 0.1)`.
- **The ball's own names win.** Give `Ball` its own `fall` and `ball.fall` is that one, while Body's methods keep calling Body's own; the compiler warns where that could surprise you.
- **Where a `Body` is asked for, write `ball.motion`.** A function taking an interface takes the ball itself, lent methods and all.
- **Two parts lending one name,** say a `shape` with its own `height`: `ball.height` is then an error, and `ball.motion.height` says which.

## Try it

- Build a ball with `Ball()`. What does the message say is missing?
- Give `Ball` a method `bounce(mut self)` that turns the speed round when the ball is below 0 and still falling.
- Run the fall for 20 steps with a `bounce` inside the loop. Does the ball come back up?
- Give the last `Ball` a field `height` of its own. Which height does `ball.fall(0.1)` change, and what does the compiler warn?

**Next:** [Operators](15-operators.md)
