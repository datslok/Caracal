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
print(heights.len())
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
- **`heights.len()`** is how many there are.

A list holds one type, never a mix: numbers, bools, other lists ([the next lesson](10-copies.md) has one), or a type of your own.

## Growing one in a loop

A ball is dropped from 2 metres, and each bounce reaches three quarters of the height before. How many bounces until it stays at half a metre or below? Predict first:

```car
heights := [2.0]
while heights[last] > 0.5 do
    heights.append(heights[last] * 0.75)

print(heights, decimals = 2)
print(heights.len() - 1)
```

```output
[2.00, 1.50, 1.12, 0.84, 0.63, 0.47]
5
```

The list has six heights but only five bounces: the first is where you let go.

A list may start empty too, `squares := []`. The first thing you append says what it holds.

## Taking one out

`remove` takes out the value at a position, and gives it to you. Predict all four lines:

```car
heights := [2.0, 1.4, 0.9, 0.6]
print(heights.remove(1))
print(heights[1])
print(heights)

heights.remove(last)
print(heights)
```

```output
1.4
0.9
[2.0, 0.9, 0.6]
[2.0, 0.9]
```

The later ones each move one place down, so position 1 now holds what was at 2.

It takes a position, not a value: `heights.remove(1)` is the second height, not the height 1.

To take out several, say which. Here every burnt fuse, a 1, goes. Predict both lines:

```car
fuses := [3, 1, 4, 1]
burnt := fuses.removeWhere(f => f == 1)
print(fuses)
print(burnt)
```

```output
[3, 4]
[1, 1]
```

Read `f => f == 1` as "a fuse `f` goes if `f == 1`". Every fuse is asked once, the rest keep their order, and you get back a list of the ones that went.

## Going through one

`for` takes the values one by one. Predict the three lines:

```car
average(xs: List[f64]) :=
    total := 0.0
    for x in xs do
        total += x
    return total / xs.len()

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

## Comparing two

A quiz has an answer key. Predict the three lines:

```car
key := [3, 1, 4, 1]
answers := [3, 1, 4, 2]
print(answers == key)

answers[last] = 1
print(answers == key)

answers.append(5)
print(answers == key, answers != key)
```

```output
false
true
false true
```

- **`answers == key`** asks one question about the whole lists: do they have the same length, and the same value at every position? One wrong answer makes it `false`.
- **The length counts too.** After `append` the first four answers are still right, but there are five of them. No extra credit for answering a question nobody asked.
- **`answers != key`** is always the opposite.

## Smaller at every position

Three boxes, and the most each may weigh in kilos. Predict the three lines:

```car
weights := [21.5, 7.0, 9.8]
limits := [23.0, 8.0, 10.0]
print(weights <= limits)

weights[1] = 8.5
print(weights <= limits, weights > limits)

lowest := [5.0, 1.0, 1.0]
weights[1] = 6.0
print(lowest <= weights <= limits)
```

```output
true
false false
true
```

- **`weights <= limits`** asks the same of every pair: is this box within its limit? One box too heavy makes it `false`.
- **Both can be `false`.** With 8.5 kilos in the second box, not every box is within its limit, but not every box is over it either.
- **`lowest <= weights <= limits`** asks both at once, as in maths.

A fourth box has no limit to be compared with, so the program stops:

```car exit=101
weights := [21.5, 7.0, 9.8]
limits := [23.0, 8.0, 10.0]
weights.append(4.0)
print(weights <= limits)
```

```error
error at run time: `weights` has 4 elements, but `limits` has 3
 --> program.car:4:15
```

`==` would say `false` here, since lists of different lengths aren't the same. But "is the fourth box light enough?" has no answer, and Caracal won't make one up. Two empty lists stop the program too: no boxes, no question.

If having no boxes is fine, say so first:

```car
weights: List[f64] = []
limits: List[f64] = []
print(weights.len() == 0 or weights <= limits)
```

```output
true
```

`or` stops at the first `true`, so with no boxes the weights are never compared.

## One step too far

```car exit=101
marks := [4.0, 5.5, 2.5]
for i in 0 .. marks.len() do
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

Three marks sit at positions 0, 1 and 2, so there is no position 3. Write `0 ..< marks.len()`, which stops just before the length. Caracal checks every position, so a wrong one stops the program instead of reading whatever lies next in memory.

## Try it

- Make a list of the first five squares, starting from `squares := []`.
- Let the ball keep nine tenths of its height instead. How many bounces now? Predict first.
- Write `biggest(xs: List[f64])`, which gives back the largest value. What does it do with an empty list?
- Put `marks.append(mark)` inside `for mark in marks do`. What does the message say, and why?
- Is `[1, 2] == [2, 1]` true? Predict first.
- Is `[1, 5] < [2, 5]` true? Predict first. What about `<=`?
- Write `right(answers: List[i64], key: List[i64])`, which counts how many answers are right. What happens if someone skipped the last question?

**Next:** [The same ship](10-copies.md)
