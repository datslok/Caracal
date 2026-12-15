# Loops

A loop does something many times, without writing it out again.

## `for`: a counted loop

```car
for i in 1 .. 5 do
    print(i * i)
```

```output
1
4
9
16
25
```

`1 .. 5` is 1, 2, …, 5, both ends included, as written in maths. `0 ..< 5` stops before 5: 0, 1, 2, 3, 4. `do` ends the first line, and the lines indented under it run each round.

When only the number of rounds matters, write `_` instead of a name: `for _ in 1 .. 3 do` runs its block three times.

## `while`: a loop with a condition

```car
amount := 1
years := 0
while amount < 1000 do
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
for i in 1 .. 10 do
    if i == 3 then
        continue
    if i > 5 then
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

**Next:** [Reading an error](06-errors.md)
