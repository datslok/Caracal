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
    fall(self: mut, dt: f64) :=
        self.speed -= 9.81 * dt
        self.height += self.speed * dt

ball := Ball(height = 20)
for step in 1 .. 3:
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

`self` is the ball the method was called on. **`self: mut`** says the method may change it; the call writes nothing extra, just `ball.fall(0.1)`. Without `mut` a method may only look:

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
help: to change the caller's own, write `self: mut`
  |
5 |     stop(self: mut) := self.speed = 0
  |              +++++
lesson: caracal learn structs

found 1 error
```

A plain function works the same way: `stop(b: mut Ball) := b.speed = 0` may change the ball it is given, and `stop(b: Ball)` may not. So when a function you call has no `mut`, your value comes back as it went in.

## A struct inside a struct

Anything that falls has a height and a speed, not only balls. Write that once, as a `Body`, and let a ball use it:

```car
Body := struct
    height: f64
    speed: f64 = 0.0

    fall(self: mut, dt: f64) :=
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
- Give `Ball` a method `bounce(self: mut)` that turns the speed round when the ball is below 0 and still falling.
- Run the fall for 20 steps with a `bounce` inside the loop. Does the ball come back up?
- Give the last `Ball` a field `height` of its own. Which height does `ball.fall(0.1)` change, and what does the compiler warn?

**Next:** [Operators](11-operators.md)
