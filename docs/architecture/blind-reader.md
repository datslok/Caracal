# The blind reader's script

Covers: `tools/blind_reader.py`, `tools/test_blind_reader.py`

A fresh agent predicts from a design rule alone what small programs do; then they run, and each difference is a bug, a silent rule or a misreading ([why, and its trial](../research/BLIND_READER.md)). The steps are the `blind-reader` skill's; this script does what a hand would get wrong: cutting the rules, and keeping the predictions as they were made.

Both run from the repo root, after `python -I tools/run.py --name "Blind reader" --`.

## The packet

`python -I tools/blind_reader.py packet <topic> [<topic> ...] --rule "words of the rule"` writes `build/blind-reader/<first topic>/packet/`: the design topics named, those they still link to once cut, every lesson, and `brief.md`, the skill's brief with the rule and the folder filled in. The words must be found in the rules as cut, or it stops.

- **What is cut:** what a line's own start calls "as built", "told to the user" or "not reviewed": a heading with its section, a bullet with what is under it, and a line ending in a colon with the bullets and code after it, though they stand no deeper. In the middle of a decided line, "As built" and what follows go.
- **What stays:** a bullet whose start names "the user's" choice, rule or go, also inside such a section.
- **`LOOK` lines need a person's eye:** a line cut that names both, and one kept that mentions such a note further in. What went wrong is mended in the packet's own files.
- **A new packet deletes the older reading** of that topic, predictions too.

## The run

`python -I tools/blind_reader.py run <topic> <agent id> [--build debug|release]` takes the report from the reader's own session log, so nobody copies it, and keeps it in `predictions.txt` before anything runs. A report that differs from the one kept is refused, and so is a case not in the brief's form: left out quietly, it would look like one that agreed.

It builds `caracal.exe`, runs each case with a timeout, a cache of its own and its windows hidden, closed after 30 frames, and prints, in `result.txt` too:

- **Those that disagree,** whole: another output, a warning beside the right one, an error where output was predicted, or a crash.
- **Those where the rule doesn't say,** with what Caracal does.
- **Errors where one was predicted,** a line each, as only a reader can tell whether it is the one meant.
- **Only a count** of those that printed what was predicted.

Its cost grows with the rule's links and the cases, not with the compiler.

- **It rests on where Claude Code keeps its logs,** `~/.claude/projects/<project>/<session>/subagents/agent-<id>.jsonl`, seen Dec 27 2026. If that moves, `report_of` says no report was found.
