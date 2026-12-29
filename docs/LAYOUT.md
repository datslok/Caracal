# Source layout

The compiler's source folders and their layers (CLAUDE.md, rule 10): a folder includes only from lower layers, never from another folder of its own layer, and `tools/docs_check.py` checks every include against the table below. Includes are written from the `src` root with the folder, never `../`.

**The table is the user's choice, Dec 1 2026,** after the research in [research/COMPILER_LAYOUT.md](research/COMPILER_LAYOUT.md); it follows Carbon's toolchain most closely. Folders are created as phases need them.

| Layer | Folder | Holds |
|---|---|---|
| 0 | `base/` | Interning (each name stored once, then a small number), arenas, vectors indexed by small numbers, the clock interface (rule 9), the settings visitor, stage timing, exact whole numbers of any size |
| 0 | `runtime/` | The code programs carry (the allocator, lists, printing, powers, `sin` and `cos`, a window on the screen, the call stack and the leak report): freestanding C++, compiled by clang for programs (bitcode, or machine code for the large pieces) and by GCC for the compiler's folding and the tests |
| 0 | `unicode/` | Unicode's tables, generated at build time from its data files: what a character can be in a name, NFC, screen widths |
| 1 | `diagnostics/` | Error messages: one list of every kind, collected, then sorted by position so the order never changes (rule 9) |
| 2 | `source/` | Loaded `.car` files; a position is one number, turned into line and column only when printed |
| 3 | `lex/` | Text into tokens |
| 4 | `parse/` | Tokens into a syntax tree, with loops and a stack instead of recursion |
| 5 | `program/` | The checked program as plain data: types, functions, values; where its lists are used last |
| 6 | `check/` | Names, types and the ownership rules, filling `program/` |
| 6 | `lower/` | `program/` into LLVM's IR; reads the checked data, never calls the checker |
| 7 | `codegen/` | LLVM's IR into object files, and linking |
| 8 | `pipeline/` | Runs the phases over the files, and gathers each layer's options into the one `Settings` struct (rule 5) |
| 9 | `driver/` | `main`, the command line filling `Settings`, `caracal run`, `build`, `learn` and `settings` (`check` and `test` later) |
| 9 | `repl/` | The REPL and notebooks, through LLVM's JIT (later) |
| 9 | `language_server/` | Editor support (later) |

## How the parts fit

- **`x := 5 + y` through the layers:** `base/` interns `x` and `y`; `lex/` makes the tokens `x`, `:=`, `5`, `+`, `y`; `parse/` the tree "define x as (5 plus y)"; `check/` finds `y` and works out the type, writing "x is an i64, the sum of 5 and y" into `program/`; `lower/` turns that into LLVM's `add`; `codegen/` into machine code. A missing `y` becomes a message in `diagnostics/`, at a position from `source/`.
- **Each phase has one input and one output,** stored in vectors indexed by small numbers rather than linked by pointers (Carbon's reasons: clear data flow, better locality).
- **Settings (rule 5):** each layer defines its own small options struct; `pipeline/` holds the one `Settings` struct made of them, and `driver/` fills it from the command line, so lower layers never know about higher ones.
- **Not decided here:** whether `pipeline/` runs whole-file phases or cached queries for fast rebuilds (Rust, Swift, Zig); it changes no row. Phase 2's measurement found the front end a small part of a build, so whole-file phases stay until programs of many files show otherwise.
- `tests/` sits outside the table: tests may include any layer.
