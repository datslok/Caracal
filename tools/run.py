"""Runs a slow command with its progress shown in a window, one window for every such command, a bar each.

Run from the repo root: python -I tools/run.py [--name "Build"] -- <command> [argument ...]
Prints what the command prints, keeps it in build/runs/, and exits with its code. How it works, and the lines a command
prints to tell its progress: docs/architecture/progress-window.md. Tested by tools/test_run.py. Ported from GameEngine's.
"""

import argparse
import ctypes
import json
import msvcrt
import os
import re
import subprocess
import sys
import threading
import time
from ctypes import wintypes
from pathlib import Path

# python -I leaves the script's folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from progress_lines import MESSAGE_MARK, STARTERS_VARIABLES  # noqa: E402
from run_names import hides_count, row_name  # noqa: E402

RUNS_FOLDER = Path(__file__).resolve().parent.parent / "build" / "runs"

# The folders of a path.
FOLDERS = re.compile(r"\S*[/\\]")

# The starter writes its status at least this often; a status older than STOPPED_SECONDS belongs to a killed one.
BEAT_SECONDS = 1.0
STOPPED_SECONDS = 5.0

# A job over sooner opens no window.
OPENS_AFTER_SECONDS = 3.0

# How long the window stays after the last job ended: longer when one failed, to be read.
CLOSES_AFTER_SECONDS = 5.0
CLOSES_AFTER_FAILURE_SECONDS = 30.0

# A job ended this shortly before the window was up still shows.
OPENING_SECONDS = 2.0

REDRAW_SECONDS = 0.1
BAR_WIDTH = 30
NAME_WIDTH = 18
WINDOW_COLUMNS = 120
WINDOW_LINES = 12

# Below this share the time left is a guess from too little.
LEAST_SHARE_FOR_TIME = 0.03

# A run not over never shows as full.
MOST_SHARE = 0.99

# Logs and statuses older than this are removed.
KEPT_SECONDS = 86400

# The exit code for a command that could not be started, as a shell's.
NOT_STARTED = 127


# The message in a line of output, or None for ordinary output. Text after the object is the step.
def message_in(line):
    if not line.startswith(MESSAGE_MARK):
        return None
    try:
        message, end = json.JSONDecoder().raw_decode(line, len(MESSAGE_MARK))
    except ValueError:
        return None
    if not isinstance(message, dict):
        return None
    after = FOLDERS.sub("", line[end:]).strip()
    return {**message, "step": after} if after else message


# A job's progress from its messages. Steps differ in length, so each counts by its time last run (`last`, as `times`
# gave it); one not seen before by the mean of those that were. fields is what the window is told.
# Steps may run side by side, each in a lane of its own; a command that names none has one, 0.
class Progress:
    def __init__(self, last, now):
        self.last = last
        self.started = now
        self.last_count = now
        self.measured = {}
        self.steps = []
        self.running = {}
        whole = last.get("total", 0.0)
        self.fields = {"steps_done": 0, "steps_total": 0, "note": "", "expected_done": 0.0, "expected_total": whole,
                       "running": [], "lanes": 1, "paced_from": now}
        self.run_step("", whole, now)

    # A step begins in its lane, in place of the one before it.
    def run_step(self, step, expected, now, lane=0):
        self.running[lane] = {"step": step, "expected": expected, "started": now}
        self.tell_running()

    def tell_running(self):
        self.fields["running"] = list(self.running.values())
        self.fields["lanes"] = max(self.fields["lanes"], len(self.running))

    def expected(self, step):
        known = self.last.get("steps", {})
        if step in known:
            return known[step]
        listed = [known[other] for other in self.steps if other in known]
        return sum(listed) / len(listed) if listed else 1.0

    def message(self, message, now):
        if "steps" in message:
            self.list_steps(message["steps"], now)
        if "start" in message:
            lane = message.get("lane", 0)
            self.finish_lane(lane, now)
            self.run_step(message["start"], self.expected(message["start"]), now, lane)
        if "end" in message:
            self.finish_lane(message["end"], now)
        if "total" in message:
            self.count(message, now)
        if "note" in message:
            self.fields["note"] = message["note"]

    # The steps to come, by name.
    def list_steps(self, steps, now):
        self.steps = steps
        self.fields.update(steps_done=0, steps_total=len(steps), expected_done=0.0, paced_from=now,
                           expected_total=sum(self.expected(step) for step in steps))
        self.running.clear()
        self.tell_running()

    # A count alone, or with the share a command weighed itself.
    def count(self, message, now):
        done, total = message.get("done", 0), message["total"]
        if done < self.fields["steps_done"]:  # a new part: it began when the one before ended
            self.fields["paced_from"] = self.last_count
        self.last_count = now
        percent = message.get("percent", "").strip(" %")
        weight = (int(percent), 100) if percent.isdigit() else (done, total)
        self.fields.update(steps_done=done, steps_total=total, expected_done=weight[0], expected_total=weight[1])
        self.run_step(message.get("step", ""), 0.0, now)

    # Ends every step running.
    def finish(self, now):
        for lane in list(self.running):
            self.finish_lane(lane, now)

    # Ends the step running in a lane, if one of the steps listed is.
    def finish_lane(self, lane, now):
        if not self.steps or lane not in self.running:
            return
        step = self.running.pop(lane)
        self.measured[step["step"]] = now - step["started"]
        self.fields["steps_done"] += 1
        self.fields["expected_done"] += step["expected"]
        self.tell_running()

    # What the next run needs: the steps' times, and the whole's when it ran to its end.
    def times(self, code, now):
        total = now - self.started if code == 0 else self.last.get("total", 0.0)
        return {"total": total, "steps": {**self.last.get("steps", {}), **self.measured}}


# The share of a job's expected time that is done: its finished steps, and the running ones' parts by the clock, never
# more than a step's own. None when nothing is known.
def share(job, now):
    if not job["expected_total"]:
        return None
    running = sum(min(max(now - step["started"], 0.0), step["expected"]) for step in job["running"])
    return min((job["expected_done"] + running) / job["expected_total"], MOST_SHARE)


def clock(seconds):
    return f"{int(seconds) // 60}:{int(seconds) % 60:02}"


# The time left if the rest goes at the pace so far: elapsed (1 - p) / p, from the start of the command's part. Side by
# side, the end also waits for the longest step running, when the others have run out of work.
def time_left(job, now):
    done = share(job, now)
    if done is None or done < LEAST_SHARE_FOR_TIME:
        return ""
    longest = 0.0
    if job["lanes"] > 1:
        longest = max((step["started"] + step["expected"] - now for step in job["running"]), default=0.0)
    if done >= MOST_SHARE and longest <= 0.0:
        return "longer than last time"
    return clock(max((now - job["paced_from"]) * (1.0 - done) / done, longest)) + " left"


# When a job ended, its last beat for one killed; None while it runs.
def end_time(job, now):
    if job["ended"] is not None:
        return job["ended"]
    return job["beat"] if now - job["beat"] > STOPPED_SECONDS else None


# What a job's row says after its name, in parts, an empty one left out.
def row_parts(job, now):
    ended = end_time(job, now)
    took = clock((ended if ended is not None else now) - job["started"])
    if ended is not None and job["ended"] is None:
        return [f"STOPPED after {took}", job["note"], f"log: {job['log']}"]
    if ended is not None and job["code"] == 0:
        return [f"done in {took}", job["note"]]
    if ended is not None:
        return [f"FAILED in {took}, exit code {job['code']}", job["note"], f"log: {job['log']}"]
    steps = ", ".join(step["step"] for step in job["running"] if step["step"])
    done = share(job, now)
    if done is None:
        return [f"running {took}", job["note"], steps]
    filled = int(done * BAR_WIDTH)
    bar = f"[{'#' * filled}{'-' * (BAR_WIDTH - filled)}] {int(done * 100):3}%"
    count = f"{job['steps_done']}/{job['steps_total']}" if job["steps_total"] else ""
    return [bar, count, time_left(job, now), job["note"], steps]


# A job as a line of text, short enough not to wrap.
def row(job, now, width):
    return f" {job['name']:<{NAME_WIDTH}} {'  '.join(part for part in row_parts(job, now) if part)}"[:width - 1]


# The jobs a window opened then shows: those running, or ended since; in the order they started.
def showing(jobs, opened):
    recent = [job for job in jobs if (job["ended"] or job["beat"]) >= opened - OPENING_SECONDS]
    return sorted(recent, key=lambda job: job["started"])


# Whether the window may close: nothing runs, and what ended has been there long enough to read.
def is_over(jobs, now, opened):
    closes = opened + CLOSES_AFTER_SECONDS
    for job in jobs:
        ended = end_time(job, now)
        if ended is None:
            return False
        stays = CLOSES_AFTER_SECONDS if job["code"] == 0 else CLOSES_AFTER_FAILURE_SECONDS
        closes = max(closes, ended + stays)
    return now > closes


# Writes a file whole or not at all, so a reader never sees half; the window reading it may hold it for a moment.
def write_whole(path, text):
    partial = path.with_suffix(".partial")
    partial.write_text(text, encoding="utf-8")
    for _ in range(50):
        try:
            os.replace(partial, path)
            return
        except PermissionError:
            time.sleep(0.01)


def read_json(path):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None


# The open lock file when no other window has it, else None. Windows lets go of it when its process ends, however.
def take_window_lock(folder):
    file = open(folder / "window.lock", "a+")
    try:
        file.seek(0)
        msvcrt.locking(file.fileno(), msvcrt.LK_NBLCK, 1)
        return file
    except OSError:
        file.close()
        return None


# Opens the window unless one is open. It is a program of its own, so closing it stops no job. It must not take the
# keyboard from what the user is typing in: SW_SHOWNOACTIVATE, and never through conhost.exe by name, which does.
def open_window(folder):
    lock = take_window_lock(folder)
    if lock is None:
        return
    lock.close()
    look = subprocess.STARTUPINFO()
    look.dwFlags = subprocess.STARTF_USESHOWWINDOW
    look.wShowWindow = 4
    subprocess.Popen([sys.executable, "-I", str(Path(__file__).resolve()), "--window", "--folder", str(folder)],
                     startupinfo=look, creationflags=subprocess.CREATE_NEW_CONSOLE, stdin=subprocess.DEVNULL,
                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


# The window: draws the jobs' statuses until they are over.
def run_window(folder):
    lock = take_window_lock(folder)
    if lock is None:
        return
    kernel = ctypes.windll.kernel32
    kernel.SetConsoleTitleW("Caracal: background work")
    os.system(f"mode con: cols={WINDOW_COLUMNS} lines={WINDOW_LINES}")
    screen = open("CONOUT$", "w", encoding="utf-8")
    keys = open("CONIN$", "r")
    # Escape codes understood (processed, wrap, virtual terminal); a click no longer selects text, which would freeze it.
    kernel.SetConsoleMode(msvcrt.get_osfhandle(screen.fileno()), 0x1 | 0x2 | 0x4)
    kernel.SetConsoleMode(msvcrt.get_osfhandle(keys.fileno()), 0x80)
    screen.write("\x1b[?25l")  # no cursor
    opened = time.time()
    known = {}
    while True:
        now = time.time()
        for file in folder.glob("*.status.json"):
            known[file.name] = read_json(file) or known.get(file.name)
        jobs = showing([job for job in known.values() if job], opened)
        if is_over(jobs, now, opened):
            return
        size = os.get_terminal_size(screen.fileno())
        rows = [row(job, now, size.columns) for job in jobs[-(size.lines - 2):]]
        screen.write("\x1b[H\x1b[K\n" + "".join(line + "\x1b[K\n" for line in rows) + "\x1b[J")
        screen.flush()
        time.sleep(REDRAW_SECONDS)


# Removes what runs of earlier days left; the times stay.
def remove_old_runs(folder):
    for file in [*folder.glob("*.status.json"), *folder.glob("*.log")]:
        try:
            if time.time() - file.stat().st_mtime > KEPT_SECONDS:
                file.unlink()
        except OSError:
            pass


# Windows' JOBOBJECT_EXTENDED_LIMIT_INFORMATION, its first part, JOBOBJECT_BASIC_LIMIT_INFORMATION, written in it.
class JobLimits(ctypes.Structure):
    _fields_ = [("process_time", wintypes.LARGE_INTEGER), ("job_time", wintypes.LARGE_INTEGER),
                ("flags", wintypes.DWORD), ("least_memory", ctypes.c_size_t), ("most_memory", ctypes.c_size_t),
                ("most_processes", wintypes.DWORD), ("affinity", ctypes.c_size_t), ("priority", wintypes.DWORD),
                ("scheduling", wintypes.DWORD), ("counters", ctypes.c_ulonglong * 6),
                ("memory_limits", ctypes.c_size_t * 4)]


# A Windows job object: what runs in it ends when this process does, however that ends, as Windows then closes its last
# handle. Without it a killed starter would leave its compilers running, unseen.
class EndsWithUs:
    KILL_ON_CLOSE = 0x2000
    EXTENDED_LIMITS = 9

    def __init__(self):
        self.kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        self.kernel.CreateJobObjectW.restype = wintypes.HANDLE
        self.job = wintypes.HANDLE(self.kernel.CreateJobObjectW(None, None))
        limits = JobLimits(flags=self.KILL_ON_CLOSE)
        size = ctypes.sizeof(limits)
        self.check(self.kernel.SetInformationJobObject(self.job, self.EXTENDED_LIMITS, ctypes.byref(limits), size))

    # What the process starts from now on is in it too.
    def add(self, process):
        self.check(self.kernel.AssignProcessToJobObject(self.job, wintypes.HANDLE(int(process._handle))))

    def check(self, worked):
        if not worked:
            raise ctypes.WinError(ctypes.get_last_error())


# Runs the command, each of its lines given to on_line, and gives back its exit code. Its processes inherit the priority
# (Windows passes below normal on), so it may use every core while the user is in a call or a game.
def run_command(command, on_line):
    if "/" in command[0]:  # Windows finds no program by a relative path with forward slashes
        command = [os.path.abspath(command[0]), *command[1:]]
    together = EndsWithUs()
    try:
        running = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                   encoding="utf-8", errors="replace", env={**os.environ, **STARTERS_VARIABLES},
                                   creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS)
    except OSError as error:
        on_line(f"{command[0]} could not be started: {error}\n")
        return NOT_STARTED
    with running:
        together.add(running)
        for line in running.stdout:
            on_line(line)
    return running.returncode


# Runs the command as a job the window shows; returns its exit code.
def run_job(command, name, folder, with_window):
    folder.mkdir(parents=True, exist_ok=True)
    remove_old_runs(folder)
    plain_name = re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-") or "job"
    times_file = folder / f"{plain_name}.times.json"
    status_file = folder / f"{plain_name}-{os.getpid()}.status.json"
    log_file = folder / f"{plain_name}-{os.getpid()}.log"
    started = time.time()
    progress = Progress(read_json(times_file) or {}, started)
    job = {"name": name, "started": started, "ended": None, "code": None, "log": log_file.as_posix()}
    guard = threading.Lock()
    over = threading.Event()
    told = 0.0

    def tell():
        nonlocal told
        with guard:
            told = time.time()
            write_whole(status_file, json.dumps({**job, **progress.fields, "beat": time.time()}))

    def beat():
        while not over.wait(BEAT_SECONDS):
            tell()

    tell()
    opening = threading.Timer(OPENS_AFTER_SECONDS, open_window, [folder])
    opening.daemon = True
    if with_window:
        opening.start()
    beating = threading.Thread(target=beat, daemon=True)
    beating.start()
    with open(log_file, "w", encoding="utf-8", newline="\n") as log:

        def on_line(line):
            message = message_in(line)
            if message is not None:
                with guard:
                    progress.message(message, time.time())
                if time.time() - told >= REDRAW_SECONDS:  # the window reads no faster; the next beat tells the rest
                    tell()
                return
            log.write(line)
            log.flush()
            sys.stdout.write(line)
            sys.stdout.flush()

        code = run_command(command, on_line)
    opening.cancel()
    over.set()
    beating.join()
    ended = time.time()
    if code == 0:
        progress.finish(ended)
    job.update(ended=ended, code=code)
    tell()
    write_whole(times_file, json.dumps(progress.times(code, ended)))
    return code


# The starter's own words, and the command after the first "--", which the hooks look for too.
def split_command(words):
    if "--" not in words:
        return words, []
    dashes = words.index("--")
    return words[:dashes], words[dashes + 1:]


def main():
    parser = argparse.ArgumentParser(description="Runs a slow command with its progress in a window.",
                                     usage="run.py [--name NAME] [--no-window] -- command [argument ...]")
    parser.add_argument("--name", help="what the window calls it (run_names.py's name by default)")
    parser.add_argument("--folder", type=Path, default=RUNS_FOLDER, help=argparse.SUPPRESS)
    parser.add_argument("--no-window", action="store_true", help="only the log and the status")
    parser.add_argument("--window", action="store_true", help=argparse.SUPPRESS)
    own_words, command = split_command(sys.argv[1:])
    arguments = parser.parse_args(own_words)
    if arguments.window:
        run_window(arguments.folder)
        return 0
    if not command:
        parser.error("no command given after --")
    if hides_count(command):
        parser.error("--quiet hides the build's count, so the window can't show how far it is: leave it out")
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    return run_job(command, arguments.name or row_name(command), arguments.folder, not arguments.no_window)


if __name__ == "__main__":
    sys.exit(main())
