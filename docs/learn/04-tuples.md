# Tuples

A tuple is several values in one, written in brackets: `(3, 20)`. It is maths' ordered pair, and it may have three parts or more.

## Two answers from one function

How long is a film of 200 minutes, in hours and minutes? That is one question with two answers, so the function gives back a tuple. Predict what this prints, then run it:

```car
split(total: i64) := (total // 60, total % 60)

hours, minutes := split(200)
print(hours)
print(minutes)
```

```output
3
20
```

The names on the left take the parts in order: `hours` the first, `minutes` the second. This is called *unpacking*. Write `_` for a part you don't need: `_, minutes := split(200)`.

## Keeping it whole

A tuple can also stay in one variable. Its parts are then read by their place, counted from 0, and changed like any variable:

```car
film := (3, 20)
print(film)
print(film[0])
film[1] += 5
print(film)
```

```output
(3, 20)
3
(3, 25)
```

## Naming the parts

Is `film[0]` the hours or the minutes? Give the parts names, and nobody has to remember:

```car
split(total: i64) := (hours := total // 60, minutes := total % 60)

film := split(200)
print(film)
print(film.hours)
```

```output
(hours := 3, minutes := 20)
3
```

Name every part or none. Named parts still unpack in order, into any names you like.

## Changing several variables at once

With several names on the left, the right side needs no brackets. All of it is worked out before anything changes, so this swaps two values:

```car
a, b := 1, 2
a, b = b, a
print(a, b)
```

```output
2 1
```

On two lines, `a = b` and then `b = a`, both would end as 2: the 1 is gone before `b` can take it.

The fast Fibonacci from the last lesson needed a third variable, `next`, for the same reason. Now it doesn't:

```car
fib(n: i64) :=
    a, b := 0, 1
    for i in 1 .. n do
        a, b = b, a + b
    return a

print(fib(90))
```

```output
2880067194370816120
```

## Try it

- In that `fib`, split `a, b = b, a + b` into two lines, `a = b` and `b = a + b`. Predict `fib(10)` first. Which famous numbers does it give now?
- Write `clock(total: i64)`, which turns seconds into hours, minutes and seconds. `clock(10000)` is `(2, 46, 40)`.
- With `a, b, c := 1, 2, 3`, move every value one place to the left in one line, so that `print(a, b, c)` prints `2 3 1`.

**Next:** [Choices](05-choices.md)
