# Measuring compile time

How Clang, LLVM, Rust, Zig and Go measure and report how long compiling takes, stage by stage, and how they watch it over time. Read on Dec 2 2026 for the `fib-milestone` step ("compile time measured", Rust's top complaint). Unsourced facts are marked *(unconfirmed)*.

## Reports for the user

| Tool | Flag | What it shows |
|---|---|---|
| **Clang** | `-ftime-report`, `=per-pass` or `=per-pass-run`; `-ftime-report-json` ([reference](https://clang.llvm.org/docs/ClangCommandLineReference.html)) | LLVM's `Timer` table: `Total Execution Time: X seconds (Y wall clock)`, then columns User, System, User+System, Wall, Mem, Instr and Name, the zero ones left out ([Timer.cpp](https://raw.githubusercontent.com/llvm/llvm-project/main/llvm/lib/Support/Timer.cpp)) |
| **Clang** | `-ftime-trace[=<file or dir>]`, `-ftime-trace-granularity=<µs>`, `-ftime-trace-verbose` (2 to 3 times bigger) | A Chrome Tracing JSON file: time across, nested stages down; opens in `chrome://tracing` or Perfetto |
| **LLVM** | `-time-passes` in `opt` and `llc` ([opt](https://llvm.org/docs/CommandGuide/opt.html)) | "the amount of time needed for each pass", on standard error |
| **Rust** | `-Z time-passes`, `-Z time-passes-format=text\|json` ([PR 107718](https://github.com/rust-lang/rust/pull/107718)) | One line a pass: `time: 0.004; rss: 45MB -> 49MB (+4MB) parse_crate` (a user's post, [forum](https://users.rust-lang.org/t/how-to-identify-relevant-time-passes-to-crates/119395)) |
| **Rust** | `-Z self-profile` ([unstable book](https://doc.rust-lang.org/beta/unstable-book/compiler-flags/self-profile.html)) | Three binary files read by measureme's tools: `summarize` a table, `inferno` a flame graph, `crox` Chrome's format |
| **Cargo** | `cargo build --timings` ([timings](https://doc.rust-lang.org/cargo/reference/timings.html)) | `target/cargo-timings/cargo-timing.html` plus a timestamped copy for comparing: a timeline of each compiler run, codegen in lavender, a concurrency graph, totals per unit |
| **Zig** | `zig build --time-report`, since 0.15 ([0.15.1 notes](https://ziglang.org/download/0.15.1/release-notes.html)) | In the build's web page: each step's time, the files and declarations that took longest to analyse, LLVM's pass times. On `zig build-exe` directly *(unconfirmed)* |
| **Go** | `go tool compile -bench file`, `-cpuprofile`, `-memprofile`, `-traceprofile` ([flag.go](https://raw.githubusercontent.com/golang/go/master/src/cmd/compile/internal/base/flag.go), [cmd/compile](https://pkg.go.dev/cmd/compile)); `go build -toolexec prog` wraps and can time each tool ([cmd/go](https://pkg.go.dev/cmd/go)) | Benchmark times appended to a file; Go's own profiles |

- **Why a timeline:** Aras Pranckevičius wrote `-ftime-trace` because compilers' reports "seem to be geared towards the compiler developers themselves", while users want to know whether includes, parsing, templates or codegen are slow. Chrome's JSON was "trivial to write" ([blog, 2019](https://aras-p.info/blog/2019/01/16/time-trace-timeline-flame-chart-profiler-for-Clang/)).
- **Zig's lesson:** time per declaration is something the user can act on; a per-stage table mostly serves the compiler's makers.

## LLVM's own profiler

`llvm/Support/TimeProfiler.h` ([source](https://raw.githubusercontent.com/llvm/llvm-project/main/llvm/include/llvm/Support/TimeProfiler.h)):

- `timeTraceProfilerInitialize(granularity, procName, …)` once; an RAII `TimeTraceScope scope("Name", detail)` around each stage, the detail a closure not called while tracing is off; at the end `timeTraceProfilerWrite(…)` and `timeTraceProfilerCleanup()`; worker threads call `timeTraceProfilerFinishThread`.
- When not initialised, "the overhead is a single branch".
- Clang's `cc1_main.cpp` does exactly this: initialise when a trace path is set, compile, write and clean up ([cc1_main.cpp](https://raw.githubusercontent.com/llvm/llvm-project/main/clang/tools/driver/cc1_main.cpp)).
- A front end using it gets LLVM's optimiser and codegen scopes in the same file; which passes appear without more flags *(unconfirmed)*.

## Watching it over time

- **Rust's rustc-perf** (perf.rust-lang.org): scenarios `full`, `incr-full`, `incr-unchanged`, `incr-patched`; profiles `check`, `debug`, `opt`; 3 runs, the minimum kept ([glossary](https://github.com/rust-lang/rustc-perf/blob/master/docs/glossary.md)). A change is significant above Q3 + 3×IQR of past changes ([analysis](https://github.com/rust-lang/rustc-perf/blob/master/docs/comparison-analysis.md)).
- **Its metric is instructions, not time:** wall time "has high variance", many results outside ±1%, outliers at −8.9% and +9.7%; instruction counts are "a high-quality proxy" where 0.3% "can be reliably detected"; cycles follow wall time better but are noisy too (Nethercote, 2019, [internals](https://internals.rust-lang.org/t/what-is-perf-rust-lang-org-measuring-and-why-is-instructions-u-the-default/9815)).
- **Go's compilebench** compiles fixed packages (Template, Unicode, GoTypes, Compiler, SSA, …, plus link and size benchmarks) and prints `name 1 N ns/op N user-ns/op`, wall and user CPU time, with `-alloc` bytes and allocations. Used as `-count 10` for old and new, compared by `benchstat` ([main.go](https://raw.githubusercontent.com/golang/tools/master/cmd/compilebench/main.go), [docs](https://pkg.go.dev/golang.org/x/tools/cmd/compilebench)).
- **Instructions and time can disagree:** in Tratt's multithreaded example wall time fell about 7% while instructions rose about 5%. Instructions for small changes, wall time for whole programs ([Tratt, 2022](https://tratt.net/laurie/blog/2022/what_metric_to_use_when_benchmarking.html)).
- **Repetitions and caches:** rustc-perf 3 runs and the minimum, compilebench `-count 10`, hyperfine at least 10; `--warmup` for a warm cache, `--prepare` to empty it before each run for a cold one ([hyperfine](https://github.com/sharkdp/hyperfine)).
- **On Windows:** the `instructions:u` counter comes from Linux's `perf`; a Windows equivalent *(unconfirmed)*.

## Options for Caracal

- **A table per stage:** one RAII timer around each stage (reading, lexing, parsing, checking, lowering, LLVM, linking), wall and CPU time printed on standard error, a JSON form beside it; LLVM's pass timer can split its share.
- **A timeline file:** the same scopes as LLVM's `TimeTraceScope`, so one Chrome-trace JSON nests Caracal's stages with LLVM's own; a single branch when off; later time per function, as Zig shows.
- **A benchmark set over time:** fixed `.car` programs compiled N times, the minimum kept, wall time (plus instructions where the system gives them), compared against `main` with a noise threshold.
- They stack: a table or timeline for the user, the set for catching a slower compiler.
