"""How a tool tells the progress window how far it is (docs/architecture/progress-window.md): lines on its output, which
the window's starter, tools/run.py, takes out. tests/progress.cpp writes the same ones for tests.exe.
"""

import json
import os
import sys

# A line telling progress: this, then a JSON object.
MESSAGE_MARK = "##progress "

# Set by the starter for all that its command starts: someone reads the lines.
TOLD_VARIABLE = "PROGRESS_LINES"

# What the starter adds to its command's environment. Ninja puts NINJA_STATUS before each step it names (%P: the share
# of the time it predicts from its last builds).
STARTERS_VARIABLES = {"NINJA_STATUS": MESSAGE_MARK + '{"done": %f, "total": %t, "percent": "%P"} ',
                      TOLD_VARIABLE: "1"}


# Tells the window, when the starter runs this. Written in one part, as threads tell side by side.
def tell(**message):
    if TOLD_VARIABLE in os.environ:
        sys.stdout.write(MESSAGE_MARK + json.dumps(message) + "\n")
        sys.stdout.flush()


# The environment for a run whose output this tool reads itself: its lines would land among its results.
def without_starter(environment):
    return {name: value for name, value in environment.items() if name not in STARTERS_VARIABLES}
