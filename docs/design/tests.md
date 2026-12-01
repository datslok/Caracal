# Tests

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## `test` blocks, next to the code

**Rule (the user's): a test is a `test` block with a plain-sentence name, and it registers itself.**

```
# gravity.car
fall(ball, dt) := ball.velocity.y -= 9.81 * dt

test "a ball speeds up as it falls":
    ball := Ball(velocity = Vec2(0, 0))
    fall(ball, 1.0)
    assert ball.velocity.y == -9.81
```

- **`caracal test` finds and runs every `test` block;** there's nothing to list or register.
- **Normal builds leave tests out completely,** so they cost nothing.
- **Beside the code or in their own file:** a test sits next to what it checks, or in a separate file when a file grows long.

**Why:** a test can't be skipped by a typo, as Python's `test`-name convention can (`tsetBall` silently never runs), and its name reads as a sentence. Zig works this way *(from memory)*.
