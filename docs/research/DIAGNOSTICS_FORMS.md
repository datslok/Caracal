# Printing messages: the JSON form, fixes, colour, the limit

Read on Dec 2 2026 for phase 2's `diagnostics-forms` step. The human shape, the JSON form's existence, exact fixes, colour only in a terminal and the limit of 20 are decided (`docs/design/errors.md`); this file is about how each is done elsewhere. Each claim was read at its source unless marked *(unverified)*.

## rustc's JSON

[rustc's JSON docs](https://doc.rust-lang.org/rustc/json.html):

- **One object per line:** "JSON messages are emitted one per line to stderr." Each has a `$message_type` (`diagnostic`, `artifact`, `future_incompat`, `section_timing`); readers must accept new fields and new values.
- **A message:** `message`, `code` (`{code, explanation}` or null), `level` (error, warning, note, help, failure-note), `spans[]` (may be empty), `children[]` (same shape, one level deep only), `rendered` (the human text in full).
- **A span:** `file_name`; `byte_start`/`byte_end` (from 0, end excluded); `line_start`/`line_end` (from 1, end included); `column_start`/`column_end` (from 1, end excluded, counting "Unicode Scalar Values", so characters, as Caracal decided); `is_primary`, `text[]`, `label`, `suggested_replacement`, `suggestion_applicability`, `expansion`.
- **A suggestion** is a span's `suggested_replacement`, usually on a `help` child, so one suggestion edits one place.
- **The summary** "aborting due to N previous errors" is an ordinary error with no spans ([json-short.stderr](https://rust.googlesource.com/rust/+/HEAD/tests/ui/json/json-short.stderr), [compiletest's json.rs](https://doc.rust-lang.org/nightly/nightly-rustc/src/compiletest/json.rs.html)); readers find it by matching its text.
- **Flags** ([command line](https://doc.rust-lang.org/rustc/command-line-arguments.html)): `--error-format=human|json|short`; `--json=diagnostic-short|diagnostic-rendered-ansi|…`; `--json` with `--color` is refused.

### Applicability

Each suggestion says how sure it is ([json.html](https://doc.rust-lang.org/rustc/json.html)):

| Level | Meaning |
|---|---|
| MachineApplicable | "definitely what the user intended… should be automatically applied" |
| MaybeIncorrect | "may be what the user intended… should result in valid Rust code" |
| HasPlaceholders | contains placeholders like `(...)`; can't be applied automatically |
| Unspecified | unknown |

`cargo fix` applies only MachineApplicable, unless told "Everything" ([rustfix](https://raw.githubusercontent.com/rust-lang/cargo/master/crates/rustfix/src/lib.rs)).

### In the human form

A short suggestion sits inline as a label under the `^^^`; a longer one gets its own `help:` block repeating the fixed line ([rustc dev guide](https://rustc-dev-guide.rust-lang.org/diagnostics.html)). Newer rustc marks additions `+++` and replacements `~~~` there *(from memory, unverified)*.

## Clang

[Clang's manual](https://clang.llvm.org/docs/UsersManual.html), [Internals](https://clang.llvm.org/docs/InternalsManual.html):

- **Formats:** `-fdiagnostics-format=clang|msvc|vi|sarif`; SARIF is "currently unstable". No JSON of its own.
- **Fix-its as text:** `-fdiagnostics-parseable-fixits` prints `fix-it:"t.cpp":{7:25-7:29}:"Gamma"`, a range ending before its end column; empty range inserts, empty text deletes. Columns count bytes.
- **When a fix-it is allowed:** only "when it's very likely they match the user's intent"; "Clang must recover from errors as if the fix-it had been applied"; a warning's fix-it "must not change the meaning of the code". Anything less sure goes on a note, and "Fix-its on notes are not applied automatically."
- **The limit:** `-ferror-limit`, default **20**, 0 for none; then the fatal "too many errors emitted, stopping now" ([DiagnosticCommonKinds.td](https://raw.githubusercontent.com/llvm/llvm-project/main/clang/include/clang/Basic/DiagnosticCommonKinds.td)), hiding the notes of what it stops. Only errors count, warnings made errors by `-Werror` included *(from memory)*.

## GCC

[GCC's formatting options](https://gcc.gnu.org/onlinedocs/gcc/Diagnostic-Message-Formatting-Options.html):

- **Formats now:** `text`, `sarif-stderr`, `sarif-file`; `-fdiagnostics-add-output=` writes several at once.
- **Its own JSON is deprecated** since GCC 15: "Users seeking machine-readable diagnostics from GCC should use SARIF" ([GCC 15 changes](https://gcc.gnu.org/gcc-15/changes.html)).
- **That JSON** ([GCC 14 manual](https://gcc.gnu.org/onlinedocs/gcc-14.2.0/gcc/Diagnostic-Message-Formatting-Options.html)) was one array for the whole run, so nothing could be read before the end. Each position gave `line`, `display-column`, `byte-column` and `column`; `fixits[]` were `{start, next, string}`, replacing up to but not including `next`.
- **Columns:** `-fdiagnostics-column-unit=display|byte`, display width by default; from 1.
- **The limit:** `-fmax-errors=n`, none by default ([warning options](https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html)); the docs speak only of errors.
- **Colour:** `-fdiagnostics-color=never|always|auto`, auto meaning standard error is a terminal; no word on NO_COLOR.

## SARIF 2.1.0

The [spec](https://docs.oasis-open.org/sarif/sarif/v2.1.0/errata01/os/sarif-v2.1.0-errata01-os-complete.html) and [schema](https://raw.githubusercontent.com/oasis-tcs/sarif-spec/main/sarif-2.1/schema/sarif-schema-2.1.0.json):

- **Heavy:** one error with a place is about 15 nested lines (`runs[0].results[0].locations[0].physicalLocation.region`), one document a run.
- **Columns:** `columnKind` is `utf16CodeUnits` or `unicodeCodePoints` (Caracal's), required when the tool reads text.
- **Fixes:** `fixes[]`, each with `artifactChanges[]`, each with `replacements[]` of a `deletedRegion` and optional `insertedContent`. An empty region is an insertion point. The rules on fixes' order (§3.55–3.57) weren't readable *(unverified)*.
- **Fit:** made for code-scanning services such as GitHub's; an agent reading output as it comes can't use it until the run ends.

## Others

- **Go:** `go vet -json` prints a tree, package → analyzer → `[{posn, message, category, end, suggested_fixes, related}]` ([print.go](https://go.googlesource.com/tools/+/master/internal/analysis/driverutil/print.go)); its field names have drifted ([issue 64548](https://go.dev/issue/64548)).
- **Zig:** no documented JSON messages; a 2018 `--machine-errors` was closed ([PR 1026](https://github.com/ziglang/zig/pull/1026)). Its build runner talks a binary protocol *(from memory)*.
- **TypeScript:** no JSON messages; `--pretty` only changes colour and layout ([options](https://www.typescriptlang.org/docs/handbook/compiler-options.html)).

## Colour

- **NO_COLOR:** off "when present and not an empty string"; command-line options still override it ([no-color.org](https://no-color.org)). Clang follows it.
- **FORCE_COLOR:** on when present and not empty ([force-color.org](https://force-color.org)); no stated order against NO_COLOR, though its sample lets FORCE_COLOR win. CLICOLOR and CLICOLOR_FORCE now call themselves deprecated ([bixense](https://bixense.com/clicolors/)).
- **Python 3.13:** `PYTHON_COLORS` first, then NO_COLOR, then FORCE_COLOR ("NO_COLOR … takes precedence over FORCE_COLOR"); `TERM=dumb` turns it off ([command line](https://docs.python.org/3/using/cmdline.html)).
- **rustc:** `--color auto|always|never`, auto meaning a terminal.

### Is standard error a terminal, on Windows?

- **`GetFileType`:** a console is `CHAR`, a file `DISK`, a pipe `PIPE` ([GetFileType](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfiletype)).
- **`GetConsoleMode`** "should not be used to determine whether a handle refers to a console"; Microsoft points to `NtQueryVolumeInformationFile` ([GetConsoleMode](https://learn.microsoft.com/en-us/windows/console/getconsolemode)). Rust's standard library does that, falling back to GetConsoleMode on Windows 7 ([is_terminal/windows.rs](https://raw.githubusercontent.com/rust-lang/rust/master/library/std/src/sys/io/is_terminal/windows.rs)).
- **MSYS2's mintty is a pipe,** so it looks like one; Rust, Git for Windows and go-isatty all treat a pipe named `msys-…-pty…` or `cygwin-…-pty…` as a terminal (same Rust file, [Git](https://code.googlesource.com/git/+/f7f90e0f4f58d493242078d17c0eba41dd3f1f79), [go-isatty](https://chromium.googlesource.com/external/github.com/mattn/go-isatty/+/refs/heads/master/isatty_windows.go)).
- **Colour codes:** set `ENABLE_VIRTUAL_TERMINAL_PROCESSING` (0x0004) with `ENABLE_PROCESSED_OUTPUT` through `SetConsoleMode`; failing with `ERROR_INVALID_PARAMETER` means an old Windows, so stay plain ([virtual terminal sequences](https://learn.microsoft.com/en-us/windows/console/console-virtual-terminal-sequences)). Clang uses the console's own colour calls unless `-fansi-escape-codes`.
- **VS Code and Windows Terminal** run programs on ConPTY, a real console, so they look like one *(unverified)*.

## Screen width

Where a message's `^^^^` goes when the line holds wide characters or combining marks:

- **GCC** ([gen_wcwidth.py](https://raw.githubusercontent.com/gcc-mirror/gcc/master/contrib/unicode/gen_wcwidth.py), [README](https://raw.githubusercontent.com/gcc-mirror/gcc/master/contrib/unicode/README), [utf8_gen.py](https://raw.githubusercontent.com/gcc-mirror/gcc/master/contrib/unicode/from_glibc/utf8_gen.py)): reads `UnicodeData.txt`, `DerivedCoreProperties.txt`, `EastAsianWidth.txt` and `HangulSyllableType.txt`. None for categories Mn and Me (and bidi class NSM), every `Default_Ignorable_Code_Point` but U+00AD, the soft hyphen, and Hangul jamo of type V and T; two for East Asian Width W and F, plus U+115F and two small forced ranges; one for everything else, ambiguous and unassigned included. No emoji data.
- **Rust's `unicode-width`** ([docs](https://docs.rs/unicode-width/latest/unicode_width/), [README](https://raw.githubusercontent.com/unicode-rs/unicode-width/master/README.md)): none for default-ignorables, `Grapheme_Extend` and Hangul V and T; two for W and F, and for emoji sequences (ZWJ, modifiers, emoji presentation); ambiguous two only in an East Asian context.
- **For Caracal:** GCC's character-by-character rules now, since code outside strings holds no sequences; Rust's sequence rules when strings arrive.

## Pointing to an explanation

- **Rust:** an error's code links to a long explanation with an example, read with `rustc --explain` or in the online index ([rustc dev guide](https://rust.googlesource.com/rust-lang/rustc-dev-guide/+show/refs/heads/main/src/diagnostics.md)). A run ends with "For more information about this error, try `rustc --explain E0308`", or lists the codes when there are several ([a test's output](https://sources.debian.org/src/rustc/1.88.0%2Bdfsg1-1/tests/ui/indexing/indexing-requires-a-uint.stderr)). Checked Dec 8 2026 through a search's summary.

## What this suggests for Caracal

- **The JSON form:** one object a line, as rustc, with a `type` on each and a summary object last (`{"type":"summary","errors":2,"warnings":1}`) rather than rustc's spanless error found by its text. SARIF can come later as an extra output if a service wants it.
- **Fixes:** a list of edits (file, start and end line and column, byte offsets, the new text), so one fix can change two places, as SARIF, GCC and Go do; with a sureness level, at least Rust's "apply it" against "a person should look". Clang's rule fits Caracal's recovery: a fix sure enough to apply is what the compiler itself assumed when it went on.
- **Colour, first match wins:** the `--set` setting, NO_COLOR, FORCE_COLOR, `TERM=dumb`, then whether standard error is a terminal (MSYS2's pipes counted), turning on the console's colour codes and staying plain if that fails. The JSON form never carries colour.
- **The limit counts errors only,** as Clang and GCC.
