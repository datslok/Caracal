# How a block's first line ends

Dec 15 2026, for the question of the colon ending `if speed > 10:` and `for p in ps:`. The user's worry: elsewhere `:` says what a thing is (`x: f64`, `keep mesh: Mesh`).

## What other languages do

| Language | Block below | Body on the same line | Source |
|---|---|---|---|
| Python | `if a == b:` then indent | `if a: x = 1` | [design FAQ](https://docs.python.org/3/faq/design.html) |
| Nim | `if x:` then indent; "all the control structures are recognized by indentation" | after the `:` | [manual](https://nim-lang.org/docs/manual.html) |
| CoffeeScript | `if x`, `for w in words`, `while a > b`, indent alone, no colon: "multi-line conditionals are delimited by indentation" | `if car.speed < limit then accelerate()`; `date = if friday then sue else jill` | [coffeescript.org](https://coffeescript.org/) |
| F# | `if age < 10 then` then indent; `for i in list1 do` then indent | `if x = y then "equals"` | [if](https://learn.microsoft.com/en-us/dotnet/fsharp/language-reference/conditional-expressions-if-then-else), [for](https://learn.microsoft.com/en-us/dotnet/fsharp/language-reference/loops-for-in-expression) |
| Lua | `if exp then block end`, `while exp do block end`, `for ... do block end` | same words | [manual 3.3.4–3.3.5](https://www.lua.org/manual/5.4/manual.html) |
| Ruby | `if x` on its own line, `then` optional and usually left out; `do` after `while` optional | `if x then y end` | [control expressions](https://docs.ruby-lang.org/en/master/syntax/control_expressions_rdoc.html) |

Read through a fetching agent; the Python, Lua and Nim (beyond its grammar line) quotes are its summaries of long pages, not verbatim. Elm's page could not be read (built by JavaScript); Elm's `if c then a else b` is an expression only *(from memory)*. Mojo follows Python *(from memory)*.

## Python's reason for the colon

The FAQ: "The colon is required primarily to enhance readability (one of the results of the experimental ABC language)": `if a == b:` "is slightly easier to read" than `if a == b`. A smaller reason: editors "can look for colons to decide when indentation needs to be increased". The ABC tests themselves were not found.

## In Caracal already

- Functions and structs open their block with no colon: `square(x) := x^2`, `Circle := struct` with its fields indented below.
- A choice on one line is `if hot then 2 else 0` (syntax.md, Dec 13 2026), while a body on its header's line is `if n < 2: return n` (Dec 2 2026): two spellings of a one-line `if`.
- About 440 header lines with a colon in 120 files (`.car` and `.md`), counted by grep.

## Error clauses and named tests

Read Dec 15 2026 through a fetching agent; Ruby's and Nim's are its summaries of long pages.

| Language | Error clause | Named test |
|---|---|---|
| Python | `except FileNotFoundError:` | none (a function named `test_…`) |
| Nim | `except IOError:`, body below in every example; one line only in `(try: parseInt("133a") except ValueError: -1)` | |
| CoffeeScript | `catch error`, no mark; one line `try a() catch error print error finally cleanUp()` | |
| F# | `with` on its own line, then one arm a line, `:? DivideByZeroException -> …` | |
| Ruby | `rescue ArgumentError, NameError`, no mark shown; `then` shown for `if` and `when`, not `rescue` | RSpec: `it "does something" do` … `end` |
| Zig | | `test "expect addOne adds one to 41" {` |
| Julia | | `@testset "trigonometric identities" begin` … `end` |
| Lua (busted) | | `it("has tests", function()` … `end)` |

Swift's page could not be read. Sources: [Ruby](https://docs.ruby-lang.org/en/master/syntax/exceptions_rdoc.html), [RSpec](https://rspec.info/features/3-13/rspec-core/example-groups/basic-structure/), [F#](https://learn.microsoft.com/en-us/dotnet/fsharp/language-reference/exception-handling/the-try-with-expression), [Nim](https://nim-lang.org/docs/manual.html), [Zig](https://ziglang.org/documentation/master/#Zig-Test), [Julia](https://docs.julialang.org/en/v1/stdlib/Test/), [busted](https://lunarmodules.github.io/busted/), [CoffeeScript](https://coffeescript.org/).

Found in Caracal: `try` also marks a call that can fail, `settings := try loadSettings("sim.cfg")`, so a `try` block with its body on the same line, `try loadSettings("sim.cfg")`, reads as either.
