# Caracal

Caracal is a programming language that reads like Python and is written like maths, made to run like C++. The motto is *fast and easy*, after the wild cat that leaps straight up and catches birds in mid-air.

Here is a ball thrown at 45 degrees:

```
const g := 9.81                 # gravity, m/s²
const dt := 0.001               # the length of one step, s

speed := 20.0
angle := 45 * π / 180
x, y := 0.0, 0.0
vx, vy := speed * cos(angle), speed * sin(angle)

step := 0
while y >= 0 do
    if step % 500 == 0 then
        print(step * dt, x, y, decimals = 2, width = 6)
    vy -= g * dt
    x += vx * dt
    y += vy * dt
    step += 1

print(x, speed² * sin(2 * angle) / g, decimals = 2)
```

It prints the time, how far the ball has flown and how high it is:

```
  0.00   0.00   0.00
  0.50   7.07   5.84
  1.00  14.14   9.23
  1.50  21.21  10.17
  2.00  28.28   8.65
  2.50  35.36   4.69
40.77 40.77
```

The last line is where the ball landed, beside where the formula v² sin(2θ) / g says it should. They agree, which is always a relief.

## Why Caracal?

What would a programming language look like if we designed it from first principles today, free to reconsider decisions made decades ago?

Caracal starts with the way a physicist works. Write down a model, run a small experiment, then see what happens when you scale it up. The goal is to keep the equations recognisable and let the same code grow from an afternoon experiment into a fast native simulation.

Here's how two bodies pull on each other in the [solar system example](examples/planets.car):

```
pull(mut a: Body, mut b: Body, dt: f64) :=
    gap := b.position - a.position
    push := gap * (G * dt / gap.length()^3)
    a.velocity += push * b.mass
    b.velocity -= push * a.mass
```

You can see the physics in the last two lines. Each body accelerates towards the other in proportion to the other's mass. You can also see what the function may change before reading a single equation. Both bodies are marked `mut`. The time step is read-only.

That's the design we're aiming for throughout Caracal. Make the important decisions visible, give the compiler the work it can reliably do for you, and let a few rules carry a long way.

## What makes it different

- **Written like maths:** `x := 5` says "x is defined as 5", and `square(x) := x²` is f(x) ≔ x². `1 .. n` counts 1, 2, …, n, and `0 < x ≤ 1`, `x ∈ 0 .. 10`, `√(x)` and `θ` mean what they mean on paper. Every symbol has a plain way to type it: `<=`, `in`, `sqrt`.
- **Honest numbers:** a whole number that grows too large for its type stops the program with a message. It never quietly becomes a wrong one.
- **Correctly rounded maths:** `sin`, `cos` and `^` give the decimal nearest to the true answer.
- **No garbage collector, and nothing to free by hand:** every list has one owner, and its memory is given back right after its last use. So a game never pauses to tidy up.
- **Small programs:** `print(42)` becomes an 8 KB `.exe` that needs no C library.
- **Messages that help:** Caracal checks the whole program before it runs, points at each mistake and suggests a fix where it can:

```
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

## Learn Caracal

Short lessons, one page each, with programs to predict and then run. To run them, [build Caracal](#build-and-run) first; `caracal learn` then shows them in your terminal too.

1. [Your first program](docs/learn/01-first-program.md): running it, sums, decimals
2. [Variables](docs/learn/02-variables.md): `:=` makes one, `=` changes it
3. [Functions](docs/learn/03-functions.md): written as in maths
4. [Choices](docs/learn/04-choices.md): `if`, `true` and `false`
5. [Loops](docs/learn/05-loops.md): `for` and `while`
6. [Reading an error](docs/learn/06-errors.md): what the messages tell you
7. [Maths functions](docs/learn/07-maths.md): roots, sines, rounding
8. [Tables](docs/learn/08-tables.md): numbers in neat columns
9. [Lists](docs/learn/09-lists.md): many values under one name, and loops over them
10. [The same ship](docs/learn/10-copies.md): `mut` follows a change, `.copy()` keeps the old value
11. [Functions as values](docs/learn/11-functions-as-values.md): `x => x^2`, and giving one function to another
12. [Structs](docs/learn/12-structs.md): your own types, with fields and methods
13. [Operators](docs/learn/13-operators.md): `+` and `<` for your own types
14. [Interfaces](docs/learn/14-interfaces.md): one function for every type that can do something
15. [Blanks](docs/learn/15-blanks.md): `[T]`, one function or struct for many types

- **Whole programs:** [examples/](examples/), from the Fibonacci numbers to a [small solar system](examples/planets.car) and a [quantum wave through two slits](examples/interference.car)
- **Coming from Python?** [What's different, by topic](.claude/rules/caracal.md). It is written for AI agents and includes features that aren't built yet.

## What it's for

- **Games and simulations** that need every bit of speed.
- **Apps for ClowderOS,** as its native language.
- **Quick prototyping, the way physicists use Python:** a script with no ceremony and a plot at the end, except that the prototype is already fast enough to grow into the real simulation.

## Where things stand

Caracal is young: good for small programs with numbers, not yet for a game.

- **Works today, on Windows:** whole numbers and decimals of every size from `i8` to `f64`, variables and constants, `if` and loops, functions with default and named arguments, functions as values (`x => x^2`), tuples, structs with methods and operators of their own, a struct lending another's fields and methods (`use motion: Body`), interfaces, functions and structs with a blank (`Pair[T]`), intervals, the everyday maths functions, tables of numbers, and lists that grow, of numbers, structs or other lists (`print(grid, aligned = true)` lines up the columns), also as a struct's fields; a function or method may be given any of these to read, change or keep (`keep mesh: Mesh`, to store it or give it back as the caller's own, and `scrap(keep self)` for a method using up its own value; `f: keep List[f64] -> i64` for a function that does, `f: mut List[f64] -> nothing` for one that may change it, `f: f64 -> nothing` for one giving nothing back), and may give back a new list, or a struct or tuple holding some, or one it was given or a part of it, which the caller then reads where it lies. A slice reads or changes part of a list where it lies, `u[1 .. last - 1]`, `part := mut u[1 .. 3]`, also given to a function that changes its numbers, `double(u[0 .. 2])`, two of one list side by side, `addTo(u[0 .. 2], u[3 .. 5])`; a list or one number written into it at once, `u[1 .. 3] = [7, 8, 9]`, `u[1 .. 3] = 0`, `u[0 .. 2] = u[1 .. 3]` shifting a list along; one an `if` picked, `lane := if fast then mut speeds[.. 2] else mut rest[1 ..]`, changes the list of the side that ran; and one a function gave back, `middle(u)[0] = 99`, changes `u`, as a struct does, `pick(fleet, 1).fuel = 9`, a row, `row(grid, 1).append(5)`, or a number, `cell(u, 1) = 99`; a function's first line may say so, `-> mut List[i64]`, or `-> mut slice List[i64]` for a slice, which can't grow.
- **Next:** the rest of slices (a function's type and an interface saying they take one, `mut slice`), random numbers and text, with a thousand particles bouncing in a box as the goal.
- **Later:** modules, whole-array maths, plotting, then Linux and ClowderOS.

One big idea is decided but not built: **whole-array maths and plots.** This pendulum is the goal, and doesn't run yet:

```
# Damped pendulum: a quick look
g := 9.81
length := 1.0
damping := 0.3
dt := 0.001

t := linspace(0, 20, 20_000)
θ := zeros(len(t))
θ[0] = 1.2
ω := 0.0

for i in 1 ..< len(t) do
    α := -(g / length) * sin(θ[i - 1]) - damping * ω
    ω += α * dt
    θ[i] = θ[i - 1] + ω * dt

plot(t, θ)
```

## Build and run

On Windows, with Git, Python, [MSYS2](https://www.msys2.org) and these UCRT64 packages:

```
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-llvm mingw-w64-ucrt-x86_64-lld mingw-w64-ucrt-x86_64-clang
```

LLVM, lld and Clang must be 23.1 (the build asks for that version, [docs/architecture/build.md](docs/architecture/build.md)). If an old package list offers another, install them by version from MSYS2's repository with `pacman -U`.

Then, from the repo root in PowerShell, with `C:\msys64\ucrt64\bin` first on the `PATH` and none of MSYS2's other folders:

```
cmake --preset release
ninja -C build/release
build/release/caracal.exe --version
```

The first command configures once, downloading Unicode's data files (5.7 MB) and, through git, the parts of LLVM's C library the maths uses (about 13 MB), once, so it needs the internet; the second builds `caracal.exe` and `tests.exe`. Python turns Unicode's files into tables. `cmake --preset debug` and `ninja -C build/debug` make a build for the debugger. More in [docs/architecture/build.md](docs/architecture/build.md).

To run a program, or build one to keep:

```
build/release/caracal.exe run examples/fib.car              # builds it, or finds it in the cache, and runs it
build/release/caracal.exe build examples/fib.car -o fib.exe # writes fib.exe; without -o, into the current folder
build/release/caracal.exe settings                          # every setting, such as --set timeout=10
```

Built programs are kept in `%LOCALAPPDATA%\caracal`, and ones unused for 5 days are deleted by themselves. `caracal run`'s exit code is the program's, 101 after a run-time error, 1 when the code has mistakes, and 124 when `--set timeout` stopped it.

- **Tests:** `powershell -File tools/visible_tests.ps1` builds, then runs every test and check, its progress shown in a window.
- **Git's hooks:** run `git config core.hooksPath tools/githooks` once per clone, so every commit is checked for personal details and broken docs.

## How it's built

- **The compiler** is written in C++23. Once Caracal can carry a program that big, the compiler is rewritten in Caracal itself.
- **LLVM** turns Caracal into machine code, for Windows today. Linux and ClowderOS come later, and the same functions on the GPU are a goal.

## Read more

- [The design](docs/DESIGN.md): every decision about the language, with examples and reasons
- [The roadmap](ROADMAP.md): what's built and what comes next
- [How the compiler works](docs/architecture/compiling.md): from a `.car` file to an `.exe`
- [Every doc](docs/INDEX.md), research included

## Licence

None yet: one is chosen once Caracal is usable. Until then you're welcome to read the code, but there is no permission to reuse it.
