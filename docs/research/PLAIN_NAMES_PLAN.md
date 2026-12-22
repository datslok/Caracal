# The plan: a plain name keeps its value

How the error and the check of [plain names](../design/plain-names.md) are to be built, from reading the checker on Dec 22 2026. The user's go that day, for the first step. Research behind the rules: [READING_THROUGH_NAMES.md](READING_THROUGH_NAMES.md).

## What is there already

- **The walk that asks "is it used later?"** ([looks](../architecture/looks.md)): each look's start, uses and changes are noted as the body is checked (`FlowEvent`), then followed through branches and loops once it is finished (`ChangeFollower`). It already refuses `grid.append(...)` while `row` is used, and tells parts apart (`FlowEvent::path`).
- **One door every change goes through:** `checkChanged` and `checkHolder` (`structs.cpp`), as a struct's `check` must run after each. `tests/every_change_test.cpp` holds them to it: 62 changes at 24 places.
- **Whether two places are one** (`meeting`, `methods.cpp`): never, always or maybe. "Always" is `ships[0]` twice, or `ships[i]` twice with `i` not changed between.
- **The stop while running** for calls: `checkApart` for two places, `checkWindowsApart` for windows.

## First step: told while compiling

- **Tests first:** a message file with an error for each way a change can be made, and a program of what must still pass. Then a table over the every-change test's 62 changes, each made under a plain name read afterwards, so no way to change slips by.
- **Note the change:** beside that door, each plain look in reach whose place *always* meets the changed one gets a change (a new `FlowEvent::By`), with the part changed. A look named with `mut` gets none.
- **The walk needs little new:** a use meeting a changed part is the error.
- **The message,** at the change, naming the later line, with both ways out as fixes:

  ```
  error: `first` still looks at `ships[0]`, so its `fuel` can't change here; `first` is used on line 3
  help: to keep the old value, write `first := ships[0].copy()`
  help: to follow the change, write `first := mut ships[0]`
  ```

- **`mut` is offered only where it can be written:** not for a list that can't change.
- **Tests that change their answer:** four relied on a plain name for an element or a field being live, and got `mut`; the every-use table's rules now refuse it. `aWindowShowsItsListsChangedElements` relies on a plain window being so, and gets it in the third step.

## Second step: checked while running

- **Where `meeting` says maybe:** `ships[i]` beside `ships[j]`, a look an `if` picked, one a function gave back (`best := longest(a, b)`), a loop's name.
- **The check goes before the change,** so nothing has changed when the program stops. Whether the name is used later is known only once the body is finished, so the check is put in at once and taken out again if no use meets it: a program pays only for those needed.
- **It goes by what may be read later:** a read inside an `if` that isn't taken still counts, as for the error.
- **Then timed** in the particle box, beside the handwritten one.
- **Built for positions on Dec 22 2026** ([how it works](../architecture/looks.md)). It compares positions, not addresses as calls do: they are read already, and a change deep inside, `fleets[j].ships[k].fuel` under `a := fleets[i]`, lies in a block of its own, so its address wouldn't show it. A loop's name joined them that day, its position read from the loop's hidden counter. What an `if` picked followed the same day: each side has its position, and which side ran is asked beside it. What a function gave back has none to compare, and comes next (below).

## A name a function gave back

Run in that day's compiler, then planned; the user's go, Dec 22 2026, and built that day ([how it works](../architecture/looks.md)).

- **Where it lies is compared,** the changed place's own part at the depth the function gave: `fleets[j]` for `fleets[j].ships[0].fuel` under `best := fleetOf(fleets, i)`. A new list lies somewhere else, so it never stops there by mistake.
- **No walk is needed:** a change to what *holds* the part given back, `fleets[j] = ...` under a ship of it, cuts the look off, an error already; so the changed place is always the part itself or lies in it.
- **Always the same part,** `lead(docks[0])`: its place is known, so it is told while compiling, or by positions for `lead(docks[i])`.
- **A list is its first element's place and its length:** two empty lists may lie at one place, and a window may begin where its list does.
- **Left for phase 4's bug round** (the user's choice, Dec 22 2026): a change through a live name a function gave back, `x := mut pick(ships, j)`. Where `x` lies deep inside `a`, `a := fleets[i]`, asking whether it does may need a walk over what `a` holds. Silent on Dec 22 2026: `x.fuel = 99` shows through `a.fuel`.

## Third step: windows

The user's go, Dec 22 2026, for the first of three steps: a window named straight from a list; names that come through a window; a window an `if` picked or a function gave back.

- **Positions are compared, not addresses:** a window's ends are numbers known since it was made, so nothing is read from memory, and the check moves out of a loop as easily as `i == j` does. A window of a window adds up the starts. Calls compare addresses (`checkWindowsApart`), as they have only the lists.
- **One step of a place** is so an element at a position, an element at a position in a window, or a whole window: each a first position and one past the last. Two meet if they share one.
- **An error while compiling** where every end and position is written as a number, or both are one read.
- **By part:** `part[k]` is `u[start + k]`, so with `part := u[1 .. 3]`, a change of `u[2]` is one of `part[1]` where the start is written; else it may be any.
- **The message names what is changed,** `u[1]`, as "its `1`" says nothing.
- **Risk:** a check inside a tight loop may keep LLVM from doing several numbers at once: timed before going on.

## A window a function gave back

The user's go, Dec 22 2026. Run in that day's compiler: `part := middle(u)`, then `u[1] = 9`, showed the 9 through `part`; through a row of it, a loop over it and a window of it too. `two(u, v, c)`, a window into one of two `mut` lists, crashed the compiler.

- **Addresses are compared,** as only the function knows the window's ends: the block of what is changed, one element or a window of them, against the block the window covers. The list is walked to as for a struct given back, the changed position checked on the way.
- **Never told while compiling,** also for `front(u) := u[0 .. 1]`: the caller sees only the first line.
- **By part:** which element of the window changed isn't known, so it meets any element read later, as for `u[low .. high]`.
- **A window given to the function** is compared the same: what it gave back lies in the list the window does.

## What a function gave back, changed through a window

Run in Dec 22 2026's compiler: `a := pick(ships, i)`, then `ships[0 .. 1][j].fuel = 9`, showed the 9 through `a`; so did a loop over a window, all of one replaced, traded or given to a `mut` parameter.

- **The walk to the changed place goes through windows,** each inside the one before, as the change itself does.
- **All of a window at once** is one comparison with its two ends, not one for each element: a struct given back is looked at where it lies. A list given back is only its first element's place and its length, so it would need each element asked; never needed, as replacing lists under a look into one is refused already.

## Positions written as numbers are told apart

The user's choice, Dec 22 2026 ([plain names](../design/plain-names.md)), over the whole list as one part, which this plan first had: calls tell `ps[0]` and `ps[1]` apart already. So a change's part and a use's part hold written positions beside fields, and any other position meets them all.

## The first step, as built

Built on Dec 22 2026 ([how it works](../architecture/looks.md)):

- **A place with its positions:** `ListPlace` takes every element of a list for one place, so the note of a change works out a finer one, each step a part's number or the position as it was read, followed through every look on the way. None for what an `if` picked or a call gave back, which the second step asks (the first since built).
- **Noted beside each change, not inside `checkChanged`:** that one calls itself for every struct around the change, so a note in it would tell of the holders as changed too.
- **A use names its element:** reading `first.crew[0]` counted as a use of all of `crew`; it now takes the written position.
- **A loop over a plain name,** `for member in crew do`, reads it anew each round, so it counts as a use at each round's start.
- **Told once:** one change may both cut a look off, as today, and change what a name reads; the first message stands.
- **Size alone isn't a change:** `reserve` and `shrinkToFit` leave every value as it was; `append` and `clear` don't.
- **`ships[i]` written twice,** on two lines, is left to the second step's check: `sameRead` is sure of a variable only within a line.

## What it costs

- **Compiling:** each change is compared with the plain looks in reach, not with all ever made. A body without a plain look into a list costs nothing.
- **Running:** nothing for the error; one comparison for each change that may meet a name still read.

## Run in today's compiler, Dec 22 2026

After `first := ships[0]`, a `Ship` of fuel 1 and speed 10 with a crew `[7, 8]`; each of these is to be an error or a stop:

| Change | Read | Today |
|---|---|---|
| `refuel(ships[0])`, a `mut` call | `first.fuel` | 7, the new one |
| `second := mut ships[0]`, then `second.fuel = 8` | `first.fuel` | 8, the new one |
| `ships[0].crew[0] = 6`, after `crew := ships[0].crew` | `crew` | `[6, 5]`, the new one |

`refuel(ships[0])` then `first.speed` gives 10, untouched, but is to be an error too: only `refuel`'s first line counts, and it says the whole ship may change.
