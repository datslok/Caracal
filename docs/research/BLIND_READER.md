# A blind reader for design rules

How to notice that a rule was built narrower than it says. The user's go, Dec 27 2026; nothing built yet.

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

- **A trial of the reader:** the waiting-list rules as they stood before `row-length-waits` (`git show 6084d97:docs/design/lists.md`), with the "As built" notes cut. Does it foresee `grid[0].len()`, and a whole number written through a slice, `xs[0 ..][1] = 3`, before `xs[0] = 2.5`? What a run costs is noted too.
- **Its skill,** shaped by what the trial shows.
- **A table for waiting lists:** every way to reach a place (the list, a row, a deeper row, a slice, a tuple's part) by everything done to it (length, print, read, change, name, loop), then a decimal written there. What it expects comes from the rules, never from the compiler.

Left out: a list Claude writes itself of where else a rule applies, the first idea, as the reader does the same without having built it.
