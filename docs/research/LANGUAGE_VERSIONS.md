# Language versions and moving old programs

Part of [the research](../INDEX.md), for `caracal fix` and `caracal migrate` (ROADMAP.md), the user's idea, Dec 15 2026: once others use Caracal, a change must not break their programs, so a tool rewrites them for the new version. Read Dec 15 2026 in search summaries of the linked pages, not the pages in full.

## Two kinds of change

- **How code is written:** `if x > 0:` became `if x > 0 then`. The old form is an error, so nothing changes in silence, and the message's `sure` fix ([errors](../design/errors.md)) is already the exact edit.
- **What code means:** if `round(2.5)` went from 2 to 3, the line would be valid in both versions and give another answer. Only a program that says which version it was written for can be told or rewritten.

## What others do

| Who | Old and new code together | The tool | Where it stops |
|---|---|---|---|
| Rust | Each crate names its edition; editions work together, all compiled to the same internal form | `cargo fix --edition`: lints find what may break, their edits are applied, then the check runs again ([guide][rs-move]) | Some macros, code switched off by `cfg`, examples in docs ([advanced][rs-adv]) |
| Go | A loop variable's new meaning holds only in modules declaring `go 1.22` or later ([loopvar][go-loop]); older behaviours kept at least two years by `GODEBUG` settings ([godebug][go-debug]) | `go fix` *(from memory)* | |
| Swift | The Swift 6 mode is opted into, a module at a time; its changes can be turned on one by one before it ([Apple][sw-6]) | | |
| Zig | No, the newest only *(from memory)* | `zig fmt` both formats and rewrites old forms ([forum][zig-fmt]) | Changes in the standard library, by hand |
| Python 2 to 3 | No: a program is one or the other | `2to3` | Text against raw bytes: it made every unmarked string text, so people had to mark the bytes first ([porting][py-port]) |

## What follows for Caracal

- **The tool edits the source's text,** never prints a program from the tree, so comments and layout survive. The edits are the messages' own.
- **The version is written down from the first public release:** a change of meaning can't be found afterwards in programs that don't say.
- **Same output is the test:** the same source gives the same program (CLAUDE.md rule 9), so an old program and its migrated form can be run and their output compared.
- **Cost:** the tool's grows with the edits made. A compiler that keeps old versions grows with each change of meaning ever made.

## Open

- How a project, and a script of one file, says its version.
- Whether the compiler keeps compiling old versions, or only converts them:
  - *Keeps them* (Rust, Go): an old library nobody looks after still works; the compiler carries each old rule for good. Claude leans this way.
  - *Only converts them* (Python, Zig): one set of rules in the compiler; a library not yet converted blocks everyone using it.

[rs-move]: https://doc.rust-lang.org/edition-guide/editions/transitioning-an-existing-project-to-a-new-edition.html
[rs-adv]: https://doc.rust-lang.org/edition-guide/editions/advanced-migrations.html
[go-loop]: https://go.dev/blog/loopvar-preview
[go-debug]: https://go.dev/doc/godebug
[sw-6]: https://developer.apple.com/documentation/swift/adoptingswift6
[zig-fmt]: https://ziggit.dev/t/proposal-expose-zig-fmt-autofix-functionality-as-a-separate-command/3256
[py-port]: https://docs.python.org/3.3/howto/pyporting.html
