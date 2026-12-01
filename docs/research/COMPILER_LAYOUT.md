# How compilers split their source

How six compilers divide their code into layers, read on Dec 1 2026 for Caracal's own table in `docs/LAYOUT.md`. Each layer may use the ones below it, never the ones above. Marked [checked] where Claude read the build file or doc itself; the rest comes from a research pass with the sources linked.

## Carbon: the closest model

A modern C++ compiler on LLVM, designed for speed. Its `toolchain/` folders, lowest first, from their Bazel build files ([tree](https://github.com/carbon-language/carbon-lang/tree/trunk/toolchain)):

| Folder | Holds | Uses |
|---|---|---|
| `base` | Value stores, typed `int32` IDs, interning | (and `common/`: hashing, maps) |
| `diagnostics` | Error messages: kinds, emitters, consumers | Nothing else in the toolchain [checked]([BUILD](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/diagnostics/BUILD)) |
| `source` | `SourceBuffer`: a loaded file | diagnostics |
| `lex` | `TokenizedBuffer` | base, diagnostics, source |
| `parse` | `Parse::Tree` | lex |
| `sem_ir` | The checked program's data | base, diagnostics, lex, parse; not check |
| `check` | Parse tree to SemIR | sem_ir and below; not lower |
| `lower` | SemIR to an LLVM module | sem_ir, parse; **not check** [checked]([BUILD](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/lower/BUILD)) |
| `codegen` | LLVM module to object file | |
| `driver`, `language_server` | The programs, at the top | everything |

Its [toolchain README](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/docs/README.md) [checked] gives the order (source, lex, parse, check, lower, codegen) and the reasons:

- **Distinct steps:** "Each step of processing produces an output structure, avoiding callbacks"; "each step has a clear input and output"; "better locality versus a callback approach".
- **Vectorized storage:** "Data is stored in vectors and flyweights are passed around, avoiding more typical heap allocation with pointers": the parse tree is a vector indexed by a wrapped `int32_t`.
- **Iterative processing:** state stacks instead of recursion, as deep nesting overflowed Clang's stack.
- **Diagnostics** ([diagnostics.md](https://raw.githubusercontent.com/carbon-language/carbon-lang/trunk/toolchain/docs/diagnostics.md)): each phase reports with its own location kind, converted to file, line and column; a consumer collects them; the default one buffers every message and sorts it stably by position, so the output order never depends on which phase ran first. Every kind is listed in one file, `kind.def`.

## Clang

From its CMake link lists:

- `Basic`: diagnostics, the source manager, locations, identifier interning ([CMake](https://raw.githubusercontent.com/llvm/llvm-project/main/clang/lib/Basic/CMakeLists.txt)); the [Internals Manual](https://clang.llvm.org/docs/InternalsManual.html) says these "could be reused for other non-C-based languages".
- `Lex` uses Basic; `AST` uses Basic and Lex; `Sema` uses AST, Lex and Basic.
- `Parse` uses Sema [checked]([CMake](https://raw.githubusercontent.com/llvm/llvm-project/main/clang/lib/Parse/CMakeLists.txt)): the parser sits **above** the checker and calls it to build the tree. It once went through a general `Action` interface, dropped when C++ came.
- `CodeGen` uses AST; `Frontend` and `Driver` are at the top.

## Swift

- `Basic`: utilities and source locations ([CMake](https://raw.githubusercontent.com/swiftlang/swift/main/lib/Basic/CMakeLists.txt)).
- `AST` uses Basic and holds the diagnostic engine ([CMake](https://raw.githubusercontent.com/swiftlang/swift/main/lib/AST/CMakeLists.txt)): diagnostics sit one layer up, as they print AST types.
- `Parse` uses AST; `Sema` uses AST and Parse; then SIL, the correctness checks on it, and `IRGen` to LLVM ([swift.org](https://www.swift.org/documentation/swift-compiler/)).
- The [request evaluator](https://raw.githubusercontent.com/swiftlang/swift/main/docs/RequestEvaluator.md): lazy, cached queries instead of mutable state on the tree, groundwork for incremental builds.

## Zig

- **The front end lives in the standard library** (`lib/std/zig/`: tokenizer, parser, `AstGen` to ZIR) and knows nothing of types or targets ([tree](https://github.com/ziglang/zig/tree/master/lib/std/zig)).
- **`src/`:** `Sema` (ZIR to AIR), `InternPool` (types and values), `codegen/` (LLVM among others), `link/`, `Compilation` ([tree](https://github.com/ziglang/zig/tree/master/src)).
- **Incremental:** ZIR is per file and type-free, so it is cached globally; Sema records each unit's dependencies and re-analyses only what an edit touches; AIR is made per function, with code generation interleaved ([Ziggit](https://ziggit.dev/t/how-zig-incremental-compilation-is-implemented-internally/3543/2), [Mitchell Hashimoto](https://mitchellh.com/zig/sema)).

## Rust and Odin, briefly

- **Rust** ([dev guide](https://rustc-dev-guide.rust-lang.org/compiler-src.html)): at the bottom, used by everything, `rustc_span` (locations), `rustc_data_structures` and `rustc_errors`; then lexer, parser, AST, HIR, the large `rustc_middle`, MIR, the borrow checker, code generation; `rustc_driver` on top. Steps are cached queries; identical values are allocated once in an arena ([overview](https://rustc-dev-guide.rust-lang.org/overview.html)).
- **Odin** ([tree](https://github.com/odin-lang/Odin/tree/master/src)): one flat `src/`, grouped only by file name (`tokenizer.cpp`, `check_*.cpp`, `llvm_backend_*.cpp`), built as one unit from `main.cpp`. Nothing enforces an order; no stated reason found.

## What they share

- **One order:** utilities and interning, then source files and locations, lexer, parser, checker, lowering to LLVM, object files and linking, the programs on top.
- **Error messages low,** below every phase (Carbon lowest of all; Clang's Basic; Rust's bottom crate), collected rather than thrown, with **one list of every kind** (Carbon's `kind.def`).
- **Interning low and shared,** and **locations as small numbers** into a table of files, not structs of file, line and column.
- **The code generator reads the checked program's data, not the checker** (Carbon): data and the code building it are separate folders.
- **The driver and the language server** are users of the same libraries.

## Where they differ, and what Caracal can take

- **Parser above or below the checker:** all but Clang keep it below. Clang's reason is C++'s grammar, which needs types to parse; Caracal's syntax does not.
- **Whole files or demand-driven queries:** Carbon and Clang run each phase over a whole file; Rust, Swift and Zig use cached queries, for incremental builds. A layer table fits both; the choice is the pipeline's, when compile time is measured (phase 2 onward).
- **How the order is enforced:** Carbon's build files, Rust's crates, or nothing (Odin). Caracal's docs check reads every `#include` against `docs/LAYOUT.md`.
