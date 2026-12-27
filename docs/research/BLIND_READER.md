# A blind reader for design rules

How to notice that a rule was built narrower than it says. The user's go, Dec 27 2026; [tried](#the-trial) the same day, then made a skill, `blind-reader`, with [a script](../architecture/blind-reader.md). The table is built too: [how it works](../architecture/waiting-table.md).

## Why

"A use that needs no type works before it is known" (Dec 14 2026, [lists](../design/lists.md)) had `xs.len()` as its example, so that was built and tested; `grid[0].len()` settled the grid all the same until Dec 27. A test written that very day held the wrong answer in place, as it was written from what the compiler did. The user's ChatGPT found it by reading the rule beside how the compiler works.

- **Whoever builds a rule can't see what they never thought of,** and tests written after the code agree with the code.
- **The tables of every combination** ([every use](../architecture/every-use.md), [every change](../architecture/every-change.md)) go by ownership, looked at, kept or changed, never by a list still waiting for its type.

## Where the idea comes from

- **The user's MathBook** has each new chapter read by a "newcomer": a fresh agent that didn't write it, knowing only what earlier chapters taught (its `walkthrough` skill). It reports and changes nothing; the owner decides.
- **Made blind** (ChatGPT's, passed on by the user): it says what it expects before it sees what was built, as a physicist fixes a prediction before looking at the measurement.

## The plan

- **It sees only the rules:** the design rule, those it links to, and the lessons. Not the source, the tests, the build log or the "As built" notes, which say what the compiler does and not what the user decided.
- **It predicts first:** small programs over every form and depth it reads the rule as reaching, each with its expected result or "the rule doesn't say", in a file fixed before anything runs.
- **Then they run,** and each disagreement is one of three: the compiler breaks the rule, fixed in that step; the rule is silent or unclear, a question for the user; the reader misread it, often a sign that the rule needs better words.
- **Last, it sees the tests:** which of its cases have none, and which tests have no rule behind them.
- **When:** in each step that builds or changes a language rule, before merging. Its cost grows with the rule, not with the language.
- **Its limit:** an AI as the builder is, so it may share its blind spots. A table tries every combination whether or not anyone thinks of it, so both are made.

## In order

- **A trial of the reader,** done, below: the waiting-list rules as they stood before `row-length-waits` (`git show 6084d97:docs/design/lists.md`), with the "As built" notes cut. Does it foresee `grid[0].len()`, and a whole number written through a slice, `xs[0 ..][1] = 3`, before `xs[0] = 2.5`? What a run costs is noted too.
- **Its skill,** shaped by what the trial showed, and [read with once more](#the-second-reading).
- **A table for waiting lists:** every way to reach a place (the list, a row, a deeper row, a slice, a tuple's part) by everything done to it (length, print, read, change, name, loop), then a decimal written there. What it expects comes from the rules, never from the compiler.

Left out: a list Claude writes itself of where else a rule applies, the first idea, as the reader does the same without having built it.

## The trial

Dec 27 2026. The reader wrote 60 programs from the rules as they stood before `row-length-waits`, saved before any ran. They then ran on the compiler of that time and on today's.

| It foresaw | Answer |
|---|---|
| `grid[0].len()` settling the grid | Yes: its program 29 asks a row its length, and the old compiler refused it |
| `xs[0 ..][1] = 3` stored as a whole number in a list of decimals | No |

- **Why it missed the second:** it changed slices in four programs, always writing a decimal, which was an honest error. The bug needed a whole number written through the slice, then a decimal written elsewhere. It did just that for a plain element (`v[0] = 3`, then `v.append(2.5)`), and never joined the two.
- **So the table is needed too:** every way to reach a place by everything done to it is what one reader doesn't cover.

**The 60 on today's compiler:** 36 as predicted, 22 printing and 14 errors; 11 not; 13 where it said the rule doesn't say. None gave a silent wrong number.

**The 11 not as predicted,** all refused with an error:

- **A row or slice changed through a name or a loop** (5), `row := mut grid[0]`, `for row in mut grid`, `part := mut v[1 .. 2]`: they settle the list. The reader took "one rule at every depth" to reach them.
- **A slice changed where it stands** (3), `v[0 .. 1] = 2.5`, `v[1 ..] = [1.5, 2]`, `grid[0][1 ..] = 2.5`: known for `xs[0 ..][1] = 2.5` only, in the bug round.
- **A row named only to be looked at** (1), `row := grid[0]`: decided since, it settles.
- **Something empty inside something else** (2), `stacks.append(Stack())` and `p := (xs := [], id := 7)`: "one rule for everything empty" says they wait. Written down as not working so far, but on no roadmap line.

**The 13 where the rule doesn't say,** and what the compiler does:

- **Settles the list:** `v[0] += 2.5`, `for x in mut v`, `p := mut v[0]`, `v == [0, 0]`, `v[0], v[1] = v[1], v[0]`, `y: f64 = v[0]` (as whole numbers), a parameter without a type, a list moved to a new name, a list a function gave back, `s.items.append(0)` on a waiting struct.
- **Leaves it waiting:** `print(v)`, a `const` appended, the written part beside a typed one in `(n, 0)`.

**What a run costs:** 84,000 tokens and 2 min 8 s for the reader; its 60 programs run in under 5 minutes.

**What the skill took from it:**

- **What it is shown:** cut by a script, every "As built" section and every bullet marked "told to the user, not reviewed".
- **Who reads:** an agent of the read-only kind, which isn't given the project's notes or history. A usual one would be, and the latest commits can name the answer. It is asked to say so if it sees any.
- **Two steps a program:** besides one thing each, the brief asks to join each way to reach a place with each thing done there, then to try the list from elsewhere. That didn't help, below.
- **Its report is taken from its transcript by a script,** never copied by hand, so a prediction can't change on the way.

## The table

Dec 27 2026, `waiting-list-table`: 13 places by 26 uses, 258 cases. It catches both bugs when they are put back, a row's length and the number through a slice that both readers missed.

- **No silent wrong number** on today's compiler.
- **New, two steps in through a slice:** `grid[0 ..][0].len()`, `xs[0 ..][0 .. 1].len()` and printing the same settle the list, though the rule of the same day says "at any depth".
- **A row reached through a slice** settles its list when changed, `grid[0 ..][0].append(3)`, as slices themselves do.
- **The rules don't say:** `p := ([0, 0], 7)`, then `p[0][0] = 2.5`, is refused: a list in a tuple variable never waits.

All three are in the bug round.

## The second reading

Dec 27 2026. A second fresh reader got the same old rules through the skill as written, its brief now asking for two steps joined. Its 58 programs ran on the compiler with both bugs in it.

- **`grid[0].len()` found again,** by its program 15, though it never saw the first reader's.
- **The number through a slice missed again.** It changed slices three times, always with a decimal, as the first one did. So a better brief isn't the cure: only trying every pair is, which is the table's work.
- **The two agree on most of the rest:** rows and slices changed through a name or in place, and an empty struct inside a list. New from the second: `outer.append(inner)`, with `inner := []` still empty, is refused.
- **It cost** 82,000 tokens and 1 min 44 s; its programs run in seconds.
