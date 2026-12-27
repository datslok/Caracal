# The progress window

Covers: `tools/run.py`, `tools/test_run.py`, `tools/progress_lines.py`, `tools/test_progress_lines.py`, `tools/run_names.py`, `tools/test_run_names.py`

One window shows every slow command Claude runs through the starter, a progress bar a job, so the user never has to ask how far along it is (the user's wish, Dec 22 2026; [the plan](../research/PROGRESS_WINDOW.md)). Ported from GameEngine's. Builds, `tests.exe`, planted bugs, random programs and the messages' update tell it how far they are; the whole suite is a row for each of its parts ([testing](testing.md)).

```
python -I tools/run.py -- ninja -C build/release
```

The starter prints what the command prints, keeps it in `build/runs/<name>-<process>.log`, and exits with its code (127 when it can't be started).

- **The command stands after `--`,** which the hooks look for too ([hooks](hooks.md)); without it nothing runs.
- **Below normal priority,** which the command's processes inherit, so a call or a game keeps the CPU: no `nice` needed.
- **It ends with its starter:** the command runs in a Windows job object, so a killed starter leaves no compilers behind (rule 11). GameEngine's doesn't have this.
- **Its row's name** comes from the command (`row_name`, `tools/run_names.py`, which the hooks use too): a builder's is "Build", `tests.exe`'s "Tests", a heavy script's its own ("Planted bugs"), any other the program's. `--name` wins. The bar goes by that name's last run, so a run named anew each time starts knowing nothing.
- **A build with `--quiet` is refused:** Ninja then tells no count, so its bar would stand near full for minutes.
- **`--no-window`** keeps only the log and the status.

## Telling progress

A command tells its progress by lines on its output, which the starter takes out: `##progress ` and a JSON object. Flush each line.

| Object | Says |
|---|---|
| `{"steps": ["a", "b"]}` | The steps to come, by name |
| `{"start": "a"}` | A step starts; the one before it ended |
| `{"start": "a", "lane": 2}` | The same, among steps side by side: it ended the one before it in its lane |
| `{"end": 2}` | A lane has no more steps |
| `{"done": 3, "total": 12, "step": "lexer.cpp"}` | A count alone |
| `{"done": 3, "total": 12, "percent": " 40%"}` | A count whose share is weighed already |
| `{"note": "2 failed"}` | A few words the row shows |

Text after the object names the step, its folders left out.

**Who tells what:** the starter sets `PROGRESS_LINES` for all that its command starts; without it nothing is told, so a run by hand prints no such lines.

- **`tests.exe`** tells its count, and its share weighed by its own times (`progressMessage`, `tests/progress.h`), so those are kept once. The window has its bar then, not the console.
- **A Python tool** calls `progress_lines.tell(done=3, total=12, step=…, note=…)`.
- **`plant.py`** counts its plants, and the build after them as one more. No time left shows before the first is done: the check with no bug in is often quick and would promise too much.
- **`random_programs.py`** counts its programs, then, as a part of its own, the failures it cuts down.
- **`run_checks.py`** names its scripts, each in a lane of its own, so each weighs what it took last time.
- **A run inside another tells nothing:** a tool that reads its command's output itself starts it without the variables (`without_starter`), and a `tests.exe` a test starts has `--no-bar`.

**Ninja tells by itself:** the starter sets `NINJA_STATUS`, which Ninja puts before each step it names, also when CMake started it. Its `%P` is the share of the time it predicts from its last builds; the first build counts steps.

A command that tells nothing is one step, as long as last time; the first time its row shows only the time passed.

## The bar

- **Weighted by last run's times** (`Progress`, kept in `<name>.times.json`): steps differ in length, so each counts by how long it took; a new one by the mean of the others.
- **The share** p is the finished steps' expected time, plus each running step's time so far (never more than its own part), over the whole. It stays below 100% until the job ends.
- **Parts:** a command in parts (CMake run again, then a build) starts the bar over at each; the time left uses that part's own time.
- **Time left:** elapsed (1 - p) / p, right when this run is slower or faster than the last by one factor. Side by side it is at least what the longest running step still needs, as the others run out of work before it. Below 3% it is left out; past the end it says "longer than last time".

## Two programs

- **The starter** writes `<name>-<process>.status.json` at each message, ten times a second at most, and every second; **the window** (`run.py --window`) reads these ten times a second. Closing the window stops no job.
- **A killed job** stops writing: after 5 s its row says STOPPED.
- **It opens after 3 s,** so a one-file rebuild shows none.
- **One window:** it holds a lock on `window.lock`, which Windows lets go of however it ends.
- **It must not take the keyboard:** opened with `SW_SHOWNOACTIVATE` in a console of its own. In GameEngine, started through `conhost.exe` by name, it took the keyboard or closed at once.
- **It closes** 5 s after the last job, 30 s after one that failed or was killed. Logs and statuses go after a day.

## Cost

One Python start a slow command, and a small file written each second while it runs; nothing for quick commands, nothing in the compiler.
