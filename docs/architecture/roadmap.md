# The roadmap script

Covers: `tools/roadmap.py`, `tools/test_roadmap.py`

Moves finished steps out of `ROADMAP.md`, so it holds only what is ahead, and writes its "Now" section ([research](../research/ROADMAP_SHAPE.md)). Its cost grows with the work left and one file of the current phase, not with the whole history.

`python -I tools/roadmap.py`, from the repo root. A second run changes nothing. A merge into `main` is refused until it has been run ([hooks.md](hooks.md)).

## Moving

- **What moves:** each ticked step with its parts, a ticked part of an open step too. The open step stays.
- **Where to:** the end of its phase's last part, `docs/roadmap/phase-<N>-part-<M>.md`. The first is part 1 even while it is the only one, so no file is ever renamed. Phases 0 to 3, finished before this, keep `phase-<N>.md`. What a file holds is never changed.
- **A new part** starts where the step and its path would take the file past 30 KB (`LOG_PART_KILOBYTES`).
- **Its path** stands above it in bold, the open steps it belongs to, `**Lists > Slices**`; steps after it with the same path go on below, without a second heading. A step belonging to none stands under its phase.
- **Word for word,** but for two things: the indentation of the steps left behind goes, and links are written from the new folder. Code that looks like a link, `` `sum[T](a: T)` ``, stays.

## Nothing is lost

- **The lines are counted before anything is written:** each must be in the roadmap or among the moved, once, its words unchanged. Otherwise the script says which and stops.
- **The finished files are written first,** so a run cut short leaves a step in both places, never in neither.
- **Refused, with the line:** a ticked step with an open part, one outside every phase, a roadmap with no "Now" heading.

## Now

The phase, its milestone, the path of the first open step, that step, and the one after it. All are copied from the roadmap; nothing is summed up or chosen. What was finished last isn't there, as the order of the lines can't tell; git's log does.
