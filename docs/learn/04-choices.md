# Choices

A program can choose what to do: run some lines only when a condition is true.

## `if`, `elif` and `else`

Predict what this prints, then run it:

```car
temperature := 23

if temperature < 10:
    print(1)
elif temperature < 25:
    print(2)
else:
    print(3)
```

```output
2
```

The lines indented under `if` run only when its condition is true. `elif` ("else if") is tried next, and `else` catches the rest. The `:` ends the line that asks; the indentation shows what belongs to it.

Only the first true condition counts: 23 is less than 25, so `2` is printed, and `else` is never reached.

## Try it

- Change `temperature` so the program prints `3`, then `1`.
- Print `1` when a number is even and `0` when it is odd. (Hint: `n % 2` is the remainder after dividing by 2.)

**Next:** [Loops](05-loops.md)
