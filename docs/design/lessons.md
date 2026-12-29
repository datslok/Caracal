# Lessons

Part of [Caracal's design](../DESIGN.md): how the "Learn Caracal" lessons in `docs/learn/` are shaped. Every decision here is the user's, made on Dec 2 2026 unless a section says otherwise.

## One short page per topic

**Rule (the user's, Dec 2 2026): a lesson is one short page about one topic,** as A Tour of Go, Gleam's tour and w3schools do:

```
docs/learn/
  01-first-program.md    caracal run, print
  02-variables.md        :=, = and +=
  03-functions.md        fib(n: i64) -> i64 :=
```

- **A few paragraphs and one to three small programs,** each in PRIMM's order: predict what it prints, run it and see, then change it ("make it print the first 20").
- **Why:** each page becomes one "Try it yourself" page of phase 14's website with no rewriting, and a topic is easy to find again. PRIMM is the one order here tested by research: across 13 schools and 493 pupils its classes beat a control group. Not one chapter building one program (the Rust Book's guessing game): a strong story, but long, cut up later for the website, with a topic like `if` hidden in its middle ([research](../research/LESSONS.md)).

**Phase 4's own types take four pages** (the user's choice, Dec 9 2026): structs, operators, interfaces, then blanks (`sum[T: Adds]`, `Pair[T]`). **Why:** each stays one topic, easy to find again, `caracal learn interfaces`; interfaces alone fill a page. Weighed: three, operators and interfaces on one page, as they're used together, but too crowded.

**The lesson on lists comes right after tables** (the user's choice, Dec 23 2026); the later ones moved down one. **Why:** "Functions as values" already uses a `List[f64]`, so lists are explained before they are used. Weighed: last, as 14, no file renumbered and lists of structs shown on the page, but a basic thing after blanks and interfaces.

**`<` on whole lists is a part of the lesson on lists, right after "Comparing two"** (the user's choice, Dec 27 2026), boxes and their weight limits. **Why:** `==` and `<` stand side by side, so the reader sees `==` answer `false` for two lengths where `<` stops. Weighed: a lesson of its own on comparing lists, both pages short and the topic easy to find, but seven lessons move down one for one small idea.

**The lesson on tuples is number 4, right after Functions** (the user's choice, Dec 29 2026); the later ones move down one. **Why:** it makes that page's fast Fibonacci shorter, `a, b = b, a + b`, and early readers meet tuples at once, as the README's first program writes `x, y := 0.0, 0.0`. Weighed: right before Structs, where it could say when to use which and only four pages move, but tuples would stay unexplained for 12 lessons. The page as built had the user's go, Dec 29 2026; the error for a tuple without brackets, `r := 1, 2`, names it, `caracal learn tuples`.

**The ship of Theseus carries the lesson on names, `.copy()` and `mut`** (the user's choice, Dec 23 2026), a ship a row of planks, `harbour := [[0, 0, 0]]`. **Why:** the riddle asks what the compiler asks, the ship as it was or as it becomes, so the rule is easy to remember. Weighed: a plain grid, nothing to decode and nearer the code people write, but nothing says why you'd want one or the other ([the idea](../research/SHIP_OF_THESEUS.md)). It is titled "The same ship" and shown by `caracal learn copies` (the user's choice, Dec 23 2026). **Why:** the message above that line has just offered `.copy()`, so the word is easy to guess when stuck. Weighed: `names`, covering `mut` too, but close to `variables`.

**The lesson on slices comes right after "The same ship"** (the user's go, Dec 23 2026), a slice the front carriages of a train, `train[0 .. 2]`; the later ones moved down one. **Why:** it uses `mut` and `.copy()`, which that page teaches. `caracal learn slices` is named under "can't change size" and under a list of the wrong length written into a slice.

## Every example is a test, its output in its own block

**Rule (the user's, Dec 2 2026): a lesson's program is a ```` ```car ```` block, and what it prints follows in an ```` ```output ```` block,** checked exactly by the tests:

````
```car
for i in 0 .. 5 do
    print(i * i)
```
```output
0
1
4
9
16
```
````

- **An example meant to fail** is followed by an ```` ```error ```` block holding the exact message, as the terminal shows it, `^^^^` and help lines included.
- **Special cases are a note on the block,** as Rust's and Zig's are: ```` ```car exit=101 ```` for a program that stops with a run-time error.
- **Why:** the reader sees the output as the terminal shows it; the website can hide the block until "Run" is pressed, PRIMM's predict step; a message of many lines fits whole. Not Go's `# Output:` comment at the end of the code: the answer sits in the code the reader edits, can't be hidden for predicting, and a message of many lines doesn't fit ([research](../research/LESSONS.md)).

## In the terminal too

**`caracal learn` lists the lessons and `caracal learn loops` shows one** (the user's choice, Dec 8 2026), named as its file without the number; the compiler's messages point there ([errors](errors.md)). The lessons are inside `caracal` itself, so they need no internet and match its version.

## Each lesson leads to the next

**Rule (the user's, Dec 2 2026): a lesson ends on a link to the next one,** after its "Try it" list:

```
**Next:** [Functions](03-functions.md)
```

- **Why:** a reader finishing a page goes straight on, as A Tour of Go's and Gleam's tours do with their "next" button, without going back to the index.
- The last lesson has no link until the next one is written; the docs check holds the rest (`docs/architecture/docs-check.md`).
