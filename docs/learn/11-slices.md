# Slices

British trains are sometimes longer than the platform, and only the front carriages open their doors. Often you want just a part of a list too. That part is a slice.

## Cutting one

Each number is how many people sit in a carriage:

```car
train := [12, 30, 8, 25, 40]
print(train[1 .. 3])
print(train[.. 1])
print(train[3 ..])
```

```output
[30, 8, 25]
[12, 30]
[25, 40]
```

- **`train[1 .. 3]`** is carriages 1, 2 and 3. Both ends are included, as in a loop, and positions count from 0.
- **`train[.. 1]`** starts at the beginning, and **`train[3 ..]`** goes on to the end.

## Changing a part

A slice is not a copy. It is the same carriages, only fewer of them. Predict the two lines:

```car
train := [12, 30, 8, 25, 40]

front := mut train[0 .. 2]
for carriage in mut front do
    carriage += 5
print(train)

train[3 ..] = 0
print(train)
```

```output
[17, 35, 13, 25, 40]
[17, 35, 13, 0, 0]
```

- **`mut`** lets `front` change the train. Without it, `front` only looks.
- With its type written, the line is `front: slice List[i64] = mut train[0 .. 2]`.
- **`train[3 ..] = 0`** puts 0 in every carriage of the slice. The last two are empty now.

## Giving one to a function

```car
total(carriages: List[i64]) :=
    people := 0
    for carriage in carriages do
        people += carriage
    return people

board(mut carriages: slice List[i64]) :=
    for carriage in mut carriages do
        carriage += 5

train := [12, 30, 8, 25, 40]
board(train[0 .. 2])
print(train)
print(total(train[0 .. 2]), total(train))
```

```output
[17, 35, 13, 25, 40]
65 130
```

- **`total`** only reads, so it takes a slice or a whole list with nothing extra written.
- **`board`** changes what it is given, so it says **`slice`** to take a part. It still takes a whole train too.

## A slice can't grow

```car
train := [12, 30, 8, 25, 40]
front := mut train[0 .. 2]
front.append(16)
```

```error
error: `front` is a slice of `train`, so it can't change size
 --> program.car:3:1
  |
3 | front.append(16)
  | ^^^^^
  |
lesson: caracal learn slices

found 1 error
```

There is no room for a new carriage after number 2, as number 3 is already coupled there. For a train of its own, write `front := train[0 .. 2].copy()`. That one can grow, and the first train never notices.

## Try it

- Print the last two carriages with `last`, so that it works for a train of any length.
- Write `train[0 .. 1] = train[3 .. 4]`. Predict the train first.
- Write `train[3 ..] = [1, 2, 3]`. What does the message say, and why?
- Take the word `slice` out of `board`. What does Caracal suggest?

**Next:** [Functions as values](12-functions-as-values.md)
