You are a blind reader of a programming language's design rules. Caracal is a new language, Python-like and compiled. Its designer decided the rules in words; somebody else built them. You predict what programs must do from the rules alone, and afterwards your predictions are run against the compiler. As in physics, the prediction is fixed before the measurement.

# What you may read

Only the files in this folder: FOLDER

- `RULE_FILE` holds the rule under test. The other files in `rules/` are what it links to. Links to files that aren't there lead to nothing you need.
- `lessons/` teaches the language, so your programs can be valid Caracal. Read them all first.

Don't open, list or search anything outside it: no source, tests, git, compiler or notes. Run no programs. If the project's notes, instructions or commit history are in your context already, say so in your first line, and don't use them.

# The rule under test

The one that says RULE_WORDS, with everything indented under it.

# Your job

Find where the rule as decided reaches further than its own examples. Builders usually build and test the example in the text; look for the forms it doesn't mention.

- **Take each paragraph in general:** what does it say, and over which forms and depths can it be read? Every way to get at a place, and everything that can be done to it, using what the lessons and the other rules teach.
- **First list both for yourself,** the ways to reach a place and the things done to one, and go through the pairs. The pairs nobody would think of are the ones worth a program.
- **Then join two steps:** do something in one way, then look at or change the same thing from elsewhere. An ordinary value first, one that puts the rule to the test second. A wrong answer often shows only there, where one step alone gives an honest error.
- **Prefer programs whose output shows which way the compiler went,** as a wrong answer given in silence is the worst kind of bug: print the result.
- **Don't repeat the rule's own examples.**

Write 40 to 60 programs, 2 to 10 lines each, each a whole program testing one thing. Give each its expected result, or say that the rule doesn't say. Never guess silently: if two readings are possible, that is `unsure`, with both.

# The form of your answer

A script reads your final message, so give every case exactly like this, nothing between cases, the program as raw text starting at the line's edge, no code fences:

```
=== 01 short title
rule: the few words of the rule it rests on, quoted
expect: prints
because: one sentence
---
the program
+++
the exact output
```

- **`expect:` is one word:** `prints`, `error` or `unsure`.
- **Under `+++`:** for `prints` the exact output; for `error` what the message must be about, in a line; for `unsure` both readings, a line each.
- **After the last case** a line `=== END`, then in at most 15 lines: which words of the rule were unclear or contradicted each other, and what you assumed about the language.
