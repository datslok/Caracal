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

## The design, by topic

| Topic | What it decides |
|---|---|
| [How it's built](design/building.md) | Ownership memory, LLVM, the compiler in C++23, apps on ClowderOS |
| [Syntax](design/syntax.md) | The four symbols, indentation, `:=` and `=`, `const`, ranges, functions, `mut` parameters, names, brackets |
| [Numbers and units](design/numbers.md) | How a written number gets its type, units of measure |
| [Arrays](design/arrays.md) | Whole-array maths, numpy style |
| [Structs](design/structs.md) | Structs, methods and interfaces, no inheritance |
| [Errors](design/errors.md) | Errors as values with Python's shape, `try` |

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
