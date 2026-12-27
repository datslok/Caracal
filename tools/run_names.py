"""What the progress window calls each run, for its starter, tools/run.py, and the hooks (docs/architecture/
progress-window.md). Words are a command's, split; quotes around one are looked past, as the hooks' come from a line.
"""

# Programs that build.
BUILDERS = {"cmake", "ninja", "make", "g++", "gcc", "c++", "cc", "clang", "clang++"}
PYTHONS = {"python", "python3", "py"}
# Python's options that take the next word as their value.
PYTHON_OPTIONS_WITH_VALUE = {"-X", "-W"}

# The heavy scripts, each with its row's name, whose bar goes by that name's last run.
HEAVY_SCRIPTS = {"plant.py": "Planted bugs", "random_programs.py": "Random programs", "run_checks.py": "Checks",
                 "update_messages.py": "Messages", "blind_reader.py": "Blind reader"}


# A program's bare name, lower case: build/release/caracal.exe and "C:\x\Ninja.EXE" become caracal and ninja.
def program_name(word):
    name = word.strip("\"'").replace("\\", "/").rsplit("/", 1)[-1].lower()
    return name[:-4] if name.endswith(".exe") else name


# The bare name of the script a Python command runs, or "": not a file that is only one of the script's words.
def python_script(words):
    if program_name(words[0]) not in PYTHONS:
        return ""
    rest = iter(words[1:])
    for word in rest:
        if word in ("-c", "-m"):
            return ""
        if word in PYTHON_OPTIONS_WITH_VALUE:
            next(rest, None)
        elif not word.startswith("-"):
            return program_name(word)
    return ""


# The name of a run's row in the progress window.
def row_name(words):
    program = program_name(words[0])
    if program in BUILDERS:
        return "Build"
    if program == "tests":
        return "Tests"
    return HEAVY_SCRIPTS.get(python_script(words), program)


# Whether a build tells no count, so its bar would say nothing.
def hides_count(words):
    return program_name(words[0]) in BUILDERS and "--quiet" in words
