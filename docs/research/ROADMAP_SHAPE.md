# The shape of a roadmap

Research for refactoring `ROADMAP.md`, asked for by the user as finished steps had buried the open ones. Checked Dec 21 2026 on the linked pages, read by agents that quoted them, unless marked otherwise.

## Measured here

| `ROADMAP.md`, Dec 21 2026 | |
|---|---|
| Lines, size | 959, 98 KB |
| Steps and substeps done, open | 756, 104 |
| Without the finished lines | 203 lines, 14 KB |
| The step "Lists, windows and `last`" | 480 finished lines around 23 open ones |
| The next step to build | Line 797; the first open substep, a "decide when built", on line 697 |

- **The finished lines hold facts of their own:** 77 of the 423 branches they name, mostly `decide-…` ones, aren't in the build log.

## Language projects

| Who | The plan | Finished work |
|---|---|---|
| [Gleam](https://gleam.run/roadmap/) | "In Progress", then "Planned Features and Explorations", a line each | Leaves the plan: a "Version History" below it, by release |
| [Mojo](https://mojolang.org/docs/roadmap) | Phases, "directional guidance (not an engineering plan)", with a "Jump to current phase" link | Stays in place, ticked; "the status might be out of date" |
| [Zig](https://ziglang.org/devlog/2026/) | GitHub issues; a [milestone](https://github.com/ziglang/zig/milestone/30) lists what must be fixed before a release | The devlog, "a curated list of recent changes", newest first |
| [Rust](https://rust-lang.github.io/rfcs/3614-project-goals.html) | Goals with an owner each; the yearly roadmap "didn't have an effective mechanism for tracking progress" | Updates on each goal, and a retrospective |
| [Carbon](https://github.com/carbon-language/carbon-lang/blob/trunk/docs/project/roadmap.md) | One year's objectives, and ideas for later years | Not said |

- These are plans for a public to read, far coarser than ours. None of the five pages lists small steps as ours does.

## Projects built with AI agents

An agent starts each session knowing nothing, so the repo has to say where the work stands.

| Who | Open work | Finished work | The next session reads |
|---|---|---|---|
| [Anthropic](https://www.anthropic.com/engineering/effective-harnesses-for-long-running-agents) | A list of features, each passing or not | Git's log, and a progress file | "the git logs and progress files" |
| [OpenAI](https://openai.com/index/harness-engineering/) | A plan file per large job, in `docs/exec-plans/active/` | The file moves to `docs/exec-plans/completed/` | Not said |
| [Codex's plans](https://developers.openai.com/cookbook/articles/codex_exec_plans) | One file per job, its progress ticked inside it | Stays in that file, with a retrospective | That file alone |
| [Backlog.md](https://github.com/MrLesk/Backlog.md) | A Markdown file per task | Moved to `backlog/completed/` at a clean-up, not when ticked | The task's file |
| [Beads](https://github.com/steveyegge/beads) | A database, instead of "messy markdown plans" | Old closed tasks summarised "to save context window" | What `bd prime` prints |

- **Known gaps have a home of their own:** OpenAI keeps a `tech-debt-tracker.md` beside the plans.
- **A list an agent can't quietly rewrite:** Anthropic keeps its list as JSON, as "the model is less likely to inappropriately change or overwrite JSON files", and lets agents change only one field of it.

## Plain text task lists

- **[Org mode](https://orgmode.org/manual/Archiving.html)** moves finished parts to an archive file, "to keep your working files compact". Each [keeps its context](https://orgmode.org/manual/Moving-subtrees.html): the file it came from, its path in the outline and the time.
- **[todo.txt](https://github.com/todotxt/todo.txt-cli/blob/master/USAGE.md)** has an `archive` command that "moves all done tasks from todo.txt to done.txt".
- **[Now, next, later](https://www.prodpad.com/blog/invented-now-next-later-roadmap/)** is a roadmap in three columns, made so that someone could "understand in about ten seconds". It doesn't say where finished work goes.

## What it says for Caracal

- **Finished work leaves the plan** in Gleam, OpenAI's plans, Backlog.md, Org mode and todo.txt. Mojo and Codex's plans keep it in place; Mojo's list is short, and a Codex plan covers one job.
- **A moved line needs its path,** as Org mode's: "windows given back" means little without "Lists > Slices" above it.
- **A command moves the lines,** as in Org mode, todo.txt and Backlog.md, so no line is retyped and none is lost.
- **"Where we are" goes stale if written by hand,** as Mojo warns of its own page. Worked out from the open steps, it can't.
- **A file per big step** suits jobs that end soon. Ours don't: Lists alone would still be a file of about 500 lines, nearly all finished.
- **Not for us:** a database or JSON, as the user reads the roadmap in the editor; GitHub's issues, as the hooks and the docs check read files in the repo.

## Decided

- **The user's choice, Dec 21 2026:** `ROADMAP.md` holds only what is open, with "Now" at the top; finished steps move to a file per phase, `docs/roadmap/phase-<N>.md`, in parts when full.
- **Over a file per big step,** which keeps a step's finished and open parts together, but takes a second file to see what is next, and grows with what is finished.
- **The user's choice, Dec 21 2026, later that day:** every later phase's files start at part 1, `phase-5-part-1.md`, even if it never needs a second; phases 0 to 3 keep `phase-<N>.md`. The order shows at a glance, and no file is renamed or link broken later.
- **Over renaming a file when its phase splits,** which keeps the plain name for a short phase, but has the script fix every link to it.

Not read: Rust's older roadmap RFC 1728 (the page failed twice), and Backlog.md's `MANIFESTO.md`.
