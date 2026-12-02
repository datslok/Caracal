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
fib(n: i64) -> i64 :=
    if n < 2:
        return n
    return fib(n - 1) + fib(n - 2)

for i in 0 .. 10:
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

`fib` gives the Fibonacci numbers: each is the sum of the two before it. It calls itself, so it writes its type of answer, `-> i64`, "gives back a whole number"; Caracal doesn't yet work that out from a calculation that depends on itself.

## Fast and slow

That `fib` is short but slow: `fib(n)` calls itself twice, each of those twice again, so the same numbers are worked out over and over. `fib(40)` makes over 330 million calls. This one walks up once, keeping the last two numbers:

```car
fib(n: i64) :=
    a := 0
    b := 1
    for i in 1 .. n:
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

## Try it

- Write `cube(x: i64)` and print `cube(3)`.
- Print `fib(91)` with the fast version, then `fib(92)`. The second stops the program, though the 92nd Fibonacci number fits in an `i64`. Read the message: which sum didn't fit, and why does the loop work it out at all? Caracal stops rather than print a wrong number.

**Next:** [Choices and loops](04-if-and-loops.md)
