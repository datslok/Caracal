# Functions

A function is a named calculation: give it values, and it gives back an answer. It is written as in maths, with `:=`.

## A one-line function

Predict what this prints, then run it:

```car
square(x: i64) := x * x

print(square(7))
```

```output
49
```

`x: i64` says that `x` is a whole number. The answer's type is worked out from the calculation, here a whole number too.

## A longer function

When the calculation takes several lines, they go on their own lines, indented under the first, and `return` gives back the answer:

```car
fib(n: i64) :=
    if n < 2 then
        return n
    return fib(n - 1) + fib(n - 2)

for i in 0 .. 10 do
    print(fib(i))
```

```output
0
1
1
2
3
5
8
13
21
34
55
```

`fib` gives the Fibonacci numbers: each is the sum of the two before it. It calls itself, and that works because the `return n` above the call already says what `fib` gives back: a whole number, like `n`. The base case goes first, as in maths: F₀ and F₁, then Fₙ. Call itself before any `return`, and Caracal asks you to write the type of answer after `->`, as in `fib(n: i64) -> i64 :=`.

## Fast and slow

That `fib` is short but slow: `fib(n)` calls itself twice, each of those twice again, so the same numbers are worked out over and over. `fib(40)` makes over 330 million calls. This one walks up once, keeping the last two numbers:

```car
fib(n: i64) :=
    a := 0
    b := 1
    for i in 1 .. n do
        next := a + b
        a = b
        b = next
    return a

print(fib(90))
```

```output
2880067194370816120
```

Ninety steps instead of about 10¹⁹ calls. A better method beats a faster computer.

## Defaults and names

A parameter can have a default, the value it takes when a call leaves it out. Name an argument to skip the ones before it:

```car
speed(time: f64, start: f64 = 0.0, pull: f64 = 9.81) := start + pull * time

print(speed(2.0))
print(speed(2.0, 5.0))
print(speed(2.0, pull = 1.62))
```

```output
19.62
24.62
3.24
```

The last one falls on the Moon. A default is worked out at each call that leaves it out, as if you had written it there, and it may use the parameters to its left: `rectangle(width: f64, height: f64 = width)` makes `rectangle(3.0)` a square. Parameters with defaults come last. An argument without a name goes to the place it stands in: in `speed(2.0, start = 5.0, 1.62)`, the `1.62` stands third, so it is `pull`.

## Try it

- Write `cube(x: i64)` and print `cube(3)`.
- Print `fib(91)` with the fast version, then `fib(92)`. The second stops the program, though the 92nd Fibonacci number fits in an `i64`. Read the message: which sum didn't fit, and why does the loop work it out at all? Caracal stops rather than print a wrong number.

**Next:** [Choices](04-choices.md)
