# Variables

A variable is a name for a value, so a program can keep a number and use it later.

## Making one: `:=`

`:=` makes a new name and gives it a value. It is the maths sign ≔, "is defined as".

```car
seconds := 60 * 60 * 24
print(seconds)
```

```output
86400
```

## Changing one: `=` and `+=`

Once a name exists, `=` gives it a new value, and `+=` adds to the one it has. `-=` and `*=` work the same way; `/=` only on a decimal, since `/` always gives one. Predict what this prints:

```car
apples := 5
apples += 3
print(apples)
apples = 2
print(apples)
```

```output
8
2
```

Two signs for two jobs means a typo can't quietly make a second variable. In Python, `aples = 2` makes a new variable and leaves `apples` as it was; in Caracal, `aples = 2` is an error, because `aples` was never made.

## Whole numbers and decimals

Every value has a *type*: what kind of thing it is. A variable gets its type from its first value: `5` makes a whole number, an `i64`, and `5.0` a decimal, an `f64`. (The names say how they are stored: an *i*nteger or a *f*loating-point number, in 64 bits.) You can also write the type yourself:

```car
speed: f64 = 3
print(speed)
```

```output
3.0
```

A written number takes the type it meets, so the `3` here becomes the decimal 3.0.

A whole number in a variable does the same wherever a decimal is expected:

```car
laps := 4
distance: f64 = laps
print(distance, laps)
```

```output
4.0 4
```

`laps` itself stays whole. The other way is an error, since 2.5 could become 2 or 3: you say which, with `floor` or `round`.

## Try it

- Predict what this prints, then run it: `total := 10`, `total -= 4`, `total *= 3`, `print(total)`.
- Make a variable for your age in years and print it in days (leap years aside).

**Next:** [Functions](03-functions.md)
