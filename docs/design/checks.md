# Checked values: `check` in a struct

How a struct refuses values that make no sense. Its other rules: [structs](structs.md).

**Rule (the user's, Dec 11 2026): a struct checks its values with a `check` line inside, run after every build;** a failed check is a bug and stops the program, as a failed `assert` does (exit 101, with the call stack). The word is reserved, as `implements` is.

```
Circle := struct
    radius: f64
    check radius >= 0, "a radius can't be negative"

c := Circle(radius = -1)    # stops at run time: "a radius can't be negative"
```

**Why:** one line, read like maths ("where r ≥ 0"); building by name, by position and with defaults is unchanged, and no way of building skips it. Python's `__post_init__` and D's `invariant` work alike. Bad input that should fail gently goes through an ordinary function that `raises`, `parseCircle(text)`, which still meets the check underneath. Weighed: a builder of one's own replacing the automatic one (Julia, Swift), which can raise and tidy values but writes the fields again and needs a word for the real build; private fields and a function (Rust), nothing new, but our `private` hides reading too and guards only across files ([research](../research/STRUCTS.md)).

**Rule (the user's, Dec 11 2026): a change is checked again, once it ends:** a written field after its line, `c.radius = -1`; a line changing several, `r.low, r.high = 5, 10`, after the whole line; a method with `mut self` when it returns, so it may change fields one by one in between.

```
Bounds := struct
    low: f64
    high: f64
    check low <= high

r := Bounds(0, 1)
r.low, r.high = 5, 10       # fine: checked after the whole line
r.low = 20                  # stops: low <= high broken
```

A plain function taking the struct as `mut` counts as a change too, checked once when it returns (the user's choice, Dec 11 2026), as a `mut` method is:

```
shift(mut r: Bounds, amount: f64) :=
    r.high += amount        # shifting down, high is below low for a moment
    r.low += amount

shift(r, -5)                # fine: checked once shift returns
```

**Why:** one rule for every change through `mut`, so a function doing the right thing is never stopped halfway; the price is that a real break is reported at the call, `shift(r, -5)`, its call stack showing the way in. Weighed: a check after each line inside the function, which points at the exact line but stops correct changes made in the wrong order and treats functions unlike methods.

**Why:** the promise always holds, and the failure stops at the line that broke it; Ada checks on every assignment alike. The cost: one test per write to a field of a struct with a `check` (reading is free, structs without one pay nothing); in a hot loop it may block vectorising, as overflow checks may, so `check` suits settings, ranges and accounts more than the hottest struct; LLVM drops tests it can prove *(from memory)*; not measured yet (phase 11). Weighed: checked only when built (D, Julia), free on writes, but the promise is dodged by changing a field later. Left out: a check after every single write, even inside a method, which fails halfway through one changing `low` then `high`, and gains nothing.

**Rule (the user's, Dec 12 2026): a change through a look is checked after its line,** as if the element or field were written in full ([looks](memory.md)):

```
b := mut bs[3]              # bs[3] is Bounds(0, 1), with check low <= high
b.low = 5                   # stops here, as bs[3].low = 5 does
b = Bounds(5, 10)           # both at once: fine
```

**Why:** a look is only another name for the element, so the check is true after every line and the error points at the one that broke it. Fields changed step by step go in a function taking the struct as `mut`. Weighed: once, after the look's last use, which lets fields change one at a time, but lines between can use a wrong value, and the check moves when a line using the look is added, as nothing in the code marks a last use ([research](../research/LOOKS.md)).

**As built (Dec 11 2026), my choices, told to the user:**

- **A failed check stops at the check, its call stack showing where the struct was built:** `error at run time: check failed: low <= high`, ` --> game.car:4:11 in Bounds.check`, `called from game.car:7:7`. Checks run in the order written; the first false one is told.
- **A check only reads:** fields, consts and functions; a call changing a field through `mut` is an error, "`grow` changes `count`, but a check only reads the fields". A field sharing the script's name is refused where read, as in a default.
- **With no message the stop shows the condition;** the message after a comma waits for text (phase 8), refused until then.
- **A struct with a blank checks every kind,** `Pair[i64]` and `Pair[f64]` alike. A mistake in its check is told once, about `T`, as in a generic function, even when nothing builds it: `check first < second` with a bare `T` asks for `[T: Ordered]`.
- **A change checks every struct holding it, the innermost first:** `s.large.radius = -1` checks `Circle`, then `Scene`; giving a whole field, `s.large = Circle(0.5)`, checks `Scene`, the new `Circle` checked when built. A failure's stack points at the changing line, or at the `mut` call, never inside the method or function.
- **Writes through a `mut` parameter or `self` are the caller's:** checked once, when the call returns, so a `mut` call inside another checks nothing until the outermost returns. A struct with checks inside the one given, `s.ball` after `shrink(s)`, is checked then too, before `s`, if `shrink` may change it.
