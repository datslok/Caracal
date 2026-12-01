# Errors

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

Errors are **values underneath**: a failing function returns its error, which is as cheap as Whisker's error codes. On top sits Python's shape:

```
try:
    settings := try loadSettings("sim.cfg")
except FileNotFound:
    settings := Settings()
```

- **`try` before a call marks a line that can fail.** **Rule (the user's): leaving it out is a warning, not an error,** even inside a `try:` block. With it, as above, is best practice and gives no warning.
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
