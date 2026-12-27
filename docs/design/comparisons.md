# Comparisons

Part of [Caracal's design](../DESIGN.md), split from [numbers.md](numbers.md). How numbers of different types, and written numbers, compare, what `<` gives on your own types, whole lists, and `<` on tuples and lists.

**Rule (the user's, Dec 3 2026): whole numbers of any two types compare by their true values,** with no `->`: with `lives: u8 = 3` and `change: i64 = -1`, `change < lives` is true. **Why:** a sum needs one type for its answer, a comparison's answer is just true or false, so it has one right answer and can never fail; it is how Python compares, its one `int` having no size, and Swift does it for sized types. Same-sign types widen for free; mixed signs cost at most one check, whether the signed side is negative. Rust's error would add a `->` that can itself stop the program (a `u64` too big for `i64`); C's turning `-1` into a huge unsigned number, so `-1 < 3u` is false, is the bug to avoid ([research](../research/NUMBER_RULES.md)). A whole number against a decimal follows the same rule (the user's choice, Dec 3 2026): with `steps: i64 = 1000` and `t: f64 = 999.5`, `t < steps` is exact, as Python compares them ([research](../research/COMPARISONS.md)). One check, whether the whole number is below 2⁵³ and so converts exactly, then a plain compare; only giant values take a path of about ten instructions, too rare and too cheap for a warning, which couldn't know a value's size while compiling anyway. Converting first, as C and JavaScript do, makes `2⁵³ + 1 == 2⁵³ -> f64` true; demanding a `->` can round the same way.

**A written number outside the typed side's range is compared by its true value too, with a warning** (the user's choice, Dec 3 2026): with `lives: u8`, `lives < 300` is always true and warns "always true: a u8 is at most 255"; `lives == -1` warns "always false". **Why:** the comparison has one right answer, so refusing it, as Swift does, would break correct lines when `lives` changes type, and would refuse `x < 1000` in a function made for a `u8`; the warning still shows the likely slip, as Clang's and GCC's do *(from memory)*. With `x: f32`, `x < 1e39` is exact as well, false only for `inf` and `nan`, so it gives no warning. In a function made once per type, it warns only when the line is always true or false for every type it is made for ([research](../research/COMPARISONS.md)).

**A written number inside the range warns too when every value gives the same answer** (the user's choice, Dec 4 2026): with `lives: u8`, `lives >= 0` and `lives <= 255` warn "always true: a u8 is at least 0"; with `small: i8`, `small > 127` warns "always false". **Why:** the warning means one thing, every value the type holds gives the same answer, wherever the number lies; and it catches the countdown that never ends, `while i >= 0` on an unsigned `i`, before the program runs. The cost: a `lives >= 0` written "to be safe" warns.

**A written decimal against a whole-number value is compared by its true value, and a written whole number against a decimal value too** (the user's choice, Dec 3 2026): with `steps: i64`, `steps < 999.5` is true for 999 and below, and `steps == 2.5` warns "always false"; with `x: f64`, `x == 9007199254740993` is exact, not rounded to 2⁵³ first. **Why:** one rule, numbers compare by true value, with no exception for a number written in place of a variable; the written side is known while compiling, so it costs nothing at run time (`steps < 999.5` becomes `steps <= 999`). An error would push toward `steps -> f64`, which rounds giant values, the very bug the rule avoids.

**An `f32` and an `f64` compare by true value too** (the user's choice, Dec 4 2026): with `speed: f32 = 2.5` and `limit: f64 = 3.0`, `speed < limit` is true, no `->` needed. Every `f32` is exactly an `f64`, so it costs one exact widening. **Why:** one rule, numbers compare by true value, with no exception; for `<` and the others a `->` changes nothing. The cost: with `a: f32 = 0.1` and `b: f64 = 0.1`, `a == b` is false, as they are two different numbers near 0.1; Julia and numpy answer the same ([research](../research/COMPARISONS.md)). That is the pitfall of `==` on decimals in general (`0.1 + 0.2 == 0.3` is false), not of mixing sizes.

**Numbers picked by an `if` meet the other side as one written number does:** with `x: f32 = 0.1`, `x == (if c then 0.1 else 0.2)` is true when `c` is, where the `f32` can hold what each may pick (as built, Dec 24 2026).

**A written decimal's true value is the nearest `f64`, even against a whole number** (the user's choice, Dec 4 2026): with `steps: i64 = 2`, `steps == 2.00000000000000000001` is true, as the number is read as `2.0`. **Why:** a number means the same wherever it is written: through a variable, `t: f64 = 2.00000000000000000001` is `2.0` too, so `steps == t` and the inline form agree, as decimals of written numbers already do in sums ([numbers.md](numbers.md)). Using every digit would need an exact reader of long decimals for numbers no one writes, and would make the two forms disagree.

## Your own types

**Rule (the user's, Dec 8 2026): `<` on your own type gives the other three:** `a > b` is `b < a`, `a <= b` is "`a < b` or `a == b`", and `a >= b` is `b <= a`. A `<=` written by hand is used instead.

```
(a: Mass) < (b: Mass) := a.kg < b.kg

Mass(1.0) <= Mass(1.0)      # true
Mass(nan) <= Mass(1.0)      # false, as nan <= 1.0 is
```

**Why:** it's the maths' own meaning of ≤ (the user's reason): "a ≤ b and b ≤ a" means a = b. A `nan` never slips through `if mass <= limit then`. Julia does the same. Weighed: "not `b < a`" (Swift), where two players with one score are `<=` with nothing more written, but a `nan` passes the check in silence; and `<=` always a line of its own (Nim), nothing guessed, but two nearly alike lines for every type, which can drift apart ([research](../research/ORDERED.md)).

**With a warning where it misses ties** (the user's choice, Dec 8 2026): players ordered by `score` alone, while `==` compares `name` too, so for two with 10 points `<`, `==` and `>` are all false. Using `<=` or `>=` there warns:

```
warning: `>=` misses ties here: `<` compares only `score`, but `==` compares `name` too
help: write `(a: Player) <= (b: Player) := a.score <= b.score`
```

**Why:** the one silent mistake of this `<=` is seen before the program runs. It can't see every case: with something calculated, `a.length() < b.length()`, the compiler can't always tell. Sorting needs only `<`, so it is never affected.

**As built** (Claude's choices, told to the user Dec 8 2026):

- **`<` and `<=` are defined between two of one struct,** as `==` is, giving a bool; `>` and `>=` can't be, as they are always the other two turned round.
- **The warning goes by whole fields:** a `<` looking at `position.x` counts as comparing `position`. It comes at each `<=` and `>=`, also inside a `[T: Ordered]` function, with a note at the call that brings the type.
- **It stays quiet when a whole side is used,** as in `a.area()` or `f(a)`, and goes by the fields of an `==` written by hand.

## Whole lists

**Rule (the user's, Dec 24 2026): `==` and `!=` on lists are about the whole list, one true or false.** Testing each element is written `each` (below). Built Dec 24 2026, for lists and slices of anything `==` compares, and lists inside structs and tuples:

```
xs := [1, 2, 3]
ys := [1, 5, 3]
xs == ys                        # false
xs != ys                        # true
[1, 2] == [1, 2, 3]             # false: another length
[1, 2] == [1.0, 2.0]            # true: numbers compare by true value
xs[0 .. 1] == ys[0 .. 1]        # slices too, nothing copied
[[1], [2, 3]] == [[1], [2, 4]]  # false: lists of lists, to the bottom
xs == 0                         # an error: a list is not a number
```

**Why:** `==` is a test, not an operation (the user's reason): `+` makes a new list from two, `==` says something about them that is true or false. Structs and tuples already give one answer, so one holding a list needs no special rule. A list holding `nan` isn't equal to itself, as they aren't. The cost grows with the elements up to the first difference. Weighed: numpy's one answer per element, where `==` works as `+` does, but `if xs == ys` is an error, and a list inside a struct would need the other meaning ([research](../research/COMPARING_LISTS.md)).

## Every part: `<` on tuples and lists

**Rule (the user's, Dec 24 2026): `<`, `<=`, `>` and `>=` on tuples and lists ask their question of every part,** and give one true or false. Built for tuples, and for lists and slices of numbers, Dec 24 2026:

```
(1, 5) < (2, 7)                 # true: 1 < 2 and 5 < 7
(1, 5) < (2, 0)                 # false, and (2, 0) < (1, 5) is false too
(1, 5) < (1, 7)                 # false: 1 < 1 is false
(1, 5) <= (1, 7)                # true: 1 <= 1 and 5 <= 7
low < p < high                  # inside the box, edges not included
low <= p <= high                # inside the box, edges included
```

**Why:** `==` means every part is the same, so `<` means every part is smaller, with no ranking of the parts that isn't mentioned anywhere (the user's reasons). Other languages gave `<` a meaning on tuples that suits sorting, a quirk to avoid (the user's); a sort can be told what to go by. Against it: `<=` is not "`<` or `==`" here, as it is for [your own types](#your-own-types); "a <= b and b <= a" still means a = b. And it silently differs from Python; numpy writes it `all(p < q)`. Weighed:

- **Dictionary order,** the first part that differs decides, as in Python, Rust, Swift, Julia, Nim and C++: it ranks any two, so it sorts, but it hides a ranking: the first part beats all the others, and nothing says so. `(1, 5) < (2, 0)` would be true, and with the parts swapped, `(5, 1) < (0, 2)`, false, though the points are the same. Someone wanting "by score, then by level" writes it.
- **Maths' product order,** every part smaller or equal and at least one smaller: no hidden ranking either, and `<=` stays "`<` or `==`", but `(1, 5) < (1, 7)` would say "smaller" of a 1 and a 1, and `low < p < high` lets in points on the edge.
- **An error,** the order written out each time: never misread, but long, and lists need a loop.

What follows, not decided apart:

- **Tuples and lists aren't `Ordered`,** as two of them may have no order: `biggest[T: Ordered]` refuses them, where `if a > b then a else b` would quietly give `b`.
- **Sorting tuples needs its own way to say the order,** decided with [sorting](sorting.md).
- **On tuples, names and the number of parts are checked as for `==`** ([tuples](tuples.md)).

**As built on tuples** (Dec 24 2026, told to the user, not reviewed): the error for clashing names offers `p < b.values()`, as `==`'s does; a part with no order is named, "`<` takes numbers, but `t[1]` is a bool"; `biggest(p, q)` is told "two tuples may have no order, like (1, 5) and (2, 0)".

**Rule (the user's, Dec 24 2026): `<`, `<=`, `>` and `>=` between lists of different lengths stop the program,** and are an error while compiling where both lengths can be seen. Built Dec 24 2026, for lists inside lists and tuples Dec 27:

```
xs := [1, 2]
ys := [3, 4, 5]
xs < ys                             # stops: `xs` has 2 elements, but `ys` has 3
xs == ys                            # false
xs.len() == ys.len() and xs < ys    # false: where different lengths are normal
```

**Why:** for `==` another length is a real answer, the lists aren't the same; for `<` the 5 has nothing to be compared with, so the question makes no sense, as 2 elements written into a slice of 3 already stop. Against it: a test that can stop the program, where `==` never does. Weighed: false, as `==` gives, all signs alike, but a `limits` one element short would quietly read as a speed too high. Left out: comparing only the elements with partners, which would quietly ignore the rest.

**Rule (the user's, Dec 24 2026): `<`, `<=`, `>` and `>=` between two empty lists stop the program too,** also where the empty lists are inside other lists or tuples. Built Dec 24 2026, inside others Dec 27:

```
xs: List[i64] = []
ys: List[i64] = []
xs == ys                            # true: both hold the same, nothing
xs < ys                             # stops: both are empty, so there is nothing to compare
xs.len() > 0 and xs < ys            # false: where empty is normal
[[1], []] < [[2], []]               # stops at the empty rows
```

**Why:** without values you can't ask whether the values are smaller or bigger (the user's reason), as with different lengths. Against it: a list that is sometimes rightly empty needs the `xs.len() > 0 and`, and a grid with empty rows a loop; written out where it is wanted (the next rule). Weighed: true, as no pair fails, so "every part" needs no exception and no check in front, but `xs < ys`, `ys < xs` and `xs == ys` would all be true at once; and false, so that `<` and `==` are never both true, but one empty row would quietly make a whole grid false. That numpy's `all`, [Swift's `allSatisfy`](https://developer.apple.com/documentation/swift/anysequence/allsatisfy(_:).md) and maths' [vacuous truth](https://en.wikipedia.org/wiki/Vacuous_truth) give true was no reason by itself ([the rule](../DESIGN.md)).

**Rule (the user's, Dec 27 2026): lists that may be empty get no function of their own;** the line says what empty means:

```
xs.len() == 0 or xs < ys            # an empty `xs` counts as true
xs.len() > 0 and xs < ys            # an empty `xs` counts as false
```

**Why:** no need for a special case (the user's reason); what is written today says it, and shows what empty gives. The price: where `xs` is empty the lengths aren't compared, so `[]` against `[1]` doesn't stop either, and a grid with empty rows needs a loop. Weighed: a function given the test, `allPairs(xs, ys, (x, y) => x < y)`, which takes any test but hides that empty gives true; and one named for it, `smallerOrEmpty(xs, ys)`, short for grids too, but four new names ([research](../research/COMPARING_LISTS.md)).

**Rule (the user's, Dec 24 2026): a grid is stopped for by any row that can't be compared,** whatever the numbers before it say. Built Dec 27 2026:

```
a := [[5], [1, 2]]
b := [[3], [9]]
a < b                               # stops at the second rows, though 5 < 3 fails already
```

**Why:** "we aren't interested in just getting the correct true or false, but also for the correct reasons, or else the operator might be used for quirks down the line" (the user's reason). A plain list does so already: `[9] < [1, 2]` stops, though `9 < 1` fails. The price: every row's length is looked at, even where the first number fails; a plain list costs nothing more. Weighed: false at the first pair that fails, fast, but a broken row is noticed only when the rows before it pass, so the mistake can hide for long.

**Rule (the user's, Dec 24 2026): a chain of lists looks at every length first,** whatever the numbers say. Built for lists of numbers Dec 26 2026, for the rest Dec 27:

```
low := [0, 0]
high := [9, 9, 9]
p := [-1, 5]
low < p < high                      # stops: `high` has another length, though 0 < -1 fails already
low < p and p < high                # false: `and` still skips its right side
low == p == high                    # false: `==` asks nothing of the lengths, so it still skips
```

**Why:** as for a grid's rows, the right answer for the right reason: a chain reads as one question about one box, and a broken `high` shows the first time the line runs. The price: a chain of lists isn't the same as writing it with `and`, and a call in `high`'s place always runs. Weighed: the second question only if the first is true, exactly as with `and`, but the broken `high` stays hidden until a point gets past `low`.

**As built on lists of numbers** (Dec 24 2026, told to the user, not reviewed):

- **Told while compiling:** two written lengths that differ, `[1, 2] < [3]`, also of slices with written ends, `xs[0 .. 1]`; and any side written empty, `xs < []`, with "to ask whether a list is empty, write `xs.len() == 0`".
- **In a chain, each side is worked out once, from the left;** a pair that fails skips only the comparing of later elements (Dec 26 2026).
- **The message shows each side as written,** `xs[0 ..< n]`; one past 40 characters or a line is "the list on the left" or "the list on the right".

**As built on lists of lists, tuples and structs, and lists inside tuples** (Dec 27 2026, told to the user, not reviewed):

- **The row is named by its place,** as it would be read: "`a[1]` has 2 elements, but `b[1]` has 1", `p[1]` for a tuple's part, `a[1][0]` further in. Inside a side too long to show: "`[1]` of the list on the left". A written part is shown as written, `xs` in `(9, xs) < q`.
- **The first two that can't be compared are told,** rows in order, a row's own rows before the next one.
- **A tuple's lists are looked at before its numbers,** as a grid's rows are: `(9, [1, 2]) < (1, [1])` stops, though 9 < 1 fails. So does a chain of such tuples, `low < p < high`.
- **A struct is asked by its own `<`,** and the lists in its fields aren't looked at: that `<` says what counts.
- **Rows written in the line are told while compiling,** `[[1], [2, 3]] < [[9], [4]]`.

## Each element: `each`

**Rule (the user's, Dec 24 2026): a test of each element has the word `each` in front,** and gives a list of true and false. Not built yet:

```
xs := [1, -2, 3]
each xs > 0                     # [true, false, true]
each xs == ys                   # one answer per pair
```

**Why:** the word says what it does. Weighed: Julia's and Swift's dot, `xs .> 0`, shorter and with no question of how far it reaches, but `.==` doesn't say "for each element" (the user's reason) ([research](../research/COMPARING_LISTS.md)).

**Rule (the user's, Dec 24 2026): `each` covers one test; anything more needs brackets:**

```
each xs + 1 > 0                 # fine: sums come before tests
each 0 < xs < 3                 # fine: a chain is one test
each (xs > 0 and ys > 0)        # position by position

each xs > 0 and ys > 0          # error: write `each (xs > 0 and ys > 0)`
not each xs > 0                 # error: write `each not (xs > 0)`
flags == each xs > 0            # error: write `flags == (each xs > 0)`
if p then ys else each xs > 0   # error: write `else (each xs > 0)`
```

- **The message offers only what can work.** `(each xs > 0) and ys > 0` is the other reading of the first error, but `and` takes one true or false on each side, never a list, so it is an error too and isn't offered.
- **`each` is a keyword,** so `each (…)` is never a call ([names](names.md)).
- **`each xs in ys` is an error** until `x in xs` is decided: it could ask whether each one is anywhere in `ys`, or go pair by pair.

**Why:** an expression that can be read two ways is an error asking for brackets, as `and` with `or`, `not` before a test and an operator after `else` already are ([syntax](syntax.md), [choices](choices.md)). Weighed: `each` covering all up to the closing bracket or the line's end, fewer brackets, but `each xs > 0 and ys > 0` would quietly pick one of two readings.
