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

- **`i` and `j`:** the compiler can't see whether `ships[i]` and `ships[j]` are one ship. Refused, which is simple but in the way of simulations with two loops, or checked while running, as `hit(ships[i], ships[j])` is, a comparison or two in a hot loop?
- **How deep:** does changing `ships[0].crew[2]` count while `first` is used only for its `fuel`?
- **Windows:** `part := u[1 .. 3]` is live as documented. Does it stay so without `look`?

## How other languages do it

Checked Dec 21 2026: *run* means the finding's program was run in that language on this laptop, the rest is linked.

| Language | `first`, once `ships[0]` has changed | Same for small and big? |
|---|---|---|
| Rust, `&ships[0]` | refused, E0502, also when only `ships[1]` changed (run) | yes |
| C++, `auto` | the old value, big ones copied in silence (run) | yes |
| C++, `const auto&` | the new value (run) | yes |
| JavaScript | an object: the new value (run) | no: a bare number is copied *(from memory)* |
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
