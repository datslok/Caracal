# The plan: every heavy run in a progress window

The user's wish, Dec 22 2026: to see how far along anything heavy is, as in GameEngine. Shown to the user that day, who gave the go for the first step, before the plain name error. **Built so far:** the starter and its window, with builds, `tests.exe`, the tools below and the suite in it ([how it works](../architecture/progress-window.md)), and the limit on compilers.

## How GameEngine does it

Read on Dec 22 2026: its `docs/architecture/progress-window.md` and `tools/run.py`, about 400 lines of Python using only the standard library.

- **A starter,** `python -I tools/run.py --name "Build" -- <command>`, runs the command at low priority, prints what it prints, keeps a log and exits with its code.
- **One window for every job,** a bar each with the time left. It opens after 3 seconds, never takes the keyboard, and closing it stops nothing.
- **Steps weigh what they took last time,** so a long file moves the bar more than a short one.
- **Ninja tells its own progress** through `NINJA_STATUS`; other programs print lines starting with `##progress `.
- **A hook** refuses builds, tests and background commands started without it.

## What Caracal has

Before this, only the whole suite opened a window (`tools/visible_tests.ps1`), with a bar for the build and one for the tests ([testing](../architecture/testing.md)). A build, planted bugs or random programs started alone show the user nothing.

## The plan

- **First step:** the starter and its window, with builds showing in it, and the limit on compilers at once ([build](../architecture/build.md), "How many compilers at once").
- **Then every heavy run:** `tests.exe`, `tools/plant.py`, `tools/random_programs.py`, `tools/update_messages.py`.
- **The suite moves into it,** so there is one kind of window. It replaces the build's bar of Dec 17 2026, which counts every step as equally long.
- **A hook** refuses a heavy run outside the window. The hooks already see the command behind the starter, so one heavy run at a time holds through it.

**Left out:** a window for builds alone, as the other heavy runs would stay unseen.

**What it costs:** one Python start for each slow command, and a status file written each second while it runs; nothing for quick commands, nothing in the compiler.

## Each computer's limit on compilers

**A number set by hand** (the user's choice, Dec 22 2026): 4 on the laptop, since Dec 23 8, and 4 beside a big game ([build](../architecture/build.md)); they change it at home, or to run more programs beside a build. Left out: working it out from the computer's memory, as most of what is in use has nothing to do with the compilers (the user's point).
