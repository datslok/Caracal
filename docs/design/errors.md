# Errors

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

Errors are **values underneath**: a failing function returns its error, which is as cheap as Whisker's error codes. On top sits Python's shape:

```
attempt
    settings := try loadSettings("sim.cfg")
except FileNotFound
    settings := Settings()
```

- **Rule (the user's choice, Dec 15 2026): `attempt` opens the block whose errors `except` handles; `try` only marks a call.** `try` alone opening a block is an error with the fix `attempt`, and a line starting with `try` is always a marked call. **Why:** each word has one job, so no `try` written twice and `try loadSettings("sim.cfg")` alone can't also read as a one-line block, while the marks still show which lines can fail, as Swift's `do` and `try` do. `attempt … except FileNotFound` reads as a sentence and says the block expects an error. Against it: Python's `try:` habit breaks, and `attempt` can't be a name. Weighed: `try` for both, Python's words but the doubled `try`; no marks inside the block (Python, Mojo), the least to write but the failing lines unseen; the words `do` (Swift's, but alone it looks like a loop's) and `watch` (in games a value followed as it changes) ([research](../research/ERROR_HANDLING_FORMS.md)).
- **`try` before a call marks a line that can fail.** **Rule (the user's): leaving it out is a warning, not an error,** even inside an `attempt` block. With it, as above, is best practice and gives no warning.
- **An unhandled error travels up by itself** to the caller, and so on. If it reaches the top, the program stops and says what went wrong and where, as Python does.
- **Rule (the user's, Dec 1 2026): a public function that can fail says `raises` in its first line,** before `:=`; the compiler works out the rest. Leaving it out is a warning, like a missing `try`. Private functions and functions that can't fail need nothing, and an interface method says it too, since the compiler can't see which struct fills it in:

  ```
  loadSettings(path: Text) -> Settings raises :=
      text := try readFile(path)
      return parse(text)

  private parse(text: Text) -> Settings :=   # private: worked out
      ...

  Saveable := interface
      save(self, path: Text) raises
  ```

  **Why:** whether a function can fail is part of its promise to callers in other files; inferred, a change deep inside can ripple out unseen. Nim and Mojo both started by inferring it and moved to writing it ([Julia and Nim](../research/COMPARE_JULIA_NIM.md), [Mojo](../research/COMPARE_MOJO_CODON.md)). Inside one file you see the code anyway, so private helpers stay light.
- **Both warnings are quiet in scripts, the REPL and notebooks,** so `data := readFile("results.csv")` just works there; and on in projects, where the zero-warnings habit means every failing line gets its `try` and every public function that can fail its `raises`.
- **Bugs panic:** an index out of range, a whole number that overflows or a failed `assert` stops the program with a message and the call stack.
- **Rule (the user's, Dec 2 2026): a run-time error looks like the compiler's messages,** with "at run time" saying when it was found:

  ```
  error at run time: 255 + 1 doesn't fit in u8
   --> game.car:12:7
  ```

  **Why:** one shape for everything Caracal prints, learned once by people, editors and agents, and it can grow the source line and its `^^^` as compile errors have. A one-line form (`game.car:12:7: overflow: …`) would be a second shape ([research](../research/LOWERING.md)).
- **Rule (the user's, Dec 2 2026): a run-time error goes to standard error,** as in Rust, Go, Zig and Python, with any `print` output still held back written out first, so the order on screen stays right. **Why:** `caracal run sim.car > results.txt` keeps the file to the program's own output while the error still shows; on standard output it would hide in the file and break whatever reads it next.
- **Rule (the user's, Dec 2 2026): a run-time error ends the program with exit code 101,** Rust's, the same on every system, one named constant. **Why:** the code says whose fault it was: 101 is a bug, fix the code; 1 or a program's own code is an expected failure (a missing file, bad input), fix the situation. Scripts, agents and `caracal test` can tell them apart without reading text; 1 would make them look alike, 2 often means wrong arguments *(from memory)*, and a trap's code can't print a message.
- **The call stack came in its own step, right after phase 2** (the user's choice, Dec 2 2026), a run-time error first printing its message and `file:line:column`, which needs no debug data. **Why:** the line where it broke is usually what's needed; the stack needs research of its own (Go's table built into every program against Rust reading Windows' debug files, [checked](../research/CALL_STACK.md)) and shouldn't be squeezed into the loops-and-functions step ([research](../research/LOWERING.md)).
- **Rule (the user's, Dec 3 2026): a program names its call stack from a table of its own,** as Go does: the compiler writes a compact table of functions, lines and inlined calls into every program, made from LLVM's line tables after code generation, and a small runtime function looks the return addresses up when an error stops it. **Why:** it works however the program is run, directly, copied to another machine or as a ClowderOS app, and the lookup is small code of our own; DWARF read by the program (Zig's way) needs a bigger, intricate reader in every program, and `caracal` naming the addresses works only under `caracal run`. Nim's record pushed on every call costs time on every call; Windows' DbgHelp (Rust's way) isn't safe from two threads and needs the debug file beside the program. Debuggers' DWARF or PDB is a step of its own ([research](../research/CALL_STACK.md)).
- **Rule (the user's, Dec 3 2026): the stack is one line a call, innermost first, under the error's place,** each in the form editors jump to, with the column, so two calls on one line are told apart:

  ```
  error at run time: 255 + 1 doesn't fit in u8
   --> game.car:12:7 in grow
  called from game.car:30:5 in update
  called from game.car:41:1
  ```

  **Why:** one shape with the compiler's ` --> ` line, every line read the same way by people, editors and agents, half the lines of Rust's numbered two-line frames ([research](../research/CALL_STACK.md)). Inlined calls show as calls of their own, as in Go, Rust, Zig and Swift.
- **A copy is named by its parameters as a definition writes them** (the user's choice, Dec 5 2026): `in half(x: i64)`, `in scale(x: u8, factor: f64)`, so the copies of one function are told apart ([functions](functions.md)); a function with every type written keeps its plain name, `in scale`. **Why:** it reads like Caracal's own `x: i64`, so a learner sees which parameter had which type; `half(i64)`, Clang's `f<int>` way, was shorter.
- **Rule (the user's, Dec 3 2026): a line in the script's own lines, outside any function, ends at its place,** with no "in …": `called from game.car:41:1`. **Why:** the line keeps the shape editors and agents read, adds no word to learn and can't clash with a function the user names `main`; the stack's last line is almost always the script, where the program started. `in main` (C, Go, Rust) would name a function that doesn't exist; `in the script` adds words; Python writes `in <module>` *(from memory)*.
- **Rule (the user's, Dec 3 2026): calls from one place repeated in a row fold into one line,** `called from game.car:5:12 in fib, 9,997 times`, **then at most the innermost 50 and outermost 50 lines are shown,** with `… 9,900 calls left out …` between, the limit one named constant. **Why:** deep recursion reads in three lines saying what happened, and any stack prints at a fixed size with both ends, where it broke and how it started. Python folds repeats after three, "[Previous line repeated N more times]" ([traceback.py](https://github.com/python/cpython/blob/main/Lib/traceback.py)); Go keeps 50 and 50 ([research](../research/CALL_STACK.md)).
- **Rule (the user's, Dec 3 2026): a repeating cycle of calls folds too,** printed once, then one line counting it, before the 50-and-50 limit applies; cycles up to a fixed length, one named constant (32 to start), longer ones print as before:

  ```
  called from parity.car:2:12 in isEven
  called from parity.car:4:12 in isOdd
  … the 2 calls above repeat 87,378 more times …
  ```

  **Why:** mutual recursion (parsers, games' state machines) reads in three lines instead of a hundred alternating ones, every line still in the form editors jump to, the count in the same `…` style as calls left out; it helps every run-time error's stack. A cycle folds when seen at least three times in a row; twice, its lines print, as four lines read as easily as three. The printer looks ahead over a fixed window of frames, 128 of them, 512 bytes, which fits the stack overflow's reserved patch. .NET and Julia fold cycles; Python and Go don't ([research](../research/STACK_OVERFLOW.md)).
- **Running out of stack is a run-time error with its call stack** (the user's choice, Dec 3 2026): the OS's guard page notices it, so a call costs nothing more; a handler installed at start prints the error and the stack from where it broke, in a patch of stack reserved for it (Windows' stack guarantee; on Linux, the signal stack it needs anyway), then exits with 101. **Every program carries it** (the user's choice, Dec 3 2026): about 4 KB once and two calls at start, a cost that stays flat; carrying it only where a function can reach itself would spare the smallest programs that, but functions passed as values and interfaces make the compiler guess, and a wrong guess is a plain crash. It reads (the user's choice, Dec 3 2026), the size the program's own stack:

  ```
  error at run time: stack overflow: calls nested too deep for the 8 MB stack
   --> deep.car:2:12 in down
  called from deep.car:2:12 in down, 174,758 times
  called from deep.car:4:7
  help: a function that calls itself needs a case that stops it, like `if n < 2 then return n`
  ```

  **Why the wording:** "stack overflow" is the term people and agents search for (Rust, Go, .NET, Zig); the rest says what happened without guessing, right for a runaway recursion and a deep one meant alike, and names the limit to raise; "(endless recursion?)" would send a deep recursion's author hunting a bug that isn't there. The patch is 32 KB, the `stackOverflowRoomKilobytes` setting; a test overflows with half of it, so the printer's growth fails a test long before a program. **Why:** the stack shows which recursion ran away, with the printer every run-time error already uses; the printer streams its lines, so it needs about 2 KB however deep the stack. A stack made beforehand and switched to (Julia's, .NET's) is more code and a second stack in every program, worth it only if the printer ever needs far more; a message alone (Rust's) can't say which function recursed; a check on every call (Go's, Python's) costs every program for what the guard page does free ([research](../research/STACK_OVERFLOW.md)).
- **Rule (the user's, Dec 3 2026): a source file is named relative to the folder `caracal` runs in,** in the compiler's messages and in a program's call stack alike: in `E:/games`, `caracal run E:/games/game.car` shows `game.car:12:7`; from `E:/`, `games/game.car:12:7`; a file outside it, `../other/game.car`. On another drive, where no relative path exists, the path as typed. Once there are projects (phase 8), relative to the project's folder, as Go's `-trimpath` and Rust's path remapping do *(from memory)*. **Why:** editors still jump to it, and no folder names outside the project travel inside a shared program; as typed, `E:/games/game.car` put folders into every program and made the same source build differently from different folders; the file name alone can't tell apart two `game.car` in different folders, once there are modules.

## The compiler's messages

- **Rule (the user's, Dec 21 2026): we don't babysit: if your code clearly says what it does, it runs, even if it looks odd. But it should be easy not to make mistakes: one line shouldn't quietly mean two different things.** It refines their rule of Dec 14, that an error stops what would break the program, not what may only be wrong logic. Two names for one ship are allowed, though `b.fuel += a.fuel` then `a.fuel = 0` loses its fuel ([memory](memory.md)). **Why:** Caracal can't know what a programmer wants to make.

**The user's choice, Dec 1 2026,** after [the research](../research/PARSER_AND_ERRORS.md): Rust's shape in plain words. A typo in `fib.car`:

```
error: `fibb` isn't defined
 --> fib.car:7:11
  |
7 |     print(fibb(n))
  |           ^^^^
  |
help: did you mean `fib`? It's defined on line 1
```

- **The line as written, the spot underlined,** one plain statement of what's wrong, then a hint when there is one.
- **Position first:** `file:line:column`, so editors and agents jump straight there. A one-line form (`fib.car:7:11: error: …`) serves editors and tests.
- **A column counts characters** (the user's choice, Dec 2 2026, after [the research](../research/COLUMNS.md)), from 1, as Python: in `energy := θ² + velocty`, `velocty` is at column 16, though `θ` and `²` take two bytes each. Bytes (Clang, Go, Zig) would say 18 and send an editor's click two places too far. Characters and screen width part only on emoji and East Asian text, found in strings and comments; the `^^^^` is placed by screen width regardless, and the JSON form adds the byte offset for tools.
- **A JSON form for tools and AI agents:** each message as data (file, line, column, message, hints), chosen by a setting (`--set messageFormat=json`).
- **One JSON object a line, a summary last** (the user's choice, Dec 2 2026, after [the research](../research/DIAGNOSTICS_FORMS.md)), as rustc: `{"type":"message","kind":"unknown-name",…}` per message, then `{"type":"summary","errors":1,"warnings":1}`. **Why:** an agent reads each line as it comes, and a crash halfway leaves the lines before it whole. One array a run (GCC's, deprecated in GCC 15) can't be read until the end; SARIF is about 15 nested lines an error and can come later as an extra output.
- **Fixes as exact edits:** a hint that can be applied says what to replace and where ("line 7, columns 11 to 14: `fib`"), so an editor or an agent applies it directly (Clang's fix-its, Rust's suggestions *(from memory)*).
- **Every fix shows its fixed line** (the user's choice, Dec 2 2026), under its help line, the change marked as modern rustc does; a help line without an edit stays one line. **Why:** you see exactly what to type and where, and no one judges message by message which fixes are shown; the limit of 20 bounds the length.

```
help: did you mean `fib`? It's defined on line 1
  |
7 |     print(fib(n))
  |           ~~~
```

- **A fix is `sure` or `maybe`** (the user's choice, Dec 2 2026, after [the research](../research/DIAGNOSTICS_FORMS.md)). `sure` is only what the compiler itself assumed when it went on (Clang's rule), so applying it never brings a new error: `x'` to `x′`. `maybe` is a good guess to look at first: `fibb` to `fib`. Help that is only an example ("as in `x: f64`") has no edit. **Why:** agents keep the exact edit for the commonest mistake, a typo, and know which edits are safe; Rust's other two levels (placeholders, unknown) are no edit and old code's silence.
- **A note shows another place the message needs** (the user's choice, Dec 5 2026): `note:` and its words, then that place's ` --> ` line, its line of code and the spot underlined, after the message's own lines and before its help; in the one-line form a line of its own (`fib.car:7:7: note: …`), in JSON a `notes` list of `{message, span}`. First used for the calls that made a copy ([functions](functions.md)).
- **Why:** the most familiar shape for people coming from Rust and Python, and the easiest for agents, who have seen it countless times; Elm's first person costs words, Carbon's box drawing garbles in some terminals.
- **A message names the lesson that teaches what went wrong** (the user's choice, Dec 8 2026), as the command that shows it in the terminal:

  ```
  help: compare it, as in `speed != 0`
  lesson: caracal learn choices
  ```

  **Why:** it works today and without internet, always matches the Caracal that printed it, and agents can run it too; rustc's `--explain E0308` does the same ([research](../research/DIAGNOSTICS_FORMS.md)). **The Learn website's address joins as a second line** once the site exists (phase 12); alone it would give learners nothing until then. Each lesson is named once a run, under the first message it fits; the JSON form gives it on every message, the one-line form on none. Only a lesson that really teaches the mistake is named.
- **No error codes for now** (the user's choice, Dec 2 2026): no Rust-style `E0425`. The JSON form carries each message's kind as a stable name (`unknown-name`) for agents to match on. Codes can come later without breaking anything.
- **At most 20 errors a run** (the user's choice, Dec 2 2026), then "too many errors (20); fix these and run again, or raise --set maxErrors". The first errors are usually the real ones; the limit lives in `Settings` (rule 5), and the JSON form follows it too.
- **Colour only in a terminal** (the user's choice, Dec 2 2026): plain when the output goes to a file, a pipe or an agent, none at all when `NO_COLOR` is set, and settable with `--set`, as Python 3.13 and Rust do.
- **Colour's order, first match wins** (the user's choice, Dec 2 2026, after [the research](../research/DIAGNOSTICS_FORMS.md)): `--set color=always|never`; then `NO_COLOR`, before `FORCE_COLOR` (Python 3.13's order); `TERM=dumb` off; otherwise on exactly when the messages go to a terminal, MSYS2's counted (Rust, Git and Go count it). The JSON form never has colour. **Why:** turning colour off is the wish that hurts most when ignored; force-color.org states no order, only a code sample.
