# Modules and imports

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## One file is one module

**Rule (the user's): each file is a module, as in Python.** `import gravity` brings in `gravity.car`; folders group files, so `import physics.gravity` means `physics/gravity.car`.

```
# gravity.car
fall(ball, dt) := ball.velocity.y -= 9.81 * dt

# main.car
import gravity
gravity.fall(ball, dt)
```

- **Nothing comes in by itself.** A file sees only what's written in it and what it imports; sharing a folder gives no free access.
- **`private` means private to its file,** which is its module ([structs](structs.md)).

**Why:** it's Python's feel, and you always know which file a name comes from. Not Go's and Odin's folder-is-a-module *(from memory)*, where files in a folder see each other without imports: handy for splitting a big module, but it hides where a name lives.
