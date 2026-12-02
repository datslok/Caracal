# Your first program

A Caracal program is a text file of instructions, run from the top line down. Its name ends in `.car`.

## Running it

Write this line into a file called `first.car`, then run it from a terminal with `caracal run first.car`:

```car file=first.car
print(42)
```

```output
42
```

`print` writes what is in its brackets on a line of its own. `caracal run` first turns the file into a real program for your computer (that is *compiling*), then starts it. The second time you run an unchanged file, Caracal reuses the program it already made, so it starts at once.

## Sums

`print` can show the answer to a sum. Before you look below, predict what this prints:

```car
print(2 + 3 * 4)
print(7 / 2)
print(7 // 2)
print(7 % 2)
```

```output
14
3.5
3
1
```

- **The usual order of operations:** `*` goes before `+`, as on paper, so the first line is 2 + 12.
- **`/` is real division:** 7 / 2 is 3.5, even between whole numbers.
- **`//` divides and rounds down,** and `%` gives what is left over: 7 is 3 twos and 1 left.

## Decimals are almost exact

```car
print(1 / 3)
print(0.1 + 0.2)
```

```output
0.3333333333333333
0.30000000000000004
```

A computer keeps a decimal in binary, with about 16 digits. One third doesn't fit in 16 digits in any base we use, and neither do 0.1 and 0.2 in binary, so the last digit can be off. Python prints the very same digits. Caracal shows the shortest digits that give back exactly the number it holds, instead of rounding the difference out of sight.

## Try it

- Make the program print the number of seconds in a day.
- What does `print(-7 // 2)` print? Predict first: rounding *down* goes towards minus infinity.

**Next:** [Variables](02-variables.md)
