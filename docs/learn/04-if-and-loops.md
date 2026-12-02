# Choices and loops

A program can choose what to do, and do something many times.

## `if`, `elif` and `else`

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

## `for`: a counted loop

```car
for i in 1 .. 5:
    print(i * i)
```

```output
1
4
9
16
25
```

`1 .. 5` is 1, 2, …, 5, both ends included, as written in maths. `0 ..< 5` stops before 5: 0, 1, 2, 3, 4.

## `while`: a loop with a condition

```car
amount := 1
years := 0
while amount < 1000:
    amount *= 2
    years += 1
print(years)
```

```output
10
```

Something that doubles every year passes a thousand in ten years. A `while` loop runs as long as its condition is true, so it fits when you don't know the number of rounds in advance.

## Leaving early: `break` and `continue`

`break` leaves the loop; `continue` skips to its next round. Predict which numbers this prints:

```car
for i in 1 .. 10:
    if i == 3:
        continue
    if i > 5:
        break
    print(i)
```

```output
1
2
4
5
```

## Try it

- Print the numbers from 10 down to 1. (Hint: a `while` loop, and `-=`.)
- How many years does a doubling take to pass a million? Predict first.

**Next:** [Reading an error](05-errors.md)
