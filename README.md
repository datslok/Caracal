# Caracal

Caracal is a programming language that reads like Python and is written like maths, made to run like C++. The motto is *fast and easy*, after the wild cat that leaps straight up and catches birds in mid-air.

Caracal is young: it runs on Windows, and is good for small programs with numbers, not yet for a game. [What works today](#where-things-stand)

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
    push := gap * (G * dt / gap.length()³)
    a.velocity += push * b.mass
    b.velocity -= push * a.mass
```

You can see the physics in the last two lines. Each body accelerates towards the other in proportion to the other's mass. You can also see what the function may change before reading a single equation. Both bodies are marked `mut`. The time step is read-only.

That's the design we're aiming for throughout Caracal. Make the important decisions visible, give the compiler the work it can reliably do for you, and let a few rules carry a long way.

## What makes it different

- **Written like maths:** `x := 5` says "x is defined as 5", and `square(x) := x²` is f(x) ≔ x². `1 .. n` counts 1, 2, …, n, and `0 < x ≤ 1`, `x ∈ 0 .. 10`, `√(x)` and `θ` mean what they mean on paper. Every symbol has a plain way to type it: `<=`, `in`, `sqrt`.
- **Honest numbers:** a whole number that grows too large for its type stops the program with a message. It never quietly becomes a wrong one.
- **Correctly rounded maths:** `sin`, `cos` and `^` give the decimal nearest to the true answer, the same on every machine. Windows' own power misses it by a last digit in about 1 cube in 2000.
- **No garbage collector, and nothing to free by hand:** every list has one owner, and its memory is given back right after its last use. So a game never pauses to tidy up.
- **Small programs:** `print(42)` becomes an `.exe` of about 10 KB that needs no C library.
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

## How fast is it?

Here are ten pieces of work from the [examples](examples/), timed in Caracal, C++, Python and numpy. The first column is how long one small piece of the work takes in Caracal; the others are set against it.

| One piece of work | Caracal | C++ | numpy | Python |
|---|---|---|---|---|
| [Particles in a box](examples/ideal_gas.car), one step of one | 1.5 ns | level | 19 times slower | 300 times slower |
| [A ball thrown](examples/projectile.car), one step | 0.73 ns | level | 14 times slower | 210 times slower |
| [A drum](examples/membrane.car), one step of one point | 0.66 ns | level | 27 times slower | 260 times slower |
| [Two slits](examples/interference.car), one step of one point | 52 ns | level | 4.3 times slower | 30 times slower |
| [A circle's area](examples/integrate.car), one strip | 2.0 ns | level | 6.9 times slower | 91 times slower |
| [Bouncing balls](examples/bounce.car), one ball | 73 ns | 2.5 times slower | 1.4 times faster | 55 times slower |
| [Planets, as timed](../../blob/fe78158ef3bc660de2b7771ef4251d16d07cede4/examples/planets.car), one step of one pair | 13 ns | 3 times faster | 63 times slower | 190 times slower |
| Planets, with `fastPower` | 4.4 ns | level | 190 times slower | 570 times slower |
| [Fibonacci](examples/fib.car), one call | 1.1 ns | 2.6 times faster | 7.1 times slower | 49 times slower |
| [The area under a sine](examples/integrate.car), one strip | 9.0 ns | 1.9 times faster | 1.5 times slower | 13 times slower |

Where Caracal beats C++:

- **Bouncing balls:** each ball keeps a list of its bounces. A new list in Caracal starts with room for eight numbers, so it has to ask for memory two or three times, where C++ starts smaller and asks five or six. Tell C++ the length beforehand and it's 1.6 times quicker than Caracal.

Where C++ wins:

- **Planets:** `x³` in Caracal is the decimal nearest to the true cube, and the C++ just multiplies. So does `fastPower`, when you'd rather have the speed.
- **Fibonacci:** Caracal checks that every sum fits its type. GCC also copies the function into itself, which saves many of the calls.
- **The area under a sine:** `sin` gives the nearest decimal too, where Windows' misses it by a last digit about 3 times in 100.

Where numpy wins:

- **Bouncing balls:** numpy bounces 30,000 balls at once and keeps their heights together, one array for each bounce, where the others make a list for each ball.

Both planets rows were timed with an older version of the example, the one the table links to (commit `fe78158`). [Today's](examples/planets.car) shows the planets moving and starts them a little differently, with the barycenter at rest. It hasn't been timed. Each step does the same work.

numpy is made for long arrays. The planets are only six bodies, so there it spends its time getting started.

Caracal checks that every index is inside its list, and the drum is level even so: before a loop starts, the program asks once whether they will all fit, and if so it leaves the checks out.

Every program solves the same problem and gets the same answer, apart from rounding. "Level" means within a tenth, and C++ is the quicker of Clang and GCC, both with `-O2`. The times are from a laptop with a Ryzen 7 7735HS. [How it's measured](docs/architecture/benchmark.md), so you can run it yourself, and [how the reasons were tested](docs/research/WHY_CPP_IS_QUICKER.md).

## Learn Caracal

Short lessons, one page each, with programs to predict and then run. To run them, [build Caracal](#build-and-run) first; `caracal learn` then shows them in your terminal too.

1. [Your first program](docs/learn/01-first-program.md): running it, sums, decimals
2. [Variables](docs/learn/02-variables.md): `:=` makes one, `=` changes it
3. [Functions](docs/learn/03-functions.md): written as in maths
4. [Tuples](docs/learn/04-tuples.md): several values in one, `a, b = b, a`
5. [Choices](docs/learn/05-choices.md): `if`, `true` and `false`
6. [Loops](docs/learn/06-loops.md): `for` and `while`
7. [Reading an error](docs/learn/07-errors.md): what the messages tell you
8. [Maths functions](docs/learn/08-maths.md): roots, sines, rounding
9. [Tables](docs/learn/09-tables.md): numbers in neat columns
10. [Lists](docs/learn/10-lists.md): many values under one name, and loops over them
11. [The same ship](docs/learn/11-copies.md): `mut` follows a change, `.copy()` keeps the old value
12. [Slices](docs/learn/12-slices.md): a part of a list, read or changed where it lies
13. [Functions as values](docs/learn/13-functions-as-values.md): `x => x^2`, and giving one function to another
14. [Structs](docs/learn/14-structs.md): your own types, with fields and methods
15. [Operators](docs/learn/15-operators.md): `+` and `<` for your own types
16. [Interfaces](docs/learn/16-interfaces.md): one function for every type that can do something
17. [Blanks](docs/learn/17-blanks.md): `[T]`, one function or struct for many types

- **Whole programs:** [examples/](examples/), from the Fibonacci numbers to a [small solar system](examples/planets.car), a [swinging pendulum](examples/pendulum.car), a [gas that checks its own law while you watch](examples/ideal_gas.car), [snake](examples/snake.car) and a [quantum wave through two slits](examples/interference.car)
- **Coming from Python?** [What's different, by topic](.claude/rules/caracal.md). It is written for AI agents and includes features that aren't built yet.

## What it's for

- **Games and simulations** that need every bit of speed.
- **Apps for ClowderOS,** as its native language.
- **Quick prototyping, the way physicists use Python:** a script with no ceremony and a plot at the end, except that the prototype is already fast enough to grow into the real simulation.

One big idea is decided but not built: **whole-array maths and plots.** This pendulum is the goal, and doesn't run yet:

```
# Damped pendulum: a quick look
g := 9.81
length := 1.0
damping := 0.3
dt := 0.001

t := linspace(0, 20, 20_000)
θ := zeros(t.len())
θ[0] = 1.2
ω := 0.0

for i in 1 ..< t.len() do
    α := -(g / length) * sin(θ[i - 1]) - damping * ω
    ω += α * dt
    θ[i] = θ[i - 1] + ω * dt

plot(curve(t, θ))
```

## Where things stand

**Works today,** on Windows:

- **Numbers:** whole numbers and decimals of every size, from `i8` to `f64`, and the everyday maths functions.
- **The basics:** variables and constants, of numbers, tuples or structs, `if`, loops and intervals (`1 .. n`).
- **Functions:** default and named arguments, and functions as values, `x => x^2`. One that says `xs: f64*` takes one number or a list of them.
- **Your own types:** tuples, compared whole, `low < p < high`, and structs with methods and operators. A `Vec2` goes straight into a function asking for `(x: f64, y: f64)`. A struct can lend another's fields and methods, `use motion: Body`.
- **One function for many types:** interfaces, and blanks, `Pair[T]`.
- **Lists that grow and shrink:** of numbers, structs or other lists, on their own or inside a struct; `xs.remove(last)` takes one out, and `xs.remove(0, keepOrder = false)` does it fast anywhere in a long list; `ships.removeWhere(s => s.fuel <= 0)` takes out every one it is true for. Lists compare whole, `xs == ys`, and by `xs < ys`, true where every pair is, in lists of lists too.
- **Tables:** `print(grid, aligned = true)` lines up the columns.
- **Clear about what a function does with a list or struct:** it only reads what it is given, unless its first line says `mut`, to change it, or `keep`, to store it. It can also give back a part of it to change, `row(grid, 1).append(5)`.
- **A window to draw in:** coloured squares, smooth lines and circles, and the arrow keys, enough for [a game of snake](examples/snake.car).
- **A simulation shown moving:** `animate(pendulum, step, draw, settings)`, told how it moves and how it looks; the window, the timing and the scaling are Caracal's ([a pendulum](examples/pendulum.car), [the planets](examples/planets.car)). `trail = 1` on a circle or a dot shows where it has been, and `surface(rows)` shows a grid of numbers, [a drum's heights](examples/membrane.car) or [a quantum wave](examples/interference.car), as colours. `animateAll` shows several side by side, and `plot = p => (p.time, p.angle)` draws a live plot beside one, a list of points several lines, each in its own colour, its axes fitting themselves, held to bounds, or following the newest part of the run.
- **Slices:** a part of a list, used where it lies, with nothing copied:

```
u := [1, 2, 3, 4, 5, 6]
u[1 .. 3] = 0                   # u is [1, 0, 0, 0, 5, 6]
u[0 .. 1] = u[4 .. 5]           # u is [5, 6, 0, 0, 5, 6]

double(mut xs: slice List[i64]) :=
    for x in mut xs do x *= 2

double(u[4 .. 5])               # u is [5, 6, 0, 0, 10, 12]
```

**Next:** several live plots beside one animation, and plots alone. After those sorting, trees and random numbers, then threads and text.

**Later:** modules, whole-array maths, a phase for making everything faster, the full plotting library, then Linux and ClowderOS.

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

- **The first command** is needed once. It downloads about 19 MB, so it needs the internet: Unicode's data files (5.7 MB), and the parts of LLVM's C library the maths uses (about 13 MB).
- **The second** builds `caracal.exe` and `tests.exe`.
- **For the debugger:** `cmake --preset debug`, then `ninja -C build/debug`.

More in [docs/architecture/build.md](docs/architecture/build.md).

To run a program, or build one to keep:

```
build/release/caracal.exe run examples/fib.car              # builds it, or finds it in the cache, and runs it
build/release/caracal.exe build examples/fib.car -o fib.exe # writes fib.exe; without -o, into the current folder
build/release/caracal.exe settings                          # every setting, such as --set timeout=10
```

Built programs are kept in `%LOCALAPPDATA%\caracal`, and ones unused for 5 days are deleted by themselves. What the exit codes mean: [docs/architecture/command-line.md](docs/architecture/command-line.md).

- **Tests:** `powershell -File tools/visible_tests.ps1` builds, then runs every test and check, its progress shown in a window.
- **Git's hooks:** run `git config core.hooksPath tools/githooks` once per clone, so every commit is checked for personal details and broken docs, and a merge into `main` for the suite's pass.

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
