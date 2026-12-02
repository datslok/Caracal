# `caracal run` and `build`

Where a run's `.exe` goes, what its fingerprint covers, cleaning the cache, two runs at once, timeouts, Ctrl-C, exit codes, `build`'s name for its output and the program's arguments. Read on Dec 2 2026 for the `run-command` step, mostly from each tool's current source. Unsourced facts are marked *(from memory)*. What came before: [BACKEND_WINDOWS.md](BACKEND_WINDOWS.md), "`caracal run`".

## Where the `.exe` goes for a lone file

| Tool | Where | Kept |
|---|---|---|
| **Zig** `zig run` | The per-user cache: `%LOCALAPPDATA%\zig`, else `$XDG_CACHE_HOME/zig` or `~/.cache/zig`; `<cache>/o/<digest>/<name>.exe`. `run` never looks for a project (`.run => .global`); `.zig-cache` only beside a `build.zig` ([main.zig][zig-main], [introspect.zig](https://raw.githubusercontent.com/ziglang/zig/master/src/introspect.zig)) | Yes |
| **Go** `go run` | Since 1.24, "Executables created by go run … are now cached in the Go build cache" ([Go 1.24](https://go.dev/doc/go1.24), [run.go](https://raw.githubusercontent.com/golang/go/master/src/cmd/go/internal/run/run.go)); `GOCACHE`, `%LocalAppData%\go-build` *(from memory)* | Yes |
| **Cargo** scripts (`-Zscript`) | `{cargo-cache-home}/build/{hash of the script's path}` ([workspace.rs](https://raw.githubusercontent.com/rust-lang/cargo/master/src/workspace/workspace.rs)), to "avoid problems with the … parent directory being read-only" and "avoid cluttering the user's directory" ([unstable](https://doc.rust-lang.org/nightly/cargo/reference/unstable.html)) | Yes |
| **Nim** `nim r` | `nimcache`: `~/.cache/nim/<project>_d` (or `_r`), `$HOME\nimcache\…` on Windows ([nimc](https://nim-lang.org/docs/nimc.html)) | Yes |
| **Odin** `odin run` | The current folder, named after the file ([build_settings.cpp](https://raw.githubusercontent.com/odin-lang/Odin/master/src/build_settings.cpp)) | Deleted unless `-keep-executable` ([main.cpp][odin-main]) |
| **Mojo** `mojo run` | Not documented ([docs](https://docs.modular.com/mojo/cli/run)) | ? |

- **The pattern:** every tool that keeps the `.exe` keeps it in a per-user cache; only Odin writes into the current folder, and deletes it after.
- This corrects BACKEND_WINDOWS.md's Go row (a temporary folder, deleted): true before Go 1.24.

## What the fingerprint covers

- **Zig** ([Cache.zig][zig-cache], [Compilation.zig](https://raw.githubusercontent.com/ziglang/zig/master/src/Compilation.zig)): two layers.
  - The key hashes the compiler's version, the back end, every option, the target and each file's path.
  - A manifest per key, `h/<digest>.txt`, holds a line per file: `size inode mtime hexdigest prefix path`. A file's contents are hashed again only when its size, time or inode changed.
  - **Coarse clocks:** a file not older than a freshly touched `timestamp` file is stored with time 0, so it is hashed again next time.
- **Nim** ([extccomp.nim](https://raw.githubusercontent.com/nim-lang/Nim/devel/compiler/extccomp.nim), [main.nim](https://raw.githubusercontent.com/nim-lang/Nim/devel/compiler/main.nim)): the command line, the SHA-1 of the `nim` program itself, the configuration, and the SHA-1 of every source file, **hashed every time**.
- **Cargo** ([fingerprint](https://raw.githubusercontent.com/rust-lang/cargo/master/src/compiler/fingerprint/mod.rs)): file times by default; the unstable `checksum-freshness` compares "first the file size, and then the checksum".
- **Go:** "correctly accounts for changes to Go source files, compilers, compiler options" ([cmd/go](https://pkg.go.dev/cmd/go)).
- **The hash's name:** Zig: SipHash-128, 32 hex characters, "not … to withstand attacks"; Cargo: 64 bits, 16 hex ([hex.rs](https://raw.githubusercontent.com/rust-lang/cargo/master/src/util/hex.rs)); Nim SHA-1; Go SHA-256 *(from memory)*.

## Cleaning the cache

- **Zig:** never; `Cache.zig` has no eviction. One user's cache reached 146 GB ([ziggit](https://ziggit.dev/t/my-zig-cache-keeps-blowing-up/10458)).
- **Go** ([cache.go](https://raw.githubusercontent.com/golang/go/master/src/cmd/go/internal/cache/cache.go)): an entry's time is touched when used, at most once an hour; at most once a day, entries unused for **5 days** are deleted.
- **Cargo:** downloaded packages only, unused for a month, at most once a day, skipped silently when the lock is taken ([blog](https://blog.rust-lang.org/2023/12/11/cargo-cache-cleaning/)); build folders are not cleaned yet.
- **Nim:** never; it "makes it easy to delete all generated files".

## Two runs at once

- **Zig** ([Cache.zig][zig-cache], [main.zig][zig-main]): builds into `tmp/<random>/`, then renames the folder to `o/<digest>`; on Windows a rename over an existing folder fails with `AccessDenied`, so it deletes the old one and retries.
  - The manifest file is the lock: exclusive while building, so a second identical build waits; shared on a hit; let go before the child starts, "so that whatever this child process wants to do won't deadlock".
  - A hit while the same `.exe` runs just starts it again: starting needs no write.
- **Go** retries up to three times when "another go command instance was racing against us to write the executable" ([base.go](https://raw.githubusercontent.com/golang/go/master/src/cmd/go/internal/base/base.go)).

## Timeouts

- **GNU `timeout`:** exit code **124** on a timeout, 125 its own failure, 126 can't start, 127 not found, 137 when killed; prints nothing unless `--verbose` ([timeout.c](https://raw.githubusercontent.com/coreutils/coreutils/master/src/timeout.c)).
- **Python:** kills, waits, then raises "Command '%s' timed out after %s seconds" ([subprocess.py](https://raw.githubusercontent.com/python/cpython/main/Lib/subprocess.py)).
- **Go's tests:** 10 minutes by default, 0 for none; "test timed out after %v" ([testing.go](https://raw.githubusercontent.com/golang/go/master/src/testing/testing.go)).
- **nextest:** SLOW after 60 s, then TIMEOUT; on Windows it kills at once ([nexte.st](https://nexte.st/docs/features/slow-tests/)).

## Ctrl-C while waiting

- **Cargo** ([process_builder.rs](https://raw.githubusercontent.com/rust-lang/cargo/master/crates/cargo-util/src/process_builder.rs)): on Windows `SetConsoleCtrlHandler` with a handler returning TRUE, "let the child process handle it", then waits.
- **Odin** ([main.cpp][odin-main]): the same, "outlive it so its executable can be removed", taken off after the wait.
- **Go:** `signal.Notify(os.Interrupt)`, so `go run` outlives Ctrl-C and the child gets it ([signal.go](https://raw.githubusercontent.com/golang/go/master/src/cmd/go/internal/base/signal.go)).
- **Zig:** no handler; it dies with the child.

## Exit codes

- **Cargo** ([run.rs](https://raw.githubusercontent.com/rust-lang/cargo/master/src/bin/cargo/commands/run.rs), [process_error.rs](https://raw.githubusercontent.com/rust-lang/cargo/master/crates/cargo-util/src/process_error.rs)): the child's whole 32-bit code; names Windows' crash codes in its message (`STATUS_ACCESS_VIOLATION`, `STATUS_STACK_OVERFLOW`, `STATUS_CONTROL_C_EXIT`).
- **Odin:** the whole `DWORD`.
- **Zig** ([Child.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/process/Child.zig)): cut to 8 bits, so `0xC0000005` becomes 5.
- **Go:** prints "exit status N", exits 1.

## `build`'s output

- **Zig, Go, Odin, Mojo:** `name.exe` from the (first) source file, in the **current folder**; changed with `-femit-bin`, `-o`, `-out:` or `-o` ([mojo build](https://docs.modular.com/mojo/cli/build)).

## The program's own arguments

- **After `--`:** `cargo run -- a b`, `zig run f.zig -- a b`, `odin run . -- a b`.
- **After the file:** `go run f.go a b`, `nim r f.nim a b`.

## What this means for Caracal

- **The cache:** per-user (`%LOCALAPPDATA%\caracal`), as all four that keep it; this differs from building.md's "in the project", decided before this research, so it goes back to the user.
- **The fingerprint:** Zig's two layers, so a file's contents are hashed again only when it changed (rule 8); Nim's every-time hash grows with the program.
- **The hash:** 128 bits, 32 hex characters, any fast hash; LLVM has BLAKE3 (`llvm/Support/BLAKE3.h`, in MSYS2's LLVM 23 [checked]).
- **Writing:** a temporary folder renamed into place, the manifest a lock let go before the program starts.
- **Cleaning:** Go's (touch when used, trim daily, a limit in days), the numbers in the settings struct.
- **Ctrl-C:** Cargo's and Odin's handler, so the program decides; the job object covers `caracal` being killed.
- **Exit codes:** the whole 32 bits, as Cargo and Odin; crashes named in a message, as Cargo.
- **Timeout:** 124 (GNU), and one line naming the limit, as Python.
- **`build`:** `fib.car` makes `fib.exe` in the current folder.
- **Arguments:** after `--`, once Caracal programs can read them.

[zig-main]: https://raw.githubusercontent.com/ziglang/zig/master/src/main.zig
[zig-cache]: https://raw.githubusercontent.com/ziglang/zig/master/lib/std/Build/Cache.zig
[odin-main]: https://raw.githubusercontent.com/odin-lang/Odin/master/src/main.cpp
