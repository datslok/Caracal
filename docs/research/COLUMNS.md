# What a column counts

Read on Dec 2 2026 for phase 2's `foundations` step: in `fib.car:7:11`, what does the 11 count? Caracal's lines hold `θ`, `²`, `≤` and subscripts, each one character on screen but two or three bytes in UTF-8, so the answer changes the number.

## The units

| Unit | `θ := x²` up to the `x` | Who uses it |
|---|---|---|
| **Bytes** of UTF-8 | `x` is column 7 (`θ` is 2 bytes) | Clang, Swift, Go, Zig |
| **Characters** (code points) | column 6 | Python's `SyntaxError`, rustc's JSON output |
| **Display width** (a wide East Asian character or emoji counts 2) | column 6 | GCC 11 and later, rustc's printed messages |
| **UTF-16 units** (an emoji counts 2) | column 6 | VS Code's editor, the Language Server Protocol by default |

For every maths symbol Caracal uses, the last three agree: they differ only on emoji and East Asian text, which Caracal allows in strings and comments but not in names.

## What each tool does

| Tool | Column | From 1? | Source |
|---|---|---|---|
| rustc, printed | Display width (`col_display`, a tab counts 4) | yes | [annotate_snippet_emitter_writer.rs](https://raw.githubusercontent.com/rust-lang/rust/master/compiler/rustc_errors/src/annotate_snippet_emitter_writer.rs), [rustc_span](https://raw.githubusercontent.com/rust-lang/rust/master/compiler/rustc_span/src/lib.rs) |
| rustc, JSON | `column_start`: characters; also `byte_start`, bytes from 0 | yes; bytes from 0 | [JSON output](https://doc.rust-lang.org/rustc/json.html) |
| Clang | Bytes; the caret placed by display width, worked out apart | yes | [SourceManager.cpp](https://raw.githubusercontent.com/llvm/llvm-project/main/clang/lib/Basic/SourceManager.cpp) |
| GCC 11+ | Display width by default; `-fdiagnostics-column-unit=byte` for bytes, `-fdiagnostics-column-origin` for the first column's number | yes, by default | [GCC options](https://gcc.gnu.org/onlinedocs/gcc/Diagnostic-Message-Formatting-Options.html) |
| Python 3.10+ | `SyntaxError.offset`: characters, converted from the parser's byte offsets | yes | [exceptions](https://docs.python.org/3/library/exceptions.html), [pegen_errors.c](https://raw.githubusercontent.com/python/cpython/main/Parser/pegen_errors.c) |
| Python tracebacks | No column printed; the carets go bytes, then characters, then display width | | [traceback.py](https://raw.githubusercontent.com/python/cpython/main/Lib/traceback.py) |
| Swift | Bytes, through LLVM's `SourceMgr` | yes | [SourceManager.h](https://raw.githubusercontent.com/swiftlang/swift/main/include/swift/Basic/SourceManager.h) |
| Go | Bytes ("starting at 1 (byte count)") | yes | [go/token](https://pkg.go.dev/go/token) |
| Zig | Bytes, and the caret padded by bytes too, so it drifts right on a line with non-ASCII text | yes | [zig.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/zig.zig), [ErrorBundle.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/zig/ErrorBundle.zig) |
| Language Server Protocol | UTF-16 by default; since 3.17 client and server may agree on UTF-8 or UTF-32 | no, from 0 | [LSP 3.17](https://microsoft.github.io/language-server-protocol/specifications/lsp/3.17/specification/) |
| VS Code's terminal links | `file:line:col` passed as the editor's column, which counts UTF-16 units (inferred from its editor's text model) | yes | [terminalLinkOpeners.ts](https://raw.githubusercontent.com/microsoft/vscode/main/src/vs/workbench/contrib/terminalContrib/links/browser/terminalLinkOpeners.ts) |

Julia's unit was not checked.

## What it means for Caracal

- **No standard:** half count bytes, the rest characters or width. All count from 1 except LSP.
- **The column number and the underline are separate problems.** Every careful tool (Clang, rustc, GCC, Python) places the `^^^^` by display width, whatever its number counts. Zig shows the alternative: an underline that drifts.
- **Bytes are wrong on almost every Caracal line with maths in it:** `θ := x²` reports `x` at 7. A click in VS Code lands one place off per `θ` before it.
- **Inside the compiler, a byte offset** stays the position (cheap, exact, LLVM's own), as the lexer research already decided; the column is worked out only when a message is printed, by walking that one line.
- **For machines, both:** rustc's JSON gives a character column and a byte offset, so a tool takes whichever it needs.
- GCC alone lets the user pick the unit, by a flag.
