# Caracal's design

This is the language as decided so far. Each section gives the decision, an example, and the reason. Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

Facts about other languages marked *(from memory)* are still to be checked in [research/LANGUAGE_PLAN.md](research/LANGUAGE_PLAN.md).

---

## What Caracal is for

**Rule (the user's): Caracal writes and feels like Python, easy to read and quick to write, but with the speed and capability of C++, so that capable games and simulations can be written in it.**

**Rule (the user's): Caracal reads like Python and is written the way maths is written and notated.** Python inspires how code reads; maths notation decides how things are written wherever the two differ (`:=` as ≔, `f(x) :=` for functions, `..` for ranges, `->` as "becomes this type").

It has three jobs, and every decision is weighed against all three:

- **Games and simulations:** C++ speed, data packed in memory, no pauses.
- **ClowderOS's native language:** the language its apps are built in.
- **Quick data prototyping:** scripts, plots and simulations the way a physicist uses Python and numpy.

**Name:** Caracal, after the wild cat that leaps straight up and catches birds in mid-air. Motto: *fast and easy*. Files end in `.car`.

**Not Python.** Caracal has its own syntax; Python is an inspiration, not a target. Being compatible with Python would mean building all of Python's run-time rules, which are exactly what makes it slow.

---

## How it's built

### Ownership

Every value has exactly one owner, and it's freed when its owner goes away. You never write `free`, and nothing runs in the background to clean up.

- **Values by default.** `b = a` on a `Vec3` copies 12 bytes. A list of particles sits packed in memory like a C++ `std::vector`.
- **The compiler moves instead of copying** when a value is used for the last time, so passing a big list around costs nothing.
- **Borrowing lasts only for a call.** A function can borrow a value while it runs but can't keep it. That one rule removes most of Rust's difficulty: there are no lifetime annotations. Swift and Hylo work this way *(from memory)*.
- **Two escape hatches:** a `shared` type with reference counting, for graphs and caches; and arenas, for "everything made this frame is freed at frame end".

**Why:** a garbage collector pauses at moments you don't choose, and in a 120 Hz tick that's a stutter. Manual freeing is fast but brings use-after-free bugs. Ownership is as fast as manual freeing, and the compiler catches the bugs.

### LLVM

The compiler has two halves. The **front end** reads Caracal, checks types and ownership, and is where everything that makes Caracal *Caracal* lives. The **back end** turns the result into machine code. LLVM is the back end.

**Why:** LLVM gives the best machine code (it's Clang's optimiser), real debug info so you can step through your own Caracal lines, every target from one compiler (Windows, Linux, freestanding), and a SPIR-V target for Vulkan *(from memory)*. It's also a JIT, which gives the REPL its speed.

- **Later and optional:** our own simple back end for fast debug builds, as Jai and Zig have *(from memory)*.

### The compiler is written in C++23

The first compiler is C++23, with the same setup as Ocelot: tests first, hooks, docs checks.

- **Later milestone, self-hosting:** the compiler rewritten in Caracal and compiled by the C++ one. A compiler is a big, real program; once Caracal can carry it comfortably, it's ready for games.

### Apps on ClowderOS

**Rule (the user's): Caracal is the native language for building apps on ClowderOS.**

ClowderOS speaks Linux's system calls to the letter, so a Caracal program built for Linux runs on ClowderOS unchanged.

- **Caracal's standard library makes system calls directly,** with no C library underneath (Go does this on Linux *(from memory)*). Apps run as soon as ClowderOS has system calls, long before it has glibc.
- On Windows, the same library sits on the Windows API, so development happens there.
- GUI apps come later, through ClowderOS's compositor.

---

## Syntax

### Four symbols, four meanings

| Symbol | Means | Maths | Example |
|---|---|---|---|
| `:` | is of type | x ∈ ℝ | `x: f64`, `speed: f32 = 5.5` |
| `->` | becomes this type | f: A → B | `1.5 -> f32`, `square(x: f64) -> f64` |
| `:=` | is defined as | ≔ | `g := 9.81`, `square(x: f64) := x^2` |

| `=>` | maps to (a value to a value) | x ↦ x² | `"g" => 9.81`, `x => x^2` |

So `square(x: f64) -> f64 := x^2` reads as f: ℝ → ℝ, f(x) ≔ x². As in maths, → goes between kinds of things and ↦ between values: `1 -> f32` converts, `{1 => 2.5}` maps. `=>` is the keyboard's stand-in for ↦. A parameter is written `x: f64`, never `x -> f64`: it already *is* an f64, and `->` there would mean "convert whatever is passed in", the silent conversion Caracal rules out. Lean writes types the same way, `(x : ℝ)` *(from memory)*.

### Blocks by indentation

```
if speed > 10:
    brake()
```

- **Tabs are a compile error.** Spaces only, so code can never look right but mean something else.
- **A built-in formatter** lays everyone's code out the same way.
- **Comments start with `#`** (`//` is floor division).

### `:=` defines, `=` changes

`:=` is the maths symbol ≔, "is defined as". `=`, `+=` and friends change something that already exists.

```
velocity := 0.0                          # a new variable
velocity += acceleration * dt            # a change
velocty = velocity + acceleration * dt   # error: velocty doesn't exist
```

**Why:** in Python, `x = 5` both creates and changes, so a typo silently makes a new variable and the real one stays 0. Here it's one extra character for a whole class of bugs gone.

- **A variable lives in the block it's made in.**
- **But a name defined in every branch** of an `if`/`else` or `try`/`except`, with the same type, lives on after the block. Defined in only some branches, it's an error to use it afterwards.

  ```
  if fast:
      dt := 1 / 240
  else:
      dt := 1 / 60
  step(world, dt)          # fine: both branches defined dt
  ```

- **The REPL and notebooks may define a name again,** so re-running a cell never fails.
- `:=` is short for `name: Type = value` with the type left out (as in Odin and Jai *(from memory)*).

**Rejected:** `where` clauses ("energy = T + V, where T = …"). They only reorder `:=`, and add a second way to write the same thing.

### Locals can change, `const` never does

```
const G = 6.674e-11

omega := 0.0
omega += alpha * dt        # fine: locals can change
```

The compiler sees every line of a function, so a "can't change" mark on locals would only help the reader, at the cost of friction in quick scripts. Function parameters are different, see `mut` below.

### Numbers

**A written number takes the type of whatever it meets.** While checking types, `17.5` is just an exact number. It gets a type from the first thing that decides one:

```
dt: f32 = 1 / 120               # the destination is f32
player.y -= 17.5 * dt           # dt is f32, so 17.5 is f32: no 17.5f suffix
g := 9.81                       # nothing decides: f64
count := 3                      # nothing decides: i64
```

- **Pick a type yourself with `->`:** `number := 1.5 -> f32`. The arrow applies to everything on its left; inside a bigger formula use brackets: `(mass -> f64) * speed^2`.
- **Per value only.** There's no file-wide default: a line means the same in every file, so copied code never silently changes precision.
- **A number that doesn't fit is an error:** `b: u8 = 300`.
- **Typed values never change type on their own:** an `f32` times an `f64` is an error until one is converted. This is how a stray `double` sneaks into C++ `float` code.
- **`/` is always real division,** `//` rounds down. So `1 / 120` stays exactly a hundred-and-twentieth (in Go it's 0 *(from memory)*).
- **Still open:** what `2.7 -> i64` does (cut, round, or refuse until you say which).

**Why `->`:** it's the same arrow as a function's return type and maths' f: A → B. **Rule (the user's): `->` always means "becomes this type".**

### Ranges and slices use `..`

```
for i in 0 .. n:                  # 0, 1, …, n - 1
interior := u[1 .. -1]
firstColumn := grid[.., 0]
everyOther := x[.. by 2]
```

**Rule (the user's): `..` has a space on each side** wherever something stands there: `1 .. len(t)`, `u[2 ..]`, `u[.. -2]`. The formatter writes it that way; a bare `..` stands alone (`grid[.., 0]`).

The end is left out, as in Python. **Why:** it's how maths fills in numbers (1, 2, …, n), it makes loops and slices the same idea, and it leaves `:` to mean "is of type" (and the end of an `if`/`for`/`while` line).

### Functions, written like maths

**Rule (the user's): every definition uses `:=`,** functions included. There is no `fn` or `def`.

```
kineticEnergy(mass: f64, speed: f64) := 0.5 * mass * speed^2

periodEstimate(length: f64, amplitude: f64) -> f64 :=
    smallAngle := 2 * pi * sqrt(length / g)
    return smallAngle * (1 + amplitude^2 / 16)

resetWorld() :=
    particles.clear()
```

- **`-> f64` is the return type.** One-liners usually leave it out; the compiler infers it.
- **`name(…) :=` always defines,** even with no parameters, so a definition is never mistaken for a call.
- **A parameter's type may be left out,** as in Python:

  ```
  double(x) := 2 * x

  double(2.5)          # works on a decimal
  double(Vec3(1, 2, 3))  # on a vector
  double(heights)      # on a whole array
  ```

  Caracal works out what `x` is at each place the function is used, and makes a fast version for each kind it's used with, so leaving types off costs no speed. Inside one call nothing changes type. A wrong use (`double("cat")`) is caught before the program runs, and the message names the call it came from. This is generics done silently; writing an explicit blank (`biggest[T](a: T, b: T)`, "a and b are the same kind") is for when you want to say more. Julia and C++'s `auto` parameters work this way *(from memory)*.
- **Default values and named arguments:**

  ```
  simulate(steps: i64, dt: f64 = 1 / 120, damping: f64 = 0.0) := ...
  simulate(1000, damping = 0.3)
  ```

- **A function is a value.** `square(x: f64) := x^2` means the same as giving `square` an unnamed function. Unnamed functions are passed straight in, such as `integrate(x => exp(-x^2), 0 .. 10)`. They use `=>`, "maps to" (x ↦ x²); `->` belongs to types.

### `mut` on parameters

```
step(particles: mut List[Particle], dt: f64) :=
    for p in mut particles:
        p.position += p.velocity * dt
```

A function may change what it's given only if the parameter says `mut`. You can't see inside a function you call, so this is the one place where a "may change" mark really protects you, and ownership needs it to keep borrows safe.

### Names

- **`camelCase`** for functions and variables, **`PascalCase`** for types, as in Mewton, Ocelot and Whisker.
- **Units as a suffix** where they aren't obvious: `timeout_ms`, `restPotential_mV`.
- **Still to confirm:** the case for constants (`GRAVITY` or `gravity`).

---

## Brackets: boxes, sets and dictionaries

```
particles := List[Particle]()                 # [ ] : a box's label, what it holds
primes := {2, 3, 5, 7}                        # { } : a set, as on paper
constants := {"g" => 9.81, "c" => 3e8}        # { } with => : a dictionary
constants["g"]                                # [ ] : looking something up
```

- **`[ ]` labels a box** (`List[Particle]`, `Pair[f64]`) and an explicit blank (`biggest[T](a: T, b: T)`), as in Python 3.12 *(from memory)*. It also indexes; a label is a type and an index is a value, so they never mix.
- **`{ }` is a set,** maths' set notation, and **a dictionary is a set of key ↦ value pairs.** Python's `{"g": 9.81}` can't work here, because `:` means "is of type".

**Why not `<T>`:** `<` and `>` are "less than" and "greater than", and formulas are full of them.

## Arrays: whole-array maths, numpy style

```
x := linspace(-5, 5, 1000)
y := gaussian(x, 1.0)                  # gaussian takes one number: applied to all 1000
u[1 .. -1] += alpha * dt / dx^2 * (u[2 ..] - 2 * u[1 .. -1] + u[.. -2])
rotated := points @ R.T
```

- **Operators work element by element** on arrays; `@` is the matrix product.
- **Your own functions work on arrays automatically:** a function taking one number applies to every element. A function written for whole arrays (`len`, `sum`, `mean`) is used as it is.
- **numpy's broadcasting rules:** a `(3, 1)` array plus a `(1, 4)` array gives `(3, 4)`.
- **A whole line becomes one loop, with no temporary arrays,** using the CPU's vector instructions. numpy makes a temporary array for every operation.
- **Loops are fast too.** You vectorise because it reads better, not because you have to.

**Why not Julia's dots** (`sin.(x) .* y`): numpy style keeps formulas reading like the paper they came from.

---

## Structs, methods and interfaces

Caracal is object-oriented, with objects and methods, but has **no inheritance**. (The user first picked classes with inheritance, then reopened it and chose this.)

```
Circle := struct
    radius: f64
    position: Vec2

    area(self) := pi * self.radius^2
    moveBy(self: mut, d: Vec2) := self.position += d

HasArea := interface
    area(self) -> f64

c := Circle(radius = 2, position = Vec2(0, 0))
c.moveBy(Vec2(1, 0))
```

- **Structs are values,** packed side by side in a list.
- **Interfaces** say what a type can do; any struct with the right methods can be used where the interface is asked for. A struct can keep several interfaces at once.
- **Reuse by embedding:** `use Body` inside a struct lends it `Body`'s fields and methods (Go's embedding *(from memory)*).
- **Explicit `self`,** as in Python. For cleaner formulas, unpack first: `r := self.radius`.

**Why no inheritance:** inheritance is best at "this is a kind of that"; interfaces are best at "this can do that", which is what games and simulations mostly ask. A `FlyingEnemy` is simply both `Flies` and `Enemy`, with no single parent to choose. It's also how Mewton's ECS and Whisker's driver tables already work.

---

## Errors

Errors are **values underneath**: a failing function returns its error, which is as cheap as Whisker's error codes. On top sits Python's shape:

```
try:
    settings := try loadSettings("sim.cfg")
except FileNotFound:
    settings := Settings()
```

- **`try` before a call marks a line that can fail.** **Rule (the user's): leaving it out is a warning, not an error,** even inside a `try:` block. With it, as above, is best practice and gives no warning.
- **An unhandled error travels up by itself** to the caller, and so on. If it reaches the top, the program stops and says what went wrong and where, as Python does.
- **The compiler works out which functions can fail;** you don't write `raises`.
- **The warning is quiet in scripts, the REPL and notebooks,** and on in projects, where the zero-warnings habit means every failing line gets its `try`.
- **Bugs panic:** an index out of range or a failed `assert` stops the program with a message and the call stack.

## Units of measure

**Units are built into the language, and optional** (the user's choice). The compiler checks them; the program never pays for them, since they vanish once checked.

```
length := 2.0 m
time := 0.5 s
speed := length / time      # the compiler knows: m/s
oops := length + time       # error: can't add metres and seconds
count := 3                  # a plain number, no unit needed
```

- **Optional:** a number without a unit is a plain number, as always. Quick scripts never have to mention units; a simulation can use them wherever a mix-up would hurt.
- **Built in, not a library:** short to write (`2.0 m`, not `Meters(2.0)`) and with clear error messages, as F# does *(from memory)*.
- **Built later:** decided now, implemented in a later phase (`ROADMAP.md`).
- **Rule (the user's): a unit is written after a number, with a space,** as a physics book does: `2.0 m`, `9.81 m/s^2`. A unit counts as one only straight after a written number, so a variable called `m` (mass) or `s` still works. Not `2.0[m]` (`[ ]` looks things up), not F#'s `2.0<m>` *(from memory)* (`< >` compare), not `2.0 * m` (it would take the names `m` and `s` from every program).
- **Rule (the user's): a written number takes the unit it meets; a plain variable doesn't,** the same idea as a written number taking the type it meets ([Numbers](#numbers)). With `length := 2.0 m` and `count := 3`: `length + 1` is `length + 1 m`, `length > 0` works, `length + count` is an error. Multiplying by a plain number is always fine (`2 * length` is metres). **Why:** units stay optional in practice, and the dangerous case, a whole plain value from code without units, is still caught.
- **Rule (the user's): `->` gives a plain value a unit and converts between units,** keeping "`->` always means becomes this type": `height := raw -> m`, `(90 km/h) -> m/s` is `25 m/s`, and `time -> m` is an error, since seconds can't become metres.

**Why:** a units mix-up is a classic, costly simulation bug (a Mars probe was lost to feet against metres *(from memory)*), and units make code read like a physics book.

**Still open, for when units are built:** declaring new units, writing a unit in a parameter's type, and angles (radians).

---

## Still open

To decide, roughly in this order:

- Generics: how a condition on a blank is written (`T: Ordered`)
- Private fields
- How a function returns several values
- Modules and imports, with layers the compiler checks
- Built-in tests that register themselves
- Units of measure, for when they are built: new units, units in parameter types, angles
- One source for CPU and GPU code
- Reflection: settings, saving and hashing without listing fields by hand
- Greek letters and symbols in names (`θ`, `Δt`)
- Plotting: our own library first, or a bridge to Python's matplotlib
- Typing `↦` itself as well as `=>` (with Greek letters)
- What `2.7 -> i64` does
- numpy's "new axis" (`x[:, None]`), with a clearer name
- Case for constants
