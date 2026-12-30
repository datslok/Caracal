# A line that goes on to the next without brackets

How other languages let a long formula go on to the next line, read on Dec 8 2026 before deciding it for Caracal. Until then only brackets joined lines ([lines](../design/lines.md)).

## 1. The operator ends the line

```
total := kinetic +
    potential
```

- **Nim:** after every operator comes `optInd`, "COMMENT? IND{>}?": the next word may stand on a new line if that line is indented more, and a comment may end the first line ([grammar][nim]). The closest to Caracal, also built on indentation.
- **Julia:** "if, at the end of a line, the input so far is a complete expression, it is considered done; otherwise the input continues" ([manual][julia]). R has the same rule ([manual][r]). Neither rule mentions indentation.
- **Go:** a line ends only after a name, a value, a closing bracket and a few words, so never after `+` ([spec][go]).
- **Python weighed it for Python 3** ([PEP 3125][pep3125]), "attractive because it is a generalization of the rule for parentheses". The worry was a dropped number: `x = y+` with `f(x)` below would turn from an error into nonsense. "Requiring that the continuation be indented more than the initial line would add both safety and complexity."
- **Guido van Rossum in 2011:** "now they're just going to confuse a host of editors and code analysis tools", and brackets are "not that heavy a price to pay". He prefers the operator at the line's end ([python-ideas][guido]).

## 2. The operator starts the next line

```
total := kinetic
    + potential
```

- **Maths prints it so.** Knuth: "displayed formulas always break before binary operations". Python's style guide suggests it for new code, inside brackets: each sign stands beside its own term ([PEP 8][pep8]).
- **Godot's style guide** puts `and` and `or` first on the new line, inside brackets or after a backslash, and says: "Use 2 indent levels to distinguish continuation lines from regular code blocks" ([style guide][godot]).
- **Scala 3** joins a line starting with an operator if a space follows the operator and no blank line comes before it ([reference][scala]).
- **Julia and R can't:** the first line is already complete, so `+ potential` is a line of its own that does nothing (follows from their rules above).

## 3. What it means for Caracal

- **An indented line below a finished one is an error today,** "this line is indented, but no … line above it starts a block". So both forms could be allowed without changing any program, even `- friction`, which elsewhere could be a line of its own.
- **A forgotten indent differs (tried Dec 8 2026).** With `t := k -` and `p` below it, unindented, the compiler gives an error. With `t := k` and `- p` below it, unindented, the program runs and `t` is silently `k`: a value alone on a line is accepted and thrown away.
- **Typed line by line, as in a REPL,** only an operator at the end tells that more is coming.
- **The cost** is one look at the last or first word of a line, so it grows with the number of lines.

## What it leaves Caracal to decide

- Which of the two forms, or both (decided Dec 8 2026, both, [lines](../design/lines.md)).
- Whether a value alone on a line, such as `- p`, is an error (decided Dec 8 2026, yes, [lines](../design/lines.md)).
- Whether the line of an `if`, `while` or `for` may go on so: the rest of the condition and the block below it would be indented alike (decided Dec 8 2026, yes, one level more than the block, [lines](../design/lines.md)).
- Whether `:=`, `=` or a comma may end an unfinished line.
- `1 if x > 0` with `else` on the next line, and that form below a function's `:=` without `return` (decided Dec 8 2026, both, [lines](../design/lines.md)).

## A struct built from an indented block

The user's idea, Dec 30 2026, weighed the same day and left out (their choice): brackets on one line, or the fields on lines of their own without them.

```
settings := AnimationSettings        # not built, left out
    width = 1920
    height = 1080

settings := AnimationSettings(       # works
    width = 1920,
    height = 1080
)
```

- **For it:** it looks like the struct's definition, with no brackets or commas, and settings inside settings read as an outline. It could be told apart: a type's name alone is an error today, "`AnimationSettings` is a type, not a value" (run).
- **Against it:** nothing new can be said with it. With its last field deleted, the bare name left is an error, where `AnimationSettings()` still means every default. The user's first guess at it was `AnimationSettings()` with lines below, so it isn't plain either.
- **A line that slips out of the block** is mostly an error, "`height` isn't defined", but changes a variable of that name in silence.
- **CoffeeScript** builds objects by indentation; one developer reports that deleting a single space changed what the code meant ([Tapestry's author](https://tapestryjava.blogspot.com/2012/08/coffeescript-cautions.html), from a search's summary). Other languages were not looked up.
- **Allowing it later breaks no program.**

[nim]: https://github.com/nim-lang/Nim/blob/devel/doc/grammar.txt
[julia]: https://docs.julialang.org/en/v1/manual/noteworthy-differences/
[r]: https://cran.r-project.org/doc/manuals/r-release/R-lang.html
[go]: https://go.dev/ref/spec#Semicolons
[pep3125]: https://peps.python.org/pep-3125/
[guido]: https://www.python.org/pipermail/python-ideas/2011-September/011383.html
[pep8]: https://peps.python.org/pep-0008/#should-a-line-break-before-or-after-a-binary-operator
[godot]: https://docs.godotengine.org/en/stable/tutorials/scripting/gdscript/gdscript_styleguide.html
[scala]: https://docs.scala-lang.org/scala3/reference/changed-features/operators.html
