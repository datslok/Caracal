# Reading through a name: one line, two meanings

A finding from outside testing at `92d1f52`, Dec 20 2026, by two AI testers, each run again on the real build on Dec 21 2026 with the same answers. No memory is broken, and it followed the rules as written. Decided the same day: [a plain name keeps its value](../design/plain-names.md).

## The finding

```
Ship := struct
    fuel: i64
    crew: List[i64]

ships := [Ship(1, [7]), Ship(2, [8])]
first := ships[0]
ships[0].fuel = 99
print(first.fuel)        # 99
```

Without `crew` it prints 1. A small element is copied, a big one looked at, so adding a list to a struct changes what other lines print, with no error or warning.

| The program | Without `crew` | With `crew` |
|---|---|---|
| `first := ships[0]`, change `ships[0]`, read `first` | 1 | **99** |
| `for ship in ships do`, change `ships[i]`, read `ship` | 1, 2 | **99, 99** |
| `see(ships[0], ships)`, where `see` changes the list | 1 | refused, help `.copy()` |
| the same with `ships[0].copy()` | **refused**, `Ship` has no `copy` | 1 |
| `ships[i]` named, `ships[j]` changed, `i == j` | 1 | **99** |
| `ships[0]` named, `ships[1]` changed | 1 | 1 |
| `first` read for the last time before the change | 1 | 1 |

The last two are harmless. One generic function does it too:

```
remember[T](mut xs: List[T]) :=
    first := xs[0]
    xs[0], xs[1] = xs[1], xs[0]
    print(first)

a := [1, 2]
remember(a)              # 1, the old first
b := [[1], [2]]
remember(b)              # [2], the new first
```

A copy can't be asked for there: `xs[0].copy()` gives "`T` can be any type, so it may have no `copy`", also when only lists are given.

## Why it matters

[memory.md](../design/memory.md) names this trap as a reason for `mut`: without it, "dropping a list field would silently stop the particles". That closed it for writing; it is open for reading. Parameters avoid it: a small value gives the old one, a big one is refused with a help.

## Suggested by the testers, in this order

- **`.copy()` on every type that can be copied,** small ones and a blank `T` too. First, as the error below would otherwise recommend what can't be written.
- **Names and loops follow the parameters' rule:** while a plain look is still used, changing what it looks at is an error, its help `.copy()`. Reading still costs nothing.
- **`look ships[0]` for a live view,** on small elements too, beside `mut ships[0]`. `look` is already a word in return types.

Their reason: a generic operation may cost something else for another type, but should mean the same.

Weighed by them:

- **Every plain name for a big element refused:** clearer still, but an extra word on every row read.
- **A warning only:** it would also meet code that wants the live view, with no way to say so.
- **Kept and taught:** free, but the change comes from another file and gives no sign.

## Decided rules the second one changes

- **Dec 11 2026, the path rule:** while a look is used, "the numbers inside may still change".
- **Dec 14 2026, two names for one element:** "only calls are checked". It stays for two `mut` names; its reason, that an error is for what would break the program, not for logic that may be wrong, was refined on Dec 21 ([errors](../design/errors.md)).

## Open, for the user

- **`i` and `j`:** the compiler can't see whether `ships[i]` and `ships[j]` are one ship. Refused, which is simple but in the way of simulations with two loops, or checked while running, as `hit(ships[i], ships[j])` is, a comparison or two in a hot loop? Decided Dec 22 2026: [checked while running](../design/plain-names.md).
- **How deep:** does changing `ships[0].crew[2]` count while `first` is used only for its `fuel`? Decided Dec 22 2026: [no, by part](../design/plain-names.md).
- **Windows:** `part := u[1 .. 3]` is live as documented. Does it stay so without `look`? Decided Dec 22 2026: [no, it follows the same rules](../design/plain-names.md).

## How other languages do it

Checked Dec 21 2026: *run* means the finding's program was run in that language on this laptop, the rest is linked.

| Language | `first`, once `ships[0]` has changed | Same for small and big? |
|---|---|---|
| Rust, `&ships[0]` | refused, E0502, also when only `ships[1]` changed (run) | yes |
| C++, `auto` | the old value, big ones copied in silence (run) | yes |
| C++, `const auto&` | the new value (run) | yes |
| JavaScript | an object: the new value (run) | **no:** a bare number: old (run) |
| numpy | a number of a 1-D array: old; a row of a 2-D one: new (run) | **no** |
| Mojo | `var` gets a copy, `ref` a reference ([lifetimes][mojo]) | yes, the word says which |
| Nim | the old value: copied only "if dest or src are mutated afterward" ([destructors][nim]) | yes |
| Zig, a parameter, before 0.16 | a struct: new; a bare `u32`: old ([issue 5973][zig]) | **no, and removed** |

- **Zig had this very trap.** The compiler could pass a value by reference, so a parameter changed under the function when the caller's struct did, while a bare number didn't. The issue is titled "eliminate hidden pass-by-reference footguns"; it was accepted, and closed on Apr 28 2026 as the feature "was removed in the 0.16.0 release cycle".
- **Rust refuses more than is needed here:** `ships[1]` too, as indexing a `Vec` borrows all of it, and `ships[0].crew[0]` while only `ships[0].fuel` is named. For a struct in a variable it follows fields: `t.crew[0] = 99` is fine while `&t.fuel` is used (all run).
- **Not found:** what Mojo says when a list changes while a `ref` into it is used. Hylo's tour says only that an `inout` binding's value "cannot be accessed except through that projection" ([bindings][hylo]).

So a language gives the old value, refuses, or lets a word say it is live. Only numpy and JavaScript still let the kind of element decide, and Zig took it out.

## Run in Caracal, Dec 21 2026

- **`mut` is already a live view, small or big:** `first := mut ships[0]`, then `ships[0].fuel = 99`, gives 99 both ways. A new `look` would only add one for what can't be changed.
- **A field named alone is safe:** `fuel := ships[0].fuel` gives 1 both ways, as a number is copied.
- **Two positions that meet:** `p := mut ships[i]`, `q := ships[j]`, `p.fuel += 10` with `i == j`: `q.fuel` is 1 small, 11 big.

## What the check costs, measured Dec 22 2026

A particle box, each particle holding a list so that `a := particles[i]` only looks, and `particles[j]` changed while `a` is used. The check was written by hand, as the compiler has none here yet: a struct with `check i != j` made before each change, a comparison and a jump to the stop. Nanoseconds a pair, the median of 21 runs taking turns, on the laptop:

| Loop | Particles | Unchecked | Checked |
|---|---|---|---|
| `for j in i + 1 ..< n`, a force | 16 / 128 / 1024 | 2.04 / 1.80 / 1.83 | 2.05 / 1.79 / 1.80 |
| the pairs read from a list, a force | 16 / 128 / 1024 | 3.18 / 3.07 / 3.28 | 3.22 / 3.05 / 3.28 |
| `for j in i + 1 ..< n`, almost no maths | 16 / 128 / 1024 | 1.03 / 0.95 / 1.07 | 1.04 / 0.91 / 1.03 |
| the pairs read from a list, almost no maths | 16 / 128 / 1024 | 2.69 / 2.94 / 3.18 | 2.61 / 2.94 / 3.18 |

- **No cost seen:** the differences go both ways, up to 4%, which is the runs' own noise.
- **In `for j in i + 1 ..< n` the check seems to be gone:** both programs have the same number of instructions, as LLVM can see that `j` is never `i`.
- **With the pairs from a list it is there:** about 50 instructions more, and given the pair (3, 3) the checked program stops, the unchecked one runs on.
- **Not covered:** whether it would keep a loop from using vector instructions, which the benchmark step asks of all checks.
- **The real check, timed Dec 22 2026,** once built, against the same program with `a := mut particles[i]`, which has none; nanoseconds a pair, the median of runs taking turns, on the laptop, another box than above:

  | Loop | Particles | Unchecked | Checked |
  |---|---|---|---|
  | `for j in i + 1 ..< n`, a force (15 runs) | 16 / 128 / 1024 | 1.24 / 1.26 / 1.26 | 1.23 / 1.27 / 1.28 |
  | the same, almost no maths (15 runs) | 16 / 128 / 1024 | 0.90 / 0.90 / 0.91 | 0.89 / 0.90 / 0.90 |
  | the pairs read from a list, a force (21 longer runs) | 16 / 128 / 1024 | 1.11 / 1.12 / 1.22 | 1.13 / 1.15 / 1.27 |
  | the same, almost no maths (15 runs) | 16 / 128 / 1024 | 0.91 / 0.92 / 1.12 | 0.92 / 0.91 / 1.12 |

  Nothing seen in the plain loop; 2 to 4% with a force between pairs from a list, about 0.04 ns a pair, slower at all three sizes, so likely the check itself.
- **A name an `if` picked, timed Dec 22 2026:** `near := if ps[i].x > ps[i + 1].x then ps[i] else ps[i + 1]`, then `ps[j].x` changed for each `j` read from a list, against the same with `mut` on both sides, which has no check; nanoseconds a change, the median of 15 runs taking turns, on the laptop:

  | Loop | Particles | Unchecked | Checked |
  |---|---|---|---|
  | a force | 16 / 128 / 1024 | 0.77 / 0.75 / 1.05 | 1.11 / 1.07 / 1.07 |
  | almost no maths | 16 / 128 / 1024 | 0.64 / 0.63 / 0.80 | 1.04 / 0.98 / 0.93 |

  About 0.35 ns a change up to 128 particles, 43 to 61% of a loop doing nothing else, and 3 to 16% at 1024. Each side asks twice: did it run, and is the position its own. Two sides in one list could share one comparison, the position worked out as the name is picked: not built.
- **A name a function gave back, timed Dec 22 2026:** `a := nearer(ps, i)`, which gives one of two particles, then `ps[j].x` changed for each `j` read from a list, against the same with `mut`, which has no check; nanoseconds a change, the median of 15 runs taking turns, on the laptop:

  | Loop | Particles | Unchecked | Checked |
  |---|---|---|---|
  | a force | 16 / 128 / 1024 | 1.17 / 1.09 / 1.22 | 1.10 / 1.06 / 1.14 |
  | almost no maths | 16 / 128 / 1024 | 0.71 / 0.65 / 0.94 | 0.80 / 0.81 / 0.99 |

  With a force no cost seen; else 0.05 to 0.16 ns a change, 5 to 25%, as one place is compared whichever it was. The two particles lay outside those changed: with `if j != i and j != i + 1` around the change instead, LLVM may drop the check, and no cost was seen in five of six.
- **A case that is no self-interaction:** `leader := ships[0]`, then `ships[i].fuel += leader.fuel` for every `i`, 0 too, from fuels 1, 0, 0: 2, 1, 1 small, 2, 2, 2 big (run).

## How deep a change counts, run Dec 22 2026

`first := ships[0]`, a `Ship` holding a `crew` list, then a change, then a read:

| Changed | Read | Caracal today | The value kept? |
|---|---|---|---|
| `ships[0].crew.append(5)` | `first.fuel` | 1 | yes |
| `ships[0].speed = 99` | `first.fuel` | 1 | yes |
| `ships[0].fuel = 50` | `first.fuel` | 50 | **no** |
| any of them | `show(first)`, the whole ship | the new ship | **no** |

- **Rust counts the whole:** `first = &ship`, `ship.crew.push(5)`, then `first.fuel` is refused, E0502, as the borrow is of all of `ship`.
- **Caracal's calls already count by part:** two different fields never overlap, a field and its whole struct do ([parameters](../design/parameters.md)).
- **Simulations read one field and change another:** `a := particles[i]`, `a.x` read while `particles[j].vx` changes, as in the particle box above. By part that needs no error and no check, also when `i == j`; counting the whole, it stops there.

## In a loop, run Dec 22 2026

Three ships of fuel 1, 2 and 3, speed 0; small ones hold only numbers, big ones a list too:

| Inside `for ship in ships do` | Small | Big |
|---|---|---|
| `ships[0].fuel = 99`, then `ship.fuel` read | 1, 2, 3 | **99**, 2, 3 |
| `ships[i].fuel += 1`, then `ship.fuel` read, `i` the ship's own place | 1, 2, 3 | **2, 3, 4** |
| `b.fuel += ship.fuel` for every `b in mut ships` | 12, 13, 14 | **19, 21, 26** |
| `ships[i + 1].fuel += ship.fuel`, the next ship | 1, 3, 6 | 1, 3, 6 |
| `b.speed += ship.fuel` for every `b in mut ships` | 6, 6, 6 | 6, 6, 6 |

- **The loop's name is `ship := ships[k]` anew each round:** a change to a later ship is seen by small and big alike, as that round has not begun. So only a change to the round's own ship gives two answers, the case already decided.
- **The ways out work here too:** `fuel := ship.fuel` first gives 12, 13, 14 for both, `for ship in mut ships` 19, 21, 26 for both.
- **A call meets it while running:** `hit(a, b)`, `a` and `b` from two loops over `mut ships`, compiles, and stops in the first round.

## A window, run Dec 22 2026

- **Live today, plain or `mut`:** `part := u[1 .. 2]`, then `u[1] = 99`, gives `[99, 3]`; `u[1 .. 2].copy()` gives `[2, 3]`, and a change outside the window shows nowhere.
- **A silent mistake, in numpy too:** `u` is `[1, 2, 3, 4]`, `saved := u[0 .. 1]`, `u[0 .. 1] = u[2 .. 3]`, `u[2 .. 3] = saved`. Both give `[3, 4, 3, 4]`; with `.copy()` it is `[3, 4, 1, 2]`, the swap meant.
- **Live on purpose:** a small heat equation, its windows `left` and `right` named once before the loop, gives the same numbers with `mut` as without.
- **The check of a position against a window's two ends, timed Dec 22 2026:** `part := u[0 ..< n]`, then `u[i] = u[i] * 0.5 + 1.0` for each `i` of the other half and `part[0]` read, against the same with `mut`, which has no check; nanoseconds a change, the median of 15 runs taking turns, on the laptop:

  | Loop | n | Unchecked | Checked |
  |---|---|---|---|
  | `for i in n ..< 2 * n` | 64 / 1024 / 16384 | 0.46 / 0.47 / 0.52 | 0.45 / 0.46 / 0.52 |
  | the positions read from a list | 64 / 1024 / 16384 | 0.67 / 0.66 / 0.85 | 0.82 / 0.87 / 0.89 |

  Nothing seen in order, where LLVM can tell that `i` never reaches the window *(not looked at in its output)*; from a list 0.04 to 0.21 ns, 5 to 32% of a loop doing almost nothing else. Not covered: a loop in order whose window LLVM can't place, and so whether the check keeps it from vector instructions; the benchmark step asks that of all checks.
- **The same for a window a function gave back, timed Dec 22 2026:** `part := firstOf(u, n)`, where it lies in memory compared; otherwise as above, the median of 11 runs:

  | Loop | n | Unchecked | Checked |
  |---|---|---|---|
  | `for i in n ..< 2 * n` | 64 / 1024 / 16384 | 0.65 / 0.65 / 0.43 | 1.54 / 1.45 / 0.82 |
  | the positions read from a list | 64 / 1024 / 16384 | 0.69 / 0.67 / 0.93 | 0.91 / 0.79 / 0.95 |

  In order it costs 0.39 to 0.90 ns, up to 2.4 times a loop doing almost nothing else, where a window named straight from its list cost nothing: probably as the window and the list are read from memory again for each change *(not looked at in LLVM's output)*. From a list 0.02 to 0.23 ns.

[mojo]: https://mojolang.org/docs/manual/values/lifetimes/
[nim]: https://nim-lang.org/docs/destructors.html
[zig]: https://github.com/ziglang/zig/issues/5973
[hylo]: https://docs.hylo-lang.org/language-tour/bindings

## Beside it: a trade's message

```
xs := [[1], [2], [3]]
i, j := 0, 2
xs[i], xs[j] = xs[j], xs[i + 0]
```

Rightly refused, as both sides must name the same places as written. But it is told twice, "`xs[j]` belongs to the list it is in, so it can't be moved out" and the same of `xs[i + 0]`, each with the help `.copy()`: following them copies two lists that only had to trade. Suggested: one message, that this would be a trade if both sides named the same places, `xs[i]` on the left and `xs[i + 0]` on the right.
