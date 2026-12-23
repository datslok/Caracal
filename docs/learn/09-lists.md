# Lists

One height is a variable. Six heights are a list: many values in a row, under one name.

## Making one

```car
heights := [2.0, 1.4, 0.9]
print(heights)
print(heights[0], heights[last])

heights[1] = 1.5
heights.append(0.6)
print(heights)
print(len(heights))
```

```output
[2.0, 1.4, 0.9]
2.0 0.9
[2.0, 1.5, 0.9, 0.6]
4
```

- **`heights[0]`** is the first one. Positions count from 0: they say how many steps to take from the start, and the first needs none.
- **`heights[last]`** is the last one, however long the list is.
- **`heights[1] = 1.5`** changes one, and **`append`** adds one at the end.
- **`len(heights)`** is how many there are.

A list holds one type: all numbers, or all bools, never a mix.

## Growing one in a loop

A ball is dropped from 2 metres, and each bounce reaches three quarters of the height before. How many bounces until it stays at half a metre or below? Predict first:

```car
heights := [2.0]
while heights[last] > 0.5 do
    heights.append(heights[last] * 0.75)

print(heights, decimals = 2)
print(len(heights) - 1)
```

```output
[2.00, 1.50, 1.12, 0.84, 0.63, 0.47]
5
```

The list has six heights but only five bounces: the first is where you let go.

A list may start empty too, `squares := []`. The first thing you append says what it holds.

## Going through one

`for` takes the values one by one. Predict the three lines:

```car
average(xs: List[f64]) :=
    total := 0.0
    for x in xs do
        total += x
    return total / len(xs)

marks := [4.0, 5.5, 2.5]
print(average(marks))

for mark in mut marks do
    mark += 1
print(marks)
print(average(marks))
```

```output
4.0
[5.0, 6.5, 3.5]
5.0
```

- **`List[f64]`** is the type: a list of decimals.
- **`for x in xs`** only looks at each value. **`for mark in mut marks`** may change them, and here every mark goes up by one, a popular teacher's method.

## One step too far

```car exit=101
marks := [4.0, 5.5, 2.5]
for i in 0 .. len(marks) do
    print(i, marks[i])
```

```output
0 4.0
1 5.5
2 2.5
```

```error
error at run time: index 3 is out of range for a list of length 3
 --> program.car:3:19
```

Three marks sit at positions 0, 1 and 2, so there is no position 3. Write `0 ..< len(marks)`, which stops just before the length. Caracal checks every position, so a wrong one stops the program instead of reading whatever lies next in memory.

## Try it

- Make a list of the first five squares, starting from `squares := []`.
- Let the ball keep nine tenths of its height instead. How many bounces now? Predict first.
- Write `biggest(xs: List[f64])`, which gives back the largest value. What does it do with an empty list?
- Put `marks.append(mark)` inside `for mark in marks do`. What does the message say, and why?

**Next:** [Functions as values](10-functions-as-values.md)
