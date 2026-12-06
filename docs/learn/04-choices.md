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

## A short body on the same line

When what runs is one short line, it may follow the `:` straight away:

```car
score := 7
if score > 5: print(1)
else: print(0)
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
if isWarm and not raining:
    print(1)
```

```output
true
1
```

Their type is `bool`, after Boole, whose algebra of true and false they follow. `and` needs both sides true, `or` one of them, and `not` turns one into the other. Python writes `True` and `False`; Caracal writes them in small letters, like every other built-in word.

## Try it

- Change `temperature` so the program prints `3`, then `1`.
- Print `1` when a number is even and `0` when it is odd. (Hint: `n % 2` is the remainder after dividing by 2.)
- Print whether a number is even, as `true` or `false`, with no `if` at all.

**Next:** [Loops](05-loops.md)
