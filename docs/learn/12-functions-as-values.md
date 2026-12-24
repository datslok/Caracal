# Functions as values

A number can be given to a function. So can another function. That is what you need for "the area under *any* curve".

## A function that takes a function

`area` adds up thin strips under a curve. Which curve? You give it one, as `f`:

```car
area(f: f64 -> f64, a: f64, b: f64) :=
    width := (b - a) / 1000
    total := 0.0
    for i in 0 ..< 1000 do
        total += f(a + (i + 0.5) * width) * width
    return total

print(area(sin, 0, π), decimals = 2)
print(area(x => x^2, 0, 3), decimals = 2)
```

```output
2.00
9.00
```

- **`sin`** has a name already, so its name is enough, without `( )`.
- **`x => x^2`** is a function with no name, "x maps to x²". On paper it is x ↦ x², and you may write `↦` too.
- **`f: f64 -> f64`** says what `f` must be, f: ℝ → ℝ: a decimal goes in and a decimal comes out. You may leave it out.

Several inputs go in brackets: `(x, y) => x + y`.

## A function that gives nothing back

Some functions do something instead of giving an answer. `show` prints a number and its double, and that is all:

```car
show(x: f64) := print(x, 2 * x)

callOnAll(xs: List[f64], f: f64 -> nothing) :=
    for x in xs do f(x)

twice(f: () -> nothing) :=
    f()
    f()

callOnAll([1.0, 2.5], show)
twice(() => print(42))
```

```output
1.0 2.0
2.5 5.0
42
42
```

- **The arrow reads "gives back",** so `f64 -> nothing` takes a decimal and gives nothing back.
- **`()`** means no inputs, as in the call `f()`. So `() -> nothing` takes nothing and gives nothing back; it can still print.
- **`show` may say it itself,** `show(x: f64) -> nothing := print(x, 2 * x)`, or leave it out as here.
- **A function that does give an answer** may be given too: `callOnAll` then drops the answer.

## It keeps what it was made with

An unnamed function can use your variables. Predict what this prints:

```car
k := 2
double := x => k * x
print(double(10))
k = 5
triple := x => (k - 2) * x
print(k, triple(10))
```

```output
20
5 30
```

`double` took the 2 with it when it was made, so it stays x ↦ 2x whatever happens to `k`. If you call `double` again after `k = 5`, Caracal warns you that `k` has changed since.

## Try it

- Find the area under `x => x^3` from 0 to 2. What should it be?
- Add `print(double(10))` as the last line of the second program, and read the warning.
- Write `twice(f, x) := f(f(x))`. What is `twice(x => x * 10, 7)`?

**Next:** [Structs](13-structs.md)
