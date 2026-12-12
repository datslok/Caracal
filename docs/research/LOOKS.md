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

[ada]: https://ada-lang.io/docs/arm/AA-6/AA-6.4
[didset]: https://forums.swift.org/t/inout-behavious/58920
[staticcheck]: https://staticcheck.io/docs/checks
[mojo]: https://mojolang.org/docs/manual/control-flow/
[odin]: https://odin-lang.org/docs/overview/
[cs]: https://learn.microsoft.com/en-us/dotnet/csharp/misc/cs1654
[swift]: https://forums.swift.org/t/mutating-for-loop-error-left-side-of-mutating-operator-isnt-mutable/31423
[go]: https://go.dev/wiki/Range
[hylo]: https://docs.hylo-lang.org/language-tour/bindings
