# Caracal

**Fast and easy.** Caracal is a programming language that reads and writes like Python, and runs like C++.

It's made for three things:

- **Games and simulations** that need every bit of speed: packed data, no garbage collector pauses, the CPU's vector instructions.
- **Apps for ClowderOS,** as its native language. Caracal programs talk to the kernel directly, so they need no C library underneath.
- **Quick prototyping, the way physicists use Python:** a script with no ceremony, whole-array maths, a plot at the end. Except the prototype is already fast enough to grow into the real simulation.

A taste (a draft: the design is still being decided):

```
# Damped pendulum: a quick look
g := 9.81
length := 1.0
damping := 0.3
dt := 0.001

t := linspace(0, 20, 20_000)
theta := zeros(len(t))
theta[0] = 1.2
omega := 0.0

for i in 1..len(t):
    alpha := -g / length * sin(theta[i - 1]) - damping * omega
    omega += alpha * dt
    theta[i] = theta[i - 1] + omega * dt

envelope := theta[0] * exp(-damping * t / 2)
plot(t, theta)
```

## Where things stand

Phase 0: the language is being designed. Nothing is built yet.

- [docs/DESIGN.md](docs/DESIGN.md): every decision about the language so far, with examples and reasons
- [ROADMAP.md](ROADMAP.md): what comes next
- [docs/INDEX.md](docs/INDEX.md): every doc

## How it will be built

- The first compiler is written in C++23. Once Caracal can carry a program that big, the compiler is rewritten in Caracal itself.
- LLVM turns Caracal into machine code: for Windows, for Linux and ClowderOS, and later perhaps for the GPU.
- Source files end in `.car`.
