# How a failing call and its handler are written

Dec 15 2026, after the user asked whether `try` opening a block and `try` marking a call inside it is redundant:

```
try
    settings := try loadSettings("sim.cfg")
except FileNotFound
    settings := Settings()
```

Read through a fetching agent. Where it read only a summary of a long page, that is said.

## Seven languages

| Language | A call that passes its error up | Handling it | A mark on each failing call inside the handled block? |
|---|---|---|---|
| Swift | `try vendingMachine.vend(itemNamed: snackName)` in a `throws` function | `do { try buyFavoriteSnack(…) } catch VendingMachineError.outOfStock { … } catch { … }` | yes, `try`; the block's word is `do` |
| Zig | `try addOne(41)`, short for `a catch \|err\| return err` (summary) | on the line: `value catch 1234`, `a catch \|err\| b` (summary) | no block |
| Rust | `File::open("hello.txt")?` | `match`, `unwrap_or_else(\|error\| { … })` | no block; each call its own `?` or `match` |
| Odin | `x := caller_4() or_return` (summary) | on the line: `m["hellope"] or_else 123` (summary) | no block |
| Go | none: `if err != nil { return err }` | `if err != nil { log.Fatal(err) }` after each call | no block; one check a call |
| Mojo | nothing written on the call; `raises` on the function | `try:` / `except e:` / `else:` / `finally:` | no |
| Python | nothing written | `try:` / `except E:` | no |

Swift's reason for the mark: "it's important that you can quickly identify places in your code that can throw errors" ([the book](https://github.com/swiftlang/swift-book/blob/main/TSPL.docc/LanguageGuide/ErrorHandling.md)). Its rationale document calls it "marked propagation", something "at the call site" showing an error may leave from there, as unmarked propagation makes it impossible to see which operations can fail ([rationale](https://github.com/swiftlang/swift/blob/main/docs/ErrorHandlingRationale.md)). Odin removed its prefix `try` as easy to miss ([COMPARE_ODIN_JAI_ZIG.md](COMPARE_ODIN_JAI_ZIG.md)).

Sources: [Zig](https://ziglang.org/documentation/master/#Errors), [Rust](https://doc.rust-lang.org/book/ch09-02-recoverable-errors-with-result.html), [Odin](https://odin-lang.org/docs/overview/), [Go](https://go.dev/blog/error-handling-and-go), [Mojo](https://mojolang.org/docs/manual/errors). Swift's own site rendered empty; its book's source on GitHub was read.

## What it means for Caracal

- Only Swift both marks each call and has a handling block, and it spells the two jobs with two words, `do` and `try`.
- Python and Mojo have the block and no marks; Zig, Rust, Odin and Go have marks and no block, handling on the line or right after it.
- Caracal's mark is a warning only, quiet in scripts ([errors.md](../design/errors.md)), so a script's `try` block often holds no marks at all.
