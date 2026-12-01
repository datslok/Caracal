# Caracal

A programming language that reads like Python, is written like maths notation and runs like C++: for games and simulations, as ClowderOS's native app language, and for quick prototyping with plots. Motto "fast and easy"; files `.car`. What it is: `README.md`. Same workflow as the user's GameEngine; Ocelot has the freshest setup to copy (local paths: `CLAUDE.local.md`). Read other projects freely, never modify them.

**Status (Dec 1 2026):** phase 0, design and research. No code yet. The decided language: `docs/DESIGN.md`. Work order: `ROADMAP.md`. Research: `docs/research/LANGUAGE_PLAN.md`.

## Decided big picture (details and dates: `docs/DESIGN.md`)

- Ownership memory (values by default, borrows only for a call, `shared` and arenas as escape hatches), no GC.
- LLVM back end; the first compiler in C++23 (MSYS2 GCC); self-hosting later.
- Standard library on raw system calls (Linux and ClowderOS), the Windows API on Windows; no libc.

## Hard rules

1. **IMPORTANT: design decisions are the user's.** Explain each choice in plain words with examples, give every option's pros and cons and a recommendation, and ask one decision at a time. Recommend the better design, never the easier one for ease. Record each decision in `docs/DESIGN.md` with the date ("the user's choice") the same turn; a standing rule in bold ("**Rule (the user's): …**").
2. **IMPORTANT: research before building anything new:** how other languages and compilers do it (Mojo, Julia, Nim, Swift, Odin, Jai, Zig, Rust, LLVM's docs), with sources, saved in `docs/research/`. Facts from memory are marked *(from memory)* until checked. Explain the plan; build after the user's go. New work goes on `ROADMAP.md` before any code.
3. **Tests first, and each seen to fail:** plant a bug, watch the test catch it, undo it. Keep routine tests to seconds.
4. **IMPORTANT: two failed tries, then stop and consult the user.** Never a third blind attempt.
5. **No duplication:** search before writing; each tuning value in one named place. Exception: speed, with a comment.
6. **Branches:** one per feature, descriptive commits, merge into `main` with `--no-ff`, push, delete the branch locally and on GitHub. Commits are authored by the user only, never with AI attribution.
7. **No personal information in the repo** (emails, home paths, usernames), so it can go public.

## Conventions

- Line endings: LF everywhere, enforced by `.gitattributes`.
- Code style when code starts: Ocelot's (C++23, 1TBS, camelCase functions, PascalCase types, comments say why).

## Docs

- `docs/DESIGN.md` is the truth for the language as decided; `ROADMAP.md` for unbuilt work; `docs/INDEX.md` lists every doc.
- Human docs in README style (short paragraphs, bullets with bold lead-ins, tables) and the user's voice (MathBook's style guide, "Voice"; its path is in `CLAUDE.local.md`). Only this file stays dense.
- One README, at the root.
- End each session with "where we stopped, what's next"; at session end commit and push everything.
- **A rule, not a memory:** a standing rule goes here or in a hook, not in Claude's memory.
