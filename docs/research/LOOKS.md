# Changing a loop's variable: `for p in ps: p.x += 1`

Part of [the research](../INDEX.md), for looks (ROADMAP.md; the rules: [memory](../design/memory.md)). The first open question: what changing the variable of a plain `for` does, with no `mut`. Checked Dec 12 2026 where a source is linked; the rest is *(from memory)*.

## How other languages do it

| Language | Plain loop, the variable changed | To change the elements |
|---|---|---|
| Mojo | refused: the iterators' references "are captured immutably into the loop variable" ([control flow][mojo]) | `for ref value in values:` |
| Odin | refused: "The iterated values are *copies* and cannot be written to" ([overview][odin]) | `for &value in some_array` |
| C# | refused for a struct's fields, `b.Price += 9.95` ([CS1654][cs]) | an index, or a class instead of a struct |
| Swift | refused, the variable being a constant; `for var` allows it and changes only a copy ([forum][swift]) | an index, `array[i].value = …` |
| Rust | refused without `mut` *(from memory)* | `for p in &mut ps` *(from memory)* |
| Go | allowed, the change lost: the value is "a *copy* of the value from `items`", listed under "Gotchas" ([wiki][go]) | an index, `items[i] = …` |
| Python | a number: allowed, the list unchanged; an object's field: the object in the list changes *(from memory)* | an index for numbers *(from memory)* |

## How long a look lasts

- **Hylo,** the nearest to Caracal's looks: a binding's lifetime "always ends after the last expression in which the binding occurs", and an `inout` one's value "cannot be accessed except through that projection" ([bindings][hylo]). Caracal's decided rules end a look at its last use too, but let the list's other elements be used.

## When a changed struct is checked again

The second open question (decided Dec 12 2026, [checks](../design/checks.md)): whether `check` runs after each line changing a struct through a look, or once after the look's last use. Found by search; the pages themselves not read through.

- **Ada:** an `in out` parameter's predicate is checked once the call returns ([6.4][ada]). Nothing found on a renamed component.
- **Swift:** a property's `didSet` runs once per `inout` use, at its end, changed or not ([forum][didset]).
- **Both end at a call's end, which the code shows;** a last use shows nowhere.

## A changed copy nobody reads

- **Go:** staticcheck's SA4005 warns of a field assignment never observed ([checks][staticcheck]), but for methods, not for a `range` loop's copy.

## A look named in each branch of an `if`

Searched Dec 13 2026 for `p := mut ps[0]` in one branch, `p := mut ps[1]` in the other and `p` used after; what is linked was read in the search's results, not page by page.

- **Mojo:** a reference that may be one of several is a *union* of their origins: it keeps every one of them alive, and "is mutable if and only if all of its constituent origins are mutable" ([lifetimes][mojo-life]).
- **Rust:** `let r;` given `&mut a` in one branch and `&mut b` in the other works, both staying borrowed until `r`'s last use *(from memory)*. A borrowed list in one branch and a new one in the other don't fit one type: `Cow`, or a second variable declared above to own the new one *(from memory)*.
- **Hylo:** a subscript may `yield &a` in one branch and `yield &b` in the other ([home page][hylo-home]).
- **Swift:** the pitch for `inout` names leaves conditional ones out, for "some additional complexity" ([pitch][swift-inout]).

## A window or a whole list, picked by an `if`

Dec 17 2026, for `part := if c then mut u[0 .. 1] else mut grid[1]`. All *(from memory)*.

- **Rust:** `if c { &mut u[0..2] } else { &mut grid[1][..] }` makes both sides a `&mut [i32]`, a slice: elements change, nothing grows (`push` needs `&mut Vec`, so the mix can't). A slice can't be assigned whole; `copy_from_slice` overwrites and panics at a different length.
- **numpy:** `part = u[0:2] if c else b` holds either; `part[:] = ...` overwrites whichever, the same length or broadcast; plain `part = ...` only renames.
- **Swift:** an `ArraySlice` is a value, copied on write, so a change never reaches `u`; there is no such look.
- So no language lets one `=` overwrite on one side and replace on the other: Rust and numpy both take the window's meaning for the mix.

## A live name with its type written

Searched Dec 23 2026 for `row: List[i64] = mut grid[0]`; what is linked was read in the search's results, not page by page.

- **Rust** says it on both sides: the type is `&mut i8`, `let j : &mut i8 = ...` ([forum][rust-typed]), and the value `&mut grid[0]` *(from memory)*. There a reference is a type of its own.
- **Mojo** says it before the name, `ref item_ref = items[1]` ([variables][mojo-ref]); **Hylo** there and at the value, `inout x = &point.x` ([bindings][hylo]). No example with a type was found in either.
- **Swift** has no such names yet: SE-0519 brings a type, `Inout`, and names the bindings as a later step ([review][swift-0519]).
- **Only reading, with a type:** searched the same day for `row: look List[i64] = grid[0]`. No such name with its type written was found in Mojo's manual ([variables][mojo-ref]). Swift's SE-0519 has a type for it, `Borrow`, beside `Inout` ([review][swift-0519]). Rust writes `let row: &Vec<i64> = &grid[0]`, C++ `const auto&` or `const std::vector<int>&` *(from memory)*: all say it in the type.
- **C++** says it by the type alone, `std::vector<int>& row = grid[0]` *(from memory)*.

[rust-typed]: https://users.rust-lang.org/t/a-type-annotation-for-a-mutable-vector-of-mutable-strings/10873
[mojo-ref]: https://mojolang.org/docs/manual/variables/
[swift-0519]: https://forums.swift.org/t/se-0519-borrow-and-inout-types-for-safe-first-class-references/85151?page=2
[ada]: https://ada-lang.io/docs/arm/AA-6/AA-6.4
[didset]: https://forums.swift.org/t/inout-behavious/58920
[staticcheck]: https://staticcheck.io/docs/checks
[mojo]: https://mojolang.org/docs/manual/control-flow/
[odin]: https://odin-lang.org/docs/overview/
[cs]: https://learn.microsoft.com/en-us/dotnet/csharp/misc/cs1654
[swift]: https://forums.swift.org/t/mutating-for-loop-error-left-side-of-mutating-operator-isnt-mutable/31423
[go]: https://go.dev/wiki/Range
[hylo]: https://docs.hylo-lang.org/language-tour/bindings
[mojo-life]: https://mojolang.org/docs/manual/values/lifetimes/
[hylo-home]: https://github.com/hylo-lang/hylo-lang.github.io/blob/main/index.md
[swift-inout]: https://forums.swift.org/t/pitch-borrow-and-inout-declaration-keywords/62366
