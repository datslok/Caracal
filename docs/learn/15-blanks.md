# Blanks

`biggest(a, b)` works the same for whole numbers, decimals and masses. A blank, `T`, writes it once for every type that has what it needs.

## A function with a blank

```car
Mass := struct
    kg: f64

(a: Mass) < (b: Mass) := a.kg < b.kg

biggest[T: Ordered](a: T, b: T) :=
    if a > b then return a
    return b

print(biggest(Mass(2), Mass(7)))
print(biggest(3, 1))
```

```output
Mass(kg = 7.0)
3
```

- **`[T: Ordered]`** reads "for any type `T` that is ordered". `Ordered` is a built-in interface: numbers fit it, and so does every struct with a `<`.
- **`a: T, b: T`** says both are of that one type, so a mass is never compared with a number.
- **Caracal makes one version per type it is called with,** as fast as if you had written each by hand.

## A struct with a blank

A pair of anything is one struct with a blank. Predict the three lines:

```car
Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Pair[T] := struct
    first: T
    second: T

    swapped(self) := Pair(self.second, self.first)
    total(self) where T: Adds := self.first + self.second

[T: Adds](a: Pair[T]) + (b: Pair[T]) := Pair(a.first + b.first, a.second + b.second)

wholes := Pair(1, 2)
print(wholes + Pair(10, 20))
print(wholes.swapped().total())
p: Pair[f64] = Pair(1, 2)
print(p)
```

```output
Pair(first = 11, second = 22)
3
Pair(first = 1.0, second = 2.0)
```

- **`Pair(1, 2)` is a `Pair[i64]`:** `T` is worked out from what you build it with. Where a `Pair[f64]` is expected, the same `Pair(1, 2)` holds decimals.
- **An operator's blank comes first,** as it has no name to go after: `[T: Adds](a: Pair[T]) + ...`.
- **`where T: Adds`** asks more of `T` for one method only. Every pair can be swapped, but only some can be added up.

## Only where it fits

A pair of bools is fine. Adding it up is not:

```car
Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Pair[T] := struct
    first: T
    second: T

    swapped(self) := Pair(self.second, self.first)
    total(self) where T: Adds := self.first + self.second

yesNo := Pair(true, false)
print(yesNo.swapped())
print(yesNo.total())
```

```error
error: a bool doesn't implement `Adds`: `+` isn't defined for a bool and a bool
  --> program.car:13:7
   |
13 | print(yesNo.total())
   |       ^^^^^
   |
help: `Adds` asks for `(a: ThisType) + (b: ThisType) -> ThisType`
lesson: caracal learn interfaces

found 1 error
```

A function that takes any pair needs no blank: `firstOf(p: Pair) := p.first`. Write `[T]` only when you need to name the type, as in `(a: Pair[T]) + (b: Pair[T])`, where both pairs must be of one kind.

## A blank in a function's type

A function given to another may have a blank in its type too. Predict the five lines:

```car
apply[T](f: T -> T, x: T) := f(x)

made[T](f: () -> T) -> T :=
    result := f()
    print(0)
    return result

greet() := print(42)

print(apply(x => x * 2, 3))
print(made(() => 2.5))
made(greet)
```

```output
6
0
2.5
42
0
```

- **`apply(x => x * 2, 3)`:** the `3` says `T` is an `i64`, so `x` is one too, even though the function comes first.
- **`f: () -> T`** takes a function with no inputs; what it gives says what `T` is.
- **`made(greet)`:** `greet` gives nothing, so `T` is nothing. `result` holds it, and that costs nothing.

## Try it

- Write `double[T: Adds](x: T) := x + x` and call it with `21`, `1.25` and `(3, 4)`. Which one fails, and why?
- Delete the line `print(yesNo.total())`. What does the program print now?
- Give `Pair` a method `biggest(self) where T: Ordered`, and call it on `Pair(3, 8)`.
- Write `passTo[T, U](x: T, f: T -> U) := f(x)`. What is `U` in `passTo(3, x => x / 2)`?
