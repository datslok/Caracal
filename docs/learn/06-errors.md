# Reading an error

Every programmer writes mistakes; the skill is reading what the computer says about them. Caracal checks the whole program before it runs, so most mistakes are found before anything happens.

## A typo

Here `fib` is misspelt on the last line:

```car file=fib.car
fib(n: i64) -> i64 :=
    if n < 2 then
        return n
    return fib(n - 1) + fib(n - 2)

for i in 0 .. 10 do
    print(fibb(i))
```

```error
error: `fibb` isn't defined
 --> fib.car:7:11
  |
7 |     print(fibb(i))
  |           ^^^^
  |
help: did you mean `fib`? It's defined on line 1
  |
7 |     print(fib(i))
  |           ~~~
lesson: caracal learn variables

found 1 error
```

Read it from the top:

- **What is wrong:** `fibb` isn't defined, so Caracal doesn't know the name.
- **Where:** `fib.car:7:11` is the file, line 7, column 11. The line is shown below, and `^^^^` points at the word.
- **A fix:** `help:` guesses that you meant `fib`, a name close to `fibb`, and shows the line as it would be, `~~~` under the change.
- **A lesson:** `lesson:` names the page that teaches what went wrong; type `caracal learn variables` to read it.
- **How many:** the last line counts the mistakes. Caracal reports every one it finds, so you can fix them all in one go.

Nothing ran, so nothing was printed: a program with mistakes is never started.

## A mistake while running

Some mistakes can only be found while the program runs, such as dividing by a number that turns out to be zero:

```car exit=101
people := 0
print(12)
print(12 // people)
```

```output
12
```

```error
error at run time: division by zero
 --> program.car:3:10
```

The program ran until line 3, so the first `12` was printed. Then it stopped with the place of the mistake, and the exit code 101, which tells other programs it ended in an error.

## Try it

- Misspell `print` as `prnt` and read the message.
- Use a name before making it: `print(total)` on the first line, `total := 5` on the next.

**Next:** [Maths functions](07-maths.md)
