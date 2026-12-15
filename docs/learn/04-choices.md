# Choices

A program can choose what to do: run some lines only when a condition is true.

## `if`, `elif` and `else`

Predict what this prints, then run it:

```car
temperature := 23

if temperature < 10 then
    print(1)
elif temperature < 25 then
    print(2)
else
    print(3)
```

```output
2
```

The lines indented under `if` run only when its condition is true. `elif` ("else if") is tried next, and `else` catches the rest. `then` ends the line that asks; the indentation shows what belongs to it.

Only the first true condition counts: 23 is less than 25, so `2` is printed, and `else` is never reached.

## A short body on the same line

When what runs is one short line, it may follow the `then` or the `else` straight away:

```car
score := 7
if score > 5 then print(1)
else print(0)
```

```output
1
```

Only one line fits there, and never another `if`, `while` or `for`: those start on the line below, indented.

## `true` and `false`

A condition is a value of its own: `true` or `false`. It can be kept in a variable and printed:

```car
temperature := 23
isWarm := temperature > 20
raining: bool = false
print(isWarm)
if isWarm and not raining then
    print(1)
```

```output
true
1
```

Their type is `bool`, after Boole, whose algebra of true and false they follow. `and` needs both sides true, `or` one of them, and `not` turns one into the other. Python writes `True` and `False`; Caracal writes them in small letters, like every other built-in word.

## Choosing between two values

Sometimes the choice is only which value to use. That fits on one line:

```car
temperature := 23
fans := if temperature > 20 then 2 else 0
print(fans)
```

```output
2
```

It reads as it looks: if it's warm then 2, else 0. Only the chosen side is worked out. Python writes the value first, `2 if temperature > 20 else 0`; Caracal asks the question first, as the long `if` does.

Beside a `+` or a `*`, the choice goes in brackets, to show how far it reaches; so does a sum after `else`. Between `then` and `else` a sum needs none:

```car
won := false
print(10 + (if won then 5 else 0))
print(if won then 10 + 5 else 0)
```

```output
10
0
```

With three values or more, give each a line, as on paper. The first true condition counts, as with `elif`:

```car
sign(x) :=
    if x > 0 then 1
    else if x == 0 then 0
    else -1

print(sign(7), sign(0), sign(-2.5))
```

```output
1 0 -1
```

A function that is just one value needs no `return`, on the same line or below.

## A long line

A long formula may go on to the next line, if that line is indented and an operator stands between the two:

```car
kinetic := 12
potential := 30
friction := 2
total := kinetic
    + potential
    - friction
print(total)

if total > 10
        and friction < 5 then
    print(1)
```

```output
40
1
```

The operator may also end the line, as in `kinetic +`. The rest of a long `if` is indented further than the lines it decides about, so the two are easy to tell apart.

## Try it

- Change `temperature` so the program prints `3`, then `1`.
- Print `1` when a number is even and `0` when it is odd. (Hint: `n % 2` is the remainder after dividing by 2.)
- Write `biggest(a, b)`, which gives the larger of two numbers, in one line.
- Print whether a number is even, as `true` or `false`, with no `if` at all.

**Next:** [Loops](05-loops.md)
