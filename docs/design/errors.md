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
- **The compiler works out which functions can fail;** you don't write `raises`.
- **The warning is quiet in scripts, the REPL and notebooks,** and on in projects, where the zero-warnings habit means every failing line gets its `try`.
- **Bugs panic:** an index out of range or a failed `assert` stops the program with a message and the call stack.
