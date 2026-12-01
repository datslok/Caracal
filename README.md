# Caracal

**Fast and easy.** Caracal reads like Python, is written the way maths is written, and runs like C++.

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
    α := -g / length * sin(θ[i - 1]) - damping * ω
    ω += α * dt
    θ[i] = θ[i - 1] + ω * dt

envelope := θ[0] * exp(-damping * t / 2)
plot(t, θ)
```

## Where things stand

Phase 0 is done: the core language is decided, its research checked against sources, and the build planned. Next is phase 1, the tooling. Nothing is built yet.

- [docs/DESIGN.md](docs/DESIGN.md): every decision about the language so far, by topic, with examples and reasons
- [ROADMAP.md](ROADMAP.md): what comes next
- [docs/INDEX.md](docs/INDEX.md): every doc

## How it will be built

- The first compiler is written in C++23. Once Caracal can carry a program that big, the compiler is rewritten in Caracal itself.
- LLVM turns Caracal into machine code: for Windows, for Linux and ClowderOS, and later, as a goal, the same functions on the GPU.
- Source files end in `.car`.
