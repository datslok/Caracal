# Tables

You have seen `print` take several values, with a space between them. Two options turn that into a table.

## `decimals` and `width`

Something is dropped from a tower. Each line shows the time in seconds and how far it has fallen in metres:

```car
for i in 1 .. 4 do
    t := i / 2
    print(t, 9.81 * t^2 / 2, decimals = 2, width = 6)
```

```output
  0.50   1.23
  1.00   4.91
  1.50  11.04
  2.00  19.62
```

- **`decimals = 2`** shows two digits after the point, rounded. Only what is printed changes; the number itself keeps all its digits.
- **`width = 6`** pushes each value to the right until it fills at least 6 characters. With the same number of decimals, the points stand in a line.

A number too long for its column is still printed whole, so a row can stick out, but never lie.

## The options are only names

Predict what this prints:

```car
decimals := 1
print(2.5, decimals)
print(2.5, decimals = 3)
```

```output
2.5 1
2.500
```

With `=`, `decimals` is `print`'s option. Without it, it is your own variable, one more value to print.

## Try it

- Take the options out of the first program, one at a time. What does each one do for the table?
- Print a table of `n`, `sqrt(n)` and `n^2` for `n` from 1 to 10. Whole numbers stay whole, whatever `decimals` says.

**Next:** [Functions as values](09-functions-as-values.md)
