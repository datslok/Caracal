# The plan: a plain name keeps its value

How the error and the check of [plain names](../design/plain-names.md) are to be built, from reading the checker on Dec 22 2026. Shown to the user that day; **not yet agreed to, nothing built.** Research behind the rules: [READING_THROUGH_NAMES.md](READING_THROUGH_NAMES.md).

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
- **A test that changes its answer:** `aWindowShowsItsListsChangedElements` relies on a plain window being live; it gets `mut`. Others may turn up; each is looked at, not just edited.

## Second step: checked while running

- **Where `meeting` says maybe:** `ships[i]` beside `ships[j]`, a look an `if` picked, one a function gave back (`best := longest(a, b)`), a loop's name.
- **The check goes before the change,** so nothing has changed when the program stops. Whether the name is used later is known only once the body is finished, so the check is put in at once and taken out again if no use meets it: a program pays only for those needed.
- **It goes by what may be read later:** a read inside an `if` that isn't taken still counts, as for the error.
- **Then timed** in the particle box, beside the handwritten one.

## Third step: windows

- A changed position against the window's two ends, two windows against each other: `placesMeeting` and `checkWindowsApart` compare them for calls today. Timed too.

## A list counts as one part

Changing `ships[0].crew[1]` while only `first.crew[0]` is read is an error, and so is `u[2]` changed while only `part[0]` is read. When the change happens, the program can't know which position will be read later, so telling them apart would work only for positions written as numbers. Left out for that: a rare gain, and two rules instead of one. Way round: read the number out first, `n := first.crew[0]`. **To be agreed with the user before building.**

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
