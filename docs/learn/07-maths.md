# Maths functions

The everyday functions of maths are built in: write their names and they work.

## Roots, sines and cosines

Predict the first answer, then run it:

```car
print(sqrt(3.0^2 + 4.0^2))

angle := 60 * π / 180
print(50 * sin(angle))
```

```output
5.0
43.30127018922193
```

`sqrt` is the square root, so the first answer is Pythagoras: walk 3 km east and 4 km north, and you are 5 km from home. `√(x)` means the same as `sqrt(x)`.

The second is the height of a kite on a tight 50 m string, 60 degrees up from the ground. `sin` and `cos` take the angle in radians, where half a turn is π, so degrees are multiplied by π / 180 first. `π` is built in too; type `pi` if your keyboard has no Greek.

## Making a decimal whole

There are three ways to turn 2.7 into a whole number, so you say which one you mean. Round brackets put several values on one line. Predict all nine numbers:

```car
print((floor(2.7), round(2.7), trunc(2.7)))
print((floor(-2.7), round(-2.7), trunc(-2.7)))
print((round(0.5), round(1.5), round(2.5)))
```

```output
(2, 3, 2)
(-3, -3, -2)
(0, 2, 2)
```

- **`floor` goes down,** so -2.7 becomes -3.
- **`round` goes to the nearest.** Exactly halfway, it picks the even neighbour, so halves go up as often as down and a long sum of rounded numbers doesn't drift.
- **`trunc` cuts the decimals off,** which is towards 0: -2.7 becomes -2.

## Staying inside limits: `clamp`

A lamp's brightness goes from 0 to 255. This turns it up three times:

```car
brightness := 200
for i in 1 .. 3:
    brightness = clamp(brightness + 40, 0 .. 255)
    print(brightness)
```

```output
240
255
255
```

`clamp(x, 0 .. 255)` gives `x` while it is inside the interval, and the nearest end when it isn't. The lamp stops at 255, however long you lean on the button.

## Try it

- How high is the kite at 30 degrees? Predict first: is it half of the height at 60?
- Turn the lamp down by 90 three times instead.
- `x^3` gives the decimal nearest to the true cube. `fastPower(x, 3)` only multiplies, which is faster but may be a few last digits off. Print both for `x := 1.3`.
- Run `examples/projectile.car`, a ball thrown at 45 degrees. Which angle throws it farthest?

**Next:** [Tables](08-tables.md)
