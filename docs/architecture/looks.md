# Looks that change

Covers: `src/check/looks.cpp`, `src/check/follow.h`, `tests/look_test.cpp`

How `p := mut ps[3]`, `v := mut ball.velocity` and `for p in mut ps` work ([the rules](../design/memory.md)). The parser gives the `mut` no node: the checker reads it from the token after the `:=` or the `in`.

- **A look is a name for a place** (`defineLook`, `BodyChecker::looks`): a local, and the parts' numbers leading from it (`Place`). Nothing is copied, and reading, changing and checking go the way they do when the place is written out in full, so a struct's `check` runs after each line with no code of its own.
- **An element** is a local lying in the list (`lookedAt`, `lookAtElement`, `Local::isLook`), its position checked once, when the look is made.
- **A list inside another value,** `row := grid[1]` or `points := ship.points`, or a struct holding one, is a look without `mut` too (`defineRow`), whose local has the role `look`, refused where it would change (`reportLook`); a plain loop's variable over a list of them likewise. A field's is a local lying there (`lookAt`, `lookAtPart`).
- **A field** is a place in the variable holding it: `resolve` turns the name into a read of `ball.velocity`, so no address is kept, and a look at a look's field leads to the same variable. `mut ps[3].position` is both: a nameless element, and a part of it.
- **A loop's look:** the `forStart`'s local is each element where it lies (`startListFor`), the plain loop's being a copy.
- **In every branch of an `if`** a look may name another place, so it doesn't live on after it (`Partial::isLook`, `not-built-yet`).

## What happens later in the body

A list may not change size, nor a whole variable be replaced, while a look into it is used later; and a changed copy never read again is warned about. A list moved by `b := a` ([lists.md](lists.md)) may not be used later either. All ask about later code, so they wait until the body is finished (`checkLooks`).

- **Noted as the body is checked** (`FlowEvent`, each with the next instruction's number): a look, copy or list variable starts, its name is used, or something changes. A change is a copy's own, or what cuts a look: its list resized or moved, its holder replaced, a second look into its list, or the same field named twice. A list is told by its place (`ListPlace`, [lists.md](lists.md)): a change to one cuts the looks at anything inside it, and a move also those at the list itself. An `=`'s or `+=`'s target isn't a read of a copy (`noteTarget`), so `total += n` alone is lost too. An `=` gives a list variable a new list, so its name there is no use, and what was moved before is forgotten. A list's change is its move, which is also a use of its own, as `a, b := xs, xs` reads both names before the first move.
- **Parts are told apart:** an event names the part it is about (`FlowEvent::path`). Moving `ship.points` away meets a later use of it, of what holds it or of what is in it, not one of `ship.id` (`notePartNamed`); giving it a new list starts it afresh, and uses a `ship` that was itself moved. A struct's checks, reading every field, count as a use.
- **Followed front to back** (`ChangeFollower`): each change waits by its look or copy until a use meets it. Met, it is a mistake for a look and fine for a copy; never met, the other way round. A look made again, as in a loop's next round, starts with nothing waiting.
- **Branches and loops** are `FlowFollower` (`follow.h`), shared with the warning for functions' kept variables ([function-values.md](function-values.md)): two ways meeting know what either knew, and loops are walked again until nothing new comes round.
- **Only in a program without other mistakes,** as a line left out for one could be the `return` that makes a use impossible. What looks themselves got wrong doesn't count (`Context::lookErrors`), so every body tells its own.
- **Its cost:** nothing in a body without a change noted. Else it grows with the body, once more for each loop inside a loop. A resize is noted for each look still in reach (`openLooks`), not for all ever made.
