# Roadmap

Caracal: a programming language that reads like Python, is written like maths and runs like C++, for games, simulations, ClowderOS's apps and quick prototyping. Fast and easy.

Each phase ends with a **milestone**: something you can run and see. A phase is done when its milestone works and has tests.

Each step is one short line: what it builds, its branch names and the doc holding its plan. The language itself: [docs/DESIGN.md](docs/DESIGN.md).

**Principles**
- Fast and easy: every feature is weighed against games, ClowderOS apps and prototyping.
- No hidden costs: cost grows with what a program uses.
- Build it ourselves to learn: the front end by hand, LLVM for machine code.
- Measure before optimising.

**Status:** **phase 0, design and research, is current.**

---

## Phase 0: Design and research (current)

Milestone: the core language decided and written down, its research checked, the later phases planned.

- [x] Repo, `.gitattributes` (LF), README, ROADMAP, CLAUDE.md, the design doc: `repo-setup`
- [x] Docs rules and skills from Ocelot (`docs.md`, `compact-docs`, `docs-review`), `new-session` skill: `ocelot-conventions`, `new-session-skill`
- [x] Core decisions in `docs/design/`; the rest wait for their phase (`docs/DESIGN.md`, "Still open")
- [ ] Research: the claims made from memory checked, other languages compared, [plan](docs/research/LANGUAGE_PLAN.md)
  - [x] The 35 claims checked, with sources: [FACT_CHECK.md](docs/research/FACT_CHECK.md), `research-pass`
  - [x] Mojo, Julia, Nim, Swift, Odin and Jai, Zig, Rust and Codon compared: `COMPARE_*.md`
  - [x] The questions they raised decided ([list](docs/research/LANGUAGE_PLAN.md))
- [ ] The phases below re-planned from the research

## Later phases (a first sketch, to be re-planned at the end of phase 0)

- **Tooling:** test framework, hooks, docs checks, visible test runner (copied from Ocelot)
- **Lexer and parser:** `caracal parse file.car` prints the program's tree, with clear error messages
- **Types:** checking and inference
- **First program:** LLVM turns Caracal into a Windows program; `caracal run hello.car`
- **Ownership:** moves, borrows for a call, `mut`, `shared`, arenas
- **Structs, interfaces and errors**
- **Arrays:** whole-array maths fused into one loop; the pendulum runs
- **REPL and notebooks** through LLVM's JIT
- **Hot reloading:** changed functions swap into a running program
- **Standard library** without libc: the Windows API on Windows, system calls on Linux and ClowderOS
- **Plotting**
- **Later and optional:** generics' advanced parts, units of measure, one source for CPU and GPU, a Python bridge, our own back end for fast debug builds, self-hosting
