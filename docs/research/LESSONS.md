# Lessons and their tested examples

How other languages write their first lessons, how they test the code in their docs, and what teaching research says works. Read on Dec 2 2026 for the `fib-milestone` step, whose first lesson lives in `docs/learn/` and whose every example is a test. Unsourced facts are marked *(unconfirmed)*.

## How first lessons are shaped

| Source | Shape | Output shown | Exercises |
|---|---|---|---|
| **The Rust Book**, ch. 1 to 3 | Ch. 2 is one long page building a guessing game step by step; ch. 3 split into sub-pages (`ch03-05` is control flow). Listings carry a `Filename:` line and a caption ("Listing 2-4") ([ch. 2](https://doc.rust-lang.org/book/ch02-00-guessing-game-tutorial.html), [ch. 3.5](https://doc.rust-lang.org/book/ch03-05-control-flow.html)) | In separate shell blocks: `$ cargo run`, Cargo's lines, then the output. Compiler errors shown in full (code, caret, `help:`), twice in ch. 3 | None inside chapters; ch. 3's summary suggests programs, one "Generate the nth Fibonacci number" |
| **A Tour of Go** | One short slide per topic; files embedded with `.play welcome/hello.go` ([welcome.article](https://raw.githubusercontent.com/golang/website/master/_content/tour/welcome.article)) | Editable code; Run shows the result below it ([flow control 8](https://golang.google.cn/tour/flowcontrol/8)) | Mixed into the slides ("Exercise: Loops and Functions", Newton's square root) |
| **Gleam's tour** | 6 chapters, about 63 tiny lessons (Basics has 18); "Hello world" is about 76 words. Back, Contents, Next, and an all-on-one-page version ([tour](https://tour.gleam.run/), [contents](https://tour.gleam.run/table-of-contents/), [hello world](https://tour.gleam.run/basics/hello-world/)) | Runs in the browser as you type; output and compile errors in a panel below; the page itself shows no expected output | Each lesson ends with a task ("Try changing the text… to Hello, Mike!") |
| **w3schools Python** | One concept per short page, about six small "Example" blocks, each with "Try it Yourself »" ([variables](https://www.w3schools.com/python/python_variables.asp)) | Not on the page; in the editor page | Separate pages ("Variable Exercises", "Code Challenge") |
| **Python's tutorial** | One long page with sub-sections ([introduction](https://docs.python.org/3/tutorial/introduction.html)) | `>>>` sessions, output on the lines below. An error (a `NameError` traceback) in the very first sub-section, later `SyntaxError`, `IndexError`, `TypeError` | None |
| **Exercism** | Per exercise: `introduction.md` ("just enough context"), `instructions.md` (a story, then numbered tasks), `hints.md`, hidden tests that must not reuse the instructions' examples ([concept exercises](https://exercism.org/docs/building/tracks/concept-exercises)) | By the tests | The whole point |
| **Zig** | No official beginner tutorial; getting started points to zig.guide ([getting started](https://ziglang.org/learn/getting-started/)) | The language reference shows output under examples, apparently made by the doc builder *(unconfirmed)* | None |
| **Odin** | One long "Overview" page for people who already program, plus `demo.odin` ([overview](https://odin-lang.org/docs/overview)) | Inline | None |

- **The pattern:** the tours meant for the web (Go, Gleam, w3schools) use one short page per topic with code you can run and change; the books (Rust, Python) use long pages. Showing an error early is common (Python's first sub-section, Rust's ch. 3).

## How docs' code is tested

- **Rust's doctests** pass when the code compiles and runs without panicking; printed output is not compared, values are checked with `assert_eq!`. Fence attributes: `ignore`, `should_panic`, `no_run`, `compile_fail`; lines starting `#` run but are hidden ([rustdoc](https://doc.rust-lang.org/rustdoc/write-documentation/documentation-tests.html)). `mdbook test` runs a book's Rust blocks, "only Rust tests are supported" ([mdBook](https://rust-lang.github.io/mdBook/cli/test.html)); whether the Rust Book itself is tested this way *(unconfirmed)*.
- **Go's Example functions** end with the expected standard output in a comment, compared with surrounding space ignored; `// Unordered output:` accepts any order; with no comment the example is only compiled ([testing](https://pkg.go.dev/testing#hdr-Examples), [blog](https://go.dev/blog/examples)):

  ```go
  func ExampleHello() {
      fmt.Println("hello")
      // Output: hello
  }
  ```

- **Python's doctest:** the output follows the `>>>` line up to the next `>>>` or a blank line; for an exception only the `Traceback` header and the last line are compared, the stack written `...`. `doctest.testfile("x.txt")` tests a whole prose file, so a tutorial can be tested directly ([doctest](https://docs.python.org/3/library/doctest.html)).
- **Elixir's doctests:** code after `iex>`, the expected value on the next line, exceptions as `** (RuntimeError) msg`; values only, "doctest will not try to capture the output" ([ExUnit.DocTest](https://ex-unit.hexdocs.pm/ExUnit.DocTest.html)).
- **Zig's language reference:** its "code samples are compiled and tested as part of the main test suite"; each example file ends with a marker such as `// exe=succeed`, `// exe=fail` or `// syntax` ([hello.zig](https://raw.githubusercontent.com/ziglang/zig/master/doc/langref/hello.zig), [reference](https://ziglang.org/documentation/master)).
- **Gleam's tour:** how its examples are tested *(unconfirmed)*.
- **For Caracal:** `>>>` sessions don't fit, since Caracal runs files, not a REPL (until phase 10). The output-comparing kinds (Go, Python) fit a language whose first programs print.

## What teaching research says

- **PRIMM** (Predict, Run, Investigate, Modify, Make): read code and predict its output before writing any. Across 13 schools and 493 students, PRIMM classes beat a control group ([Raspberry Pi Foundation summary](https://static.raspberrypi.org/files/curriculum/quickreads/11-Pedagogy_Summary_PRIMM_V4_2023.pdf)).
- **Worked examples, then faded ones** (parts blanked for the learner to fill in) keep the load on working memory low ([summary](https://static.raspberrypi.org/files/curriculum/quickreads/2-Pedagogy_Summary_Worked_Examples_V6_2023.pdf), [Teaching Tech Together](https://coderefinery.github.io/manuals/teaching-tech-together)).
- **Short pages and an early error:** common practice (Gleam, Go, Python's tutorial), but no study found *(unconfirmed as research)*.

## Options for Caracal

- **A lesson's shape:** one topic per short page (Go, Gleam), which becomes phase 12's "Try it yourself" pages directly; or one chapter building a single program (Rust's ch. 2), a stronger story but long and hard to split later; or short pages in PRIMM's order (predict, run, change) with exercises on their own page (w3schools, Exercism).
- **Marking the expected output:** a separate fence right after the code, its exact output or exact message, which the website can show as "Output:" or hide for predicting; or Go's comment at the end of the code (`# Output: 55`), one block but the answer sits inside the code the reader edits; plus attributes on the fence for the exceptions (an exit code, a program that must not compile), as Rust and Zig do.
