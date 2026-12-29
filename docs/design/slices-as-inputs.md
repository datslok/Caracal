# Slices as inputs

Part of [Caracal's design](../DESIGN.md): what a function that changes its input says to take a slice, `double(u[0 .. 2])`. What a slice is: [memory](memory.md), [intervals](intervals.md). Two slices in one call: [intervals](intervals.md). Research: [RANGES.md](../research/RANGES.md).

**Rule (the user's, Dec 22 2026): a written `mut` input says `slice` to take a slice,** as [what is given back](given-back-to-change.md) does; built for functions, methods, functions' types and interfaces (Dec 23 2026):

```
double(mut xs: slice List[i64]) :=      # takes a list or a slice, and can't grow it
    for x in mut xs do x *= 2
grow(mut xs: List[i64]) := xs.append(0)      # takes only a whole list

double(u)                     # fine
double(u[0 .. 2])             # fine
grow(u[0 .. 2])               # error: the first line asks for a whole list
```

An `append` in `double` is then an error in `double`, not at its callers. With no type written, `double(mut xs)`, the body still tells. A function that only reads takes a slice as ever, with no word. In a function's type and in an interface it is written alike, which settles what they take with no body to read.

**Why:** it follows [the rule that a restriction is said by a word, never a special case](../DESIGN.md), so a written type means the same going in and coming out: before it, two functions with the same first line took a slice or not by what their bodies did. Against it: a word on each function meant to take slices, whose callers get an error until it is there. Weighed: the body telling, as decided on Dec 17 (below) and still so where no type is written, nothing to write, but an `append` added later breaks calls elsewhere.

**The order it is built in** (the user's go, Dec 23 2026): functions and methods, then function types, then interfaces, and last a written `mut xs: List[i64]` refusing slices, so nothing asks for the word before it can be written everywhere. A `mut a: T` counts as written, so it takes only whole lists then (told in the plan). `xs = [7, 8]` in a function whose `xs` says `slice` writes into what was given, its length checked, as for `-> mut slice`.

**As built for functions and methods (Dec 23 2026, told to the user, not reviewed):** inside, `xs` does what `part := mut u[0 ..]` does, whatever was given.

- **Its size stays:** "`xs` may be a slice, as its type says, so it can't change size", with a fix taking out the `slice`; handing it to a function that grows it, moving it and giving it back under `-> mut List[i64]` are errors in the function too.
- **`xs = [7, 8]` writes into it,** and its length is checked while running, a whole list's too; `xs = 0` fills it.
- **It fits where a whole list to change is asked for,** by `f: mut List[i64] -> nothing` or an interface, as it does less than it may.
- **`slice` is refused** without `mut`, with `keep`, before the name (`mut slice xs: List[i64]`) and before what is no list, a `T` among them.

**As built in a function's type (Dec 23 2026, told to the user, not reviewed):** `f` may then be given a slice or a whole list, so what fits is settled where the function is given:

```
part(f: mut slice List[i64] -> nothing, mut u: List[i64]) := f(u[0 .. 1])

part(double, u)               # fine: `double` says `slice`
part(total, u)                # fine: one that only reads
part(xs => double(xs), u)     # fine: nothing written, and its body never grows xs
part(grow, u)                 # error: `grow` takes only a whole list for `xs`
```

- **A written `mut xs: List[i64]` doesn't fit,** nor does a `mut a: T`, even where the body never grows it: the first line decides. The messages offer `mut xs: slice List[i64]`, or `f: mut List[i64] -> nothing` where whole lists are enough.
- **With no type written its body tells,** where the function is given, whether or not `f` is ever called: "`grow` adds to `xs`, but `f: mut slice List[i64] -> nothing` may give it a slice, which can't change size". One replacing its list whole is `not-built-yet`, as below.
- **`f: mut slice List[i64] -> nothing` fits where `mut List[i64]` is asked,** not the other way round.
- **`slice` is refused** as on a parameter: without `mut`, with `keep`, before `mut`, and before what is no list, a `T` among them.

**As built in an interface's line (Dec 23 2026, told to the user, not reviewed):** a function taking the interface may then give the method a slice or a whole list, so what fits is settled as for a function's type:

```
Painter := interface
    paint(self, mut xs: slice List[i64])

Ship := struct
    implements Painter
    fuel: i64
    paint(self, mut xs: slice List[i64]) := xs[0] = self.fuel

edge(p: Painter, mut u: List[i64]) := p.paint(u[0 .. 1])
```

- **A method written `mut xs: List[i64]` doesn't fit,** nor does a `mut xs: List[T]`: "its `paint` takes only a whole list for `xs`". The messages offer `mut xs: slice List[i64]` in the method, or `mut xs: List[i64]` in the interface.
- **One with no type written is told by its body,** at the struct's `implements` line, or where the struct is given if it has none: "`paint` adds to `xs`, but `Painter` may give it a slice, which can't change size". The method isn't told again at calls giving it a slice, as the function taking the interface asked rightly.
- **A method that only reads fits,** as does one asked for as `mut xs: List[i64]` that says `slice`.
- **Two interfaces asked of one type,** one of them saying `slice`: what the type is given may be a slice.
- **`slice` is refused** without `mut`, with `keep` and before what is no list, a `ThisType` among them.

**As built, a written `mut xs: List[i64]` refusing slices (Dec 23 2026, told to the user, not reviewed):** whatever its body does.

```
double(mut xs: List[i64]) := xs[0] *= 2
bare(mut xs) := double(xs)
run(f: mut List[i64] -> nothing, mut u: List[i64]) := f(u[0 .. 1])      # error, though `f` may be one taking slices

double(u[0 .. 1])             # error: `double` takes only a whole list for `xs`, but `u[0 .. 1]` is a slice
bare(u[0 .. 1])               # error: `bare` needs a whole list for `xs`, as it gives it to `double`
```

- **The help is the word,** `mut xs: slice List[i64]`, or `f: mut slice List[i64] -> nothing`; for a `mut a: T`, which can't say it, `.copy()`.
- **A function that grows its list is told by the line that does,** "`grow` adds to `xs`, but `u[0 .. 2]` is a slice, which can't change size", as adding the word wouldn't help there.
- **With no type written,** handing the list on to where only a whole one is taken counts as growing it does, however deep, with a note for each call.
- **What a function gave back whole,** `double(row(grid, 1))`, is a whole list.

**Where no type is written,** the rule of Dec 17 stays:

**Rule (the user's, Dec 17 2026): a slice can't be given to a function that grows its input; the compiler reads the function to tell.** A function that only changes the numbers takes a slice as it takes a list:

```
grow(mut xs) := xs.append(0)
double(mut xs) :=
    for x in mut xs do x *= 2

u := [1, 2, 3, 4, 5]
double(u[0 .. 2])             # fine: u is [2, 4, 6, 4, 5]
grow(u[0 .. 2])               # error: `grow` adds to `xs`, but `u[0 .. 2]` is a slice, which can't change size
part := u[0 .. 2].copy()
grow(part)                    # fine: part is [1, 2, 3, 0], u unchanged
```

**Why:** nothing new to write, and every function already written keeps working; a function's return is worked out from its body the same way when no type is written. Against it: an `append` added to `grow` later breaks a call elsewhere, the message naming its line. Weighed: a word on the first line, `grow(resize xs: List[i64])`, plain `mut` then only changing numbers, so the first line is the whole promise (Rust's `&mut [T]` against `&mut Vec<T>`, Zig's and Mojo's two types), but a new word in every function that appends. Go lets it through, its `append` overwriting the list's next element ([research](../research/RANGES.md)). A function value or interface has no body to read: the rule above. As built (Dec 17 2026, told to the user, not reviewed): handing the list whole to a function that grows it counts, however deep, "`outer` changes the size of `xs`, but `u[2 .. 3]` is a slice, which can't change size", with a note for each call down to the line; a function replacing its list whole, `xs = [1, 2]`, is `not-built-yet` where no type is written; under `mut xs: slice List[i64]` it writes into the slice.
