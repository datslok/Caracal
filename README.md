# Caracal

Caracal is a programming language. **Fast and easy:** it reads like Python, is written the way maths is written, and runs like C++.

Python is the inspiration for how it reads: indentation, no ceremony, quick to pick up. Maths is the model for how it's written: `x := 5` is "x is defined as 5", `square(x: f64) := x^2` is f(x) ≔ x², `1 .. n` counts 1, 2, …, n, and `->` means "becomes this type", as in f: A → B.

It's made for three things:

- **Games and simulations** that need every bit of speed: packed data, no garbage collector pauses, the CPU's vector instructions.
- **Apps for ClowderOS,** as its native language. Caracal programs talk to the kernel directly, so they need no C library underneath.
- **Quick prototyping, the way physicists use Python:** a script with no ceremony, whole-array maths, a plot at the end. Except the prototype is already fast enough to grow into the real simulation.

A taste (the core is decided; details may still change):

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

for i in 1 ..< len(t):
    α := -(g / length) * sin(θ[i - 1]) - damping * ω
    ω += α * dt
    θ[i] = θ[i - 1] + ω * dt

envelope := θ[0] * exp(-damping * t / 2)
plot(t, θ)
```

## Where things stand

The core language is decided (phase 0) and the tooling built (phase 1). Phase 2 made the first programs run: whole numbers and decimals, `:=`, `if`, loops, typed functions and `print`, compiled into a Windows program with no C library and run by `caracal run`. [examples/fib.car](examples/fib.car) prints Fibonacci numbers, a typo gets a clear message with its line and column, and the lessons are in [docs/learn/](docs/learn/). Phase 3 added every number type, exact powers, `const`, intervals and ranges, tuples, untyped parameters, named arguments and the everyday maths functions: [examples/projectile.car](examples/projectile.car) follows a thrown ball and prints its path as a table. Phase 4, ownership and structs, is next.

- [docs/DESIGN.md](docs/DESIGN.md): every decision about the language so far, by topic, with examples and reasons
- [ROADMAP.md](ROADMAP.md): what comes next
- [docs/INDEX.md](docs/INDEX.md): every doc

## Build and run

On Windows, with [MSYS2](https://www.msys2.org) and these UCRT64 packages:

```
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-llvm mingw-w64-ucrt-x86_64-clang
```

Then, from the repo root in PowerShell, with `C:\msys64\ucrt64\bin` first on the `PATH` and none of MSYS2's other folders:

```
cmake --preset release
ninja -C build/release
build/release/caracal.exe --version
```

The first command configures once, downloading Unicode's data files (5.7 MB) and, through git, the parts of LLVM's C library the maths uses (about 13 MB), once, so it needs the internet; the second builds `caracal.exe` and `tests.exe`. Building needs Python, which turns Unicode's files into tables. `cmake --preset debug` and `ninja -C build/debug` make a build for the debugger. More in [docs/architecture/build.md](docs/architecture/build.md).

To run a program, or build one to keep:

```
build/release/caracal.exe run fib.car              # builds it, or finds it in the cache, and runs it
build/release/caracal.exe build fib.car -o fib.exe # writes fib.exe; without -o, into the current folder
build/release/caracal.exe settings                 # every setting, such as --set timeout=10
```

Built programs are kept in `%LOCALAPPDATA%\caracal`, and ones unused for 5 days are deleted by themselves. `caracal run`'s exit code is the program's, 101 after a run-time error, 1 when the code has mistakes, and 124 when `--set timeout` stopped it.

- **Tests:** `powershell -File tools/visible_tests.ps1` builds, then runs every test and check in a window of its own. The tools' tests need Python.
- **Git's hooks:** run `git config core.hooksPath tools/githooks` once per clone, so every commit is checked for personal details and broken docs.

## How it will be built

- The first compiler is written in C++23. Once Caracal can carry a program that big, the compiler is rewritten in Caracal itself.
- LLVM turns Caracal into machine code: for Windows, for Linux and ClowderOS, and later, as a goal, the same functions on the GPU.
- Source files end in `.car`.
