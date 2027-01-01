# Modules and imports

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## One file is one module

**Rule (the user's): each file is a module, as in Python.** `import gravity` brings in `gravity.car`; folders group files, so `import physics.gravity` means `physics/gravity.car`.

```
# gravity.car
fall(mut ball, dt) := ball.velocity.y -= 9.81 * dt

# main.car
import gravity
gravity.fall(ball, dt)
```

- **Nothing comes in by itself.** A file sees only what's written in it and what it imports; sharing a folder gives no free access.
- **The built-in window is a file too** (the user's go, Dec 30 2026): `window.car` sees none of the program's names, so `const width := 480` stands beside `Window(width, 480)`. A program gets one name from it, `Window`, taken as `print` is: a parameter so called is an error, "`Window` is built in". Unlike `print`, a program may define a struct or a function called `Window`, which is then the one it means. **Why:** the two were checked as one file, and an ordinary const was told as a clash at a line nobody wrote.
  - **As built,** told to the user, not reviewed: an interface, a const or a variable may be called `Window` too, if its line starts with the name; `Window, door := 3, 4` and a loop's `for Window in` are told as built in. A variable so called in one function hides the built-in one from the whole program (phase 7).
- **So is the built-in `animate`** (the user's go, Dec 30 2026): `animate.car` comes only to a program naming `animate` or `animateAll`, with `line`, `circle`, `dots`, `box`, `surface`, `overlay`, `Picture`, `AnimationSettings` and `PlotSettings`. A program's own thing of one of these names wins, a parameter or a variable too, as `line` and `circle` are ordinary words:

```
circle(radius: f64) := 3.14 * radius²      # the program's own, also beside animate
total(lines: List[f64]) :=
    line := 0.0                             # only a variable
```

- **`private` means private to its file,** which is its module ([structs](structs.md)).

**Why:** it's Python's feel, and you always know which file a name comes from. Not Go's and Odin's folder-is-a-package, where files in a folder see each other without imports: handy for splitting a big module, but it hides where a name lives.

## How an import is written

**Rule (the user's): import a whole file, or single names from it; never everything at once.**

```
import gravity                      # the file: gravity.fall(ball, dt)
from vectors import dot, cross      # single names: dot(cross(a, b), c)
import physics.collision as hit     # a short nickname: hit.check(a, b)
```

- **No `from gravity import *`:** you couldn't tell where a name came from, and two files with the same name would collide silently. Python's own style guide discourages it.

**Why:** the whole file keeps it clear where each name lives; single names keep formulas clean, and the top of the file still lists every name's home.

## Layers the compiler checks

**Rule (the user's): a project may list its layers once, in its settings file; a lower layer can't import from a higher one.** Layers are folders.

```
layers: core < engine < game

# inside engine/physics.car:
import enemies     # error: engine can't import from game
```

- **Optional:** a script or small program never mentions layers.
- **Still open:** the settings file's name and format.

**Why:** without a check, a quiet `import` ties general code (an engine) to one particular use (a game), and big projects slowly tangle. The compiler guards the structure forever, as Ocelot's `tools/docs_check.py` does for its C++ includes.
