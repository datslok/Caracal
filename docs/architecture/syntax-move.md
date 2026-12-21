# The syntax move

Covers: `tools/move_syntax.py`, `tools/test_move_syntax.py`

A Python script that rewrites Caracal written in the old forms into the decided ones, once, so every program changes in one pass ([roadmap](../roadmap/phase-4-part-2.md), "Moved everywhere with the colons"). All of it is moved; the docs check now runs its check on every commit, so no old form comes back ([docs-check.md](docs-check.md)).

| Old | New | Part |
|---|---|---|
| `if c:`, `elif c:` | `if c then`, `elif c then` | headers |
| `for p in ps:`, `while c:` | `for p in ps do`, `while c do` | headers |
| `else:`, `except E:`, `test "name":` | `else`, `except E`, `test "name"` | headers |
| `try:` opening a block | `attempt` | headers |
| `p: mut Point`, `self: mut`, `mesh: keep Mesh` | `mut p: Point`, `mut self`, `keep mesh: Mesh` | parameters |

The decisions: [syntax.md](../design/syntax.md), [errors.md](../design/errors.md), [parameters.md](../design/parameters.md).

| Command | Does |
|---|---|
| `python -I tools/move_syntax.py headers` | Lists what it would change and what it can't, writing nothing |
| `python -I tools/move_syntax.py headers parameters --write` | Rewrites the files |
| `python -I tools/move_syntax.py --check` | Prints each old form left as `syntax: path:line: …`; exit code 1 on any |
| `python -I tools/test_move_syntax.py` | Its tests |

## Where it looks

- **Caracal only:** whole `.car` files; in Markdown, code blocks with no language or `car`, words after it or not (`car file=fib.car`), never prose, `output`, `error` or `cpp` blocks; in C++, the text of string literals, raw ones line by line and plain ones split at `\n`, never the C++ itself.
- **Which files:** `examples/`, `tests/`, `docs/design/`, `docs/learn/`, `docs/architecture/`, `.claude/`, `README.md`. Research, the build log, the roadmap and the mistakes record what was true when written, so they keep the old forms.
- **A line holding `# old form`** is kept as written: a test of the message for the old form, or a doc showing it.

## How a header is found

A line starting with `if`, `elif`, `while` or `for` and a space or bracket, `else:` or `try:`, `except` and a space or colon, or `test "`, so `test.car:2:1` or a keyword misused as a name (`test: f64`, a message test) is none: the first `:` outside brackets and strings, before any `#` comment and not part of `:=`, is the header's. A header over several lines is followed while its brackets are open, or an operator ends its line or starts the next, indented deeper. A line with no such colon is already new, so a second run changes nothing.

## What it leaves to a person

A function type's own `keep` or `mut`, `f: keep List[f64] -> i64` or `step: mut List[f64] -> nothing` (an arrow in the same parameter), is no old form and stays: `keep f: …` would keep `f` itself.

A body on the line of `except` or `test` (the decision puts it below), and a parameter still holding `mut` or `keep` after its colon once one word moved (`xs: keep mut List[f64]`, a message test). Each is listed with its line, never guessed.
