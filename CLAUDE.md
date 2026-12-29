# Caracal

A programming language that reads like Python, is written like maths notation and runs like C++: for games and simulations, as ClowderOS's native app language, and for quick prototyping with plots. Motto "fast and easy"; files `.car`. What it is: `README.md`.

Same workflow as the user's GameEngine, and now the freshest version of it (local paths: `CLAUDE.local.md`). Read other projects freely, never modify them.

**Status:** phases 0 to 4 done; phase 5, basic plots and animations, is current. Research: `docs/research/LANGUAGE_PLAN.md`.

## Decided big picture (details and dates: `docs/DESIGN.md`)

- Ownership memory (values by default, borrows only for a call, `shared` and arenas as escape hatches), no GC.
- LLVM back end; the first compiler in C++23 (MSYS2 GCC); self-hosting later.
- Standard library on raw system calls (Linux and ClowderOS), the Windows API on Windows; no libc.

## Hard rules

1. **IMPORTANT: design decisions are the user's.** Explain each choice in plain words with examples, give every option's pros and cons and a recommendation, and ask one decision at a time. Recommend the better design, never the easier one for ease. An option worse in every case isn't an option: say in a line why it's left out (the user's rule, Dec 2 2026).
   - **"We have always done it this way" is never a good reason** (the user's, Dec 24 2026).
   - Record each decision in its topic file in `docs/design/` with the date ("the user's choice") the same turn; a standing rule in bold ("**Rule (the user's): …**").
2. **IMPORTANT: research before building anything new:** how other languages and compilers do it (Mojo, Julia, Nim, Swift, Odin, Jai, Zig, Rust, LLVM's docs), with sources, saved in `docs/research/`. Facts from memory are marked *(from memory)* until checked. Explain the plan; build after the user's go. New work goes on `ROADMAP.md` before any code.
   - **Every new feature and every change to the plan goes through the `plan-change` skill** (the user's rule, Dec 12 2026).
3. **Tests first, and each seen to fail:** plant a bug, watch the test catch it, undo it. Keep routine tests to seconds. Never `-DNDEBUG`, `-ffast-math` or `-Ofast`: the tests rely on asserts and exact floating point.
4. **IMPORTANT: two failed tries, then stop and consult the user.** Never a third blind attempt.
5. **No duplication:** search before writing; each tuning value in one named place; the compiler's options in one settings struct, each settable from the command line (the user's rule, Dec 1 2026). Exception: speed, with a comment.
6. **Branches:** one per feature, descriptive commits, merged into `main` with `--no-ff`, pushed, deleted locally and on GitHub (`merge-branch` skill). Finished work merges without asking, roadmap item or not (the user's rule, Dec 4 2026; widened Dec 6). Commits are authored by the user only, never with AI attribution.
   - **IMPORTANT: one roadmap step at a time** (the user's rule, Dec 13 2026): a step or substep done is committed and told in a few lines; the next waits for the user's go.
   - **An older bug or gap waits for phase 7, the bugs** (the user's rule, Dec 22 2026). Fixed now if a later step builds on it, or ordinary programs go silently wrong; unsure: ask.
7. **No personal information in the repo** (emails, home paths, usernames), so it can go public. Git's hooks check every commit (`docs/architecture/personal-check.md`).
8. **Build for scale, not ease** (the user's rule, Dec 1 2026): pick the design whose cost grows with what is used or changed, not with what exists. Each plan says what its cost grows with. Work may start simple, but no shortcut stays in.
9. **Deterministic** (the user's rule, Dec 1 2026): the same source gives the same program and the same messages in the same order. No containers ordered by address; the clock only through one interface.
10. **Layers** (the user's rule, Dec 1 2026): a source folder includes only from lower layers (`docs/LAYOUT.md`, checked by the docs check). Includes from the `src` root with the folder, never `../`.
11. **IMPORTANT: close every program you start, in the same step** (the user's rule, Dec 1 2026): every run has a timeout, and no turn ends with one running. Never touch the user's copies. **Every build and test runs at low priority** (the user's rule, Dec 6 2026), so the user's calls and games keep the CPU: heavy runs through `tools/run.py`, `caracal` with `nice -n 10` (a hook checks).
   - **Never two at once** (the user's, Dec 22 2026: hooks.md).
   - **Run them in the background and keep working** (the user's rule, Dec 19 2026); only `plant.py` and `random_programs.py` stay in front (`docs/architecture/hooks.md`).
12. **Outside code: LLVM only** (the user's rule, Dec 1 2026). Anything else from outside needs the user's go and is added here.
   - Given (`docs/design/building.md`): Unicode's data files, fetched at build time, pinned and checked (Dec 2 2026); Clang, LLVM's own, builds the runtime's bitcode and machine code (Dec 2 2026); LLVM libc's maths headers, fetched alike until ours replace them (Dec 4 2026); in the benchmark only, mimalloc and numpy (Dec 2026).

## Conventions for the compiler's C++

The C++ the compiler is written in, not Caracal itself: Caracal has no braces, and its style lives in `docs/design/syntax.md`.

- Line endings: LF everywhere, enforced by `.gitattributes`.
- Strings: UTF-8 in `std::string`; `.car` source files are UTF-8. A character outside ASCII in C++ is written `\U000000E9`, never `\u00E9`: Claude's `\u` arrives as the raw character, so `e` + accent and `é` look alike.
- **Readable by a human first:** short and concise, plain over clever. Small functions doing one thing, early returns instead of deep nesting, one idea per file. Fast code that has to be clever says why in a comment.
- **Names say what things are,** spelled out (`tokenStart`, not `ts`); LLVM's names keep LLVM's spelling.
- **Comments say why, never what:** one or two lines above a function when its name does not already say it.
- **The one true brace style (1TBS):** every opening brace on the same line, functions and classes too; `} else {` on one line; braces on every branch, even one line. 4 spaces, 120 columns. `.clang-format` holds it; a hook formats each C++ file Claude writes (`docs/architecture/format-check.md`).
- Structs are filled with designated initializers (`.width = 4`), never by position.
- RAII; exceptions only for the compiler's own bugs. Errors in the user's Caracal code are diagnostics, collected and reported (many per run), never thrown out of the lexer, parser or checker.
- Match the code around you.

## Docs

- `docs/INDEX.md`: every doc and what it holds. Start there when you don't know which file to read.
- **Where each fact goes, how docs are written, budgets:** `.claude/rules/docs.md` (loads when editing any `.md`).
- `docs/DESIGN.md` and its topic files are the truth for the language as decided; `ROADMAP.md` for unbuilt work (a step split into substeps lists them under it, indented; each step's commit ticks or rewrites its line); finished steps in `docs/roadmap/`.
- **Never lose meaning:** over budget, move facts to their home or split the file; never trim meaning away (`compact-docs` skill).
- End of a phase: `docs-review` skill.
- **A mistake that got past the step goes in `docs/MISTAKES.md`** (committed, merged, told the user, found by them, or a whole redo), or raises its count; one Claude's own checks caught in the step isn't. At 3, propose a rule, skill or hook (the user's rule, Dec 3 2026; narrowed Dec 18). What something automatic stops: `docs/MISTAKES_FIXED.md`.
- **A question for the user, a fix at 3 above all, opens the reply, headed "Decision needed:", never inside a report or "Left for later"** (the user's rule, Dec 12 2026).
- End each session with "where we stopped, what's next"; "new session" or a session's end: `new-session` skill.
- **A rule, not a memory:** before saving a memory, ask whether it could be a rule instead (CLAUDE.md, a rule in `.claude/rules/`, a skill, or a hook if a script can check it). If so, write it there. Memory keeps only dated reminders and private facts that can't go in the public repo.
