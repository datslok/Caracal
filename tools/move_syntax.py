"""Rewrites Caracal's old block headers and parameters into the decided forms: docs/architecture/syntax-move.md

python -I tools/move_syntax.py headers [parameters] [--write]   lists (or writes) the changes
python -I tools/move_syntax.py --check                          prints each old form left; exit code 1 on any
"""

import re
import sys
from pathlib import Path

# What replaces a header's colon; an empty one drops it.
HEADER_ENDS = {"if": " then", "elif": " then", "while": " do", "for": " do", "else": "", "try": "", "except": "",
               "test": ""}
BODY_BELOW = ("except", "test")
# A header's word, followed by what can follow it: a condition, a colon, a test's name.
HEADER_START = re.compile(r"^\s*(?:(if|elif|while|for)(?=[\s(])|(else|try)(?=\s*:)|(except)(?=[\s:])|(test)(?=\s+\"))")
OLD_MARK = "# old form"
# A line ending in one of these, or the next starting with one, goes on (docs/design/lines.md).
OPERATORS = ("+", "-", "*", "/", "%", "^", "=", "<", ">", "≤", "≥", "≠", "·", "×", ",", ".",
             "and", "or", "not", "in")
PARAMETER = re.compile(r"(?<![\w.])([^\W\d]\w*)[ \t]*:[ \t]*(?P<word>mut|keep)\b[ \t]*")
LEFT_AFTER_COLON = re.compile(r"(?<![\w.])[^\W\d]\w*[ \t]*:[ \t]*(?P<word>mut|keep)\b")
CARACAL_FENCES = ("", "car")
# A code block's fence, its language, and maybe more words: a lesson's ```car file=fib.car or ```car exit=101.
FENCE = re.compile(r"^\s*```(\w*)(?:\s[^`]*)?$")
ROOTS = ("examples", "tests", "docs/design", "docs/learn", "docs/architecture", ".claude", "README.md")
KINDS = {".car": "car", ".md": "md", ".cpp": "cpp", ".h": "cpp"}


def indent(line):
    return len(line) - len(line.lstrip(" "))


def code_part(line, escaped_quotes=False):
    """The line up to its comment, and the column of each `:` outside brackets and strings with the bracket depth
    there. In a plain C++ string, Caracal's quotes are written `\\"`."""
    colons = []
    depth = 0
    inside = False
    column = 0
    while column < len(line):
        character = line[column]
        if character == "\\":
            if escaped_quotes and line[column + 1:column + 2] == '"':
                inside = not inside
            column += 2
            continue
        if character == '"':
            inside = not inside
        elif not inside:
            if character == "#":
                break
            if character in "([{":
                depth += 1
            elif character in ")]}":
                depth -= 1
            elif character == ":" and line[column + 1:column + 2] != "=":
                colons.append((column, depth))
        column += 1
    return line[:column], colons, depth


def goes_on(line, next_line, depth):
    if depth > 0:
        return True
    code = line.rstrip()
    following = next_line.strip()
    return any(code.endswith(word) for word in OPERATORS) or any(
        following.startswith(word + " ") for word in OPERATORS)


def header_colon(lines, first, escaped_quotes):
    """The (line, column) of the colon ending the header starting at `first`, or None for one already new."""
    depth = 0
    for number in range(first, len(lines)):
        code, colons, line_depth = code_part(lines[number], escaped_quotes)
        for column, colon_depth in colons:
            if depth + colon_depth == 0:
                return number, column
        depth += line_depth
        last = number + 1 >= len(lines)
        if last or indent(lines[number + 1]) <= indent(lines[first]) or not goes_on(code, lines[number + 1], depth):
            return None
    return None


def move_header(lines, first, escaped_quotes, problems):
    """Moves one header in place; gives the index of the line after it."""
    found = header_colon(lines, first, escaped_quotes)
    if found is None:
        return first + 1
    number, column = found
    if any(OLD_MARK in line for line in lines[first:number + 1]):
        return number + 1
    word = next(group for group in HEADER_START.match(lines[first]).groups() if group)
    line = lines[number]
    rest = line[column + 1:]
    if word in BODY_BELOW and rest.strip() and not rest.strip().startswith("#"):
        problems.append((number, f"a body after `{word}`'s colon: the decision puts it on the line below"))
        return number + 1
    end = HEADER_ENDS[word]
    if end and line[column - 1:column] == " ":
        end = end.lstrip()
    lines[number] = line[:column] + end + rest
    if word == "try" and number == first:
        lines[number] = re.sub(r"\btry\b", "attempt", lines[number], count=1)
    return number + 1


def keeps_input(code, match):
    """Whether the word is a function type's own, as in `f: keep List[f64] -> i64`: an arrow in the same parameter."""
    if match.group("word") != "keep":
        return False
    depth = 0
    for column in range(match.end(), len(code)):
        character = code[column]
        if character in "([{":
            depth += 1
        elif character in ")]}":
            depth -= 1
        if depth < 0 or (depth == 0 and character in ",="):
            return False
        if depth == 0 and code.startswith("->", column):
            return True
    return False


def move_parameters_in(line, number, escaped_quotes, problems):
    if OLD_MARK in line:
        return line
    code, _, _ = code_part(line, escaped_quotes)
    pieces = []
    last = 0
    for match in PARAMETER.finditer(code):
        if keeps_input(code, match):
            continue
        name, word = match.group(1), match.group(2)
        following = code[match.end():]
        typed = following != "" and following[0] not in ",)=#"
        pieces.append(code[last:match.start()])
        pieces.append(f"{word} {name}: " if typed else f"{word} {name}" + (" " if following[:1] == "=" else ""))
        last = match.end()
    moved = "".join(pieces) + code[last:]
    if any(not keeps_input(moved, match) for match in LEFT_AFTER_COLON.finditer(moved)):
        problems.append((number, "a parameter still has `mut` or `keep` after its colon"))
    return moved + line[len(code):]


def move_lines(lines, parts, escaped_quotes=False):
    """Moves a list of Caracal lines in place; gives the problems as (index, message)."""
    problems = []
    if "headers" in parts:
        number = 0
        while number < len(lines):
            if HEADER_START.match(lines[number]):
                number = move_header(lines, number, escaped_quotes, problems)
            else:
                number += 1
    if "parameters" in parts:
        for number, line in enumerate(lines):
            lines[number] = move_parameters_in(line, number, escaped_quotes, problems)
    return problems


def move_markdown(text, parts):
    lines = text.split("\n")
    problems = []
    number = 0
    while number < len(lines):
        fence = FENCE.match(lines[number])
        if not fence:
            number += 1
            continue
        end = number + 1
        while end < len(lines) and not FENCE.match(lines[end]):
            end += 1
        if fence.group(1) in CARACAL_FENCES:
            block = lines[number + 1:end]
            problems += [(number + 1 + index, message) for index, message in move_lines(block, parts)]
            lines[number + 1:end] = block
        number = end + 1
    return "\n".join(lines), problems


def cpp_strings(text):
    """Each string literal of C++ text as (start, end, kind) of its contents: kind "raw" or "plain"."""
    position = 0
    while position < len(text):
        character = text[position]
        if text.startswith("//", position):
            position = text.find("\n", position)
            position = len(text) if position < 0 else position
        elif text.startswith("/*", position):
            position = text.find("*/", position) + 2
        elif character == "'":
            position += 3 if text[position + 1] != "\\" else 4
        elif character == "R" and text[position + 1:position + 2] == '"' and not (
                position and (text[position - 1].isalnum() or text[position - 1] == "_")):
            open_paren = text.find("(", position)
            delimiter = text[position + 2:open_paren]
            close = text.find(")" + delimiter + '"', open_paren)
            yield open_paren + 1, close, "raw"
            position = close + len(delimiter) + 2
        elif character == '"':
            end = position + 1
            while text[end] != '"':
                end += 2 if text[end] == "\\" else 1
            yield position + 1, end, "plain"
            position = end + 1
        else:
            position += 1


def move_cpp(text, parts):
    pieces = []
    problems = []
    last = 0
    for start, end, kind in cpp_strings(text):
        contents = text[start:end]
        separator = "\n" if kind == "raw" else "\\n"
        lines = contents.split(separator)
        first_line = text.count("\n", 0, start)
        found = move_lines(lines, parts, escaped_quotes=kind == "plain")
        problems += [(first_line + (index if kind == "raw" else 0), message) for index, message in found]
        pieces.append(text[last:start])
        pieces.append(separator.join(lines))
        last = end
    pieces.append(text[last:])
    return "".join(pieces), problems


def move_text(text, kind, parts):
    """The text moved, and its problems as (line counted from 1, message)."""
    if kind == "md":
        moved, problems = move_markdown(text, parts)
    elif kind == "cpp":
        moved, problems = move_cpp(text, parts)
    else:
        lines = text.split("\n")
        problems = move_lines(lines, parts)
        moved = "\n".join(lines)
    return moved, sorted((index + 1, message) for index, message in problems)


def old_forms(text, kind):
    """Each line still in an old form, as (line counted from 1, text)."""
    moved, problems = move_text(text, kind, {"headers", "parameters"})
    old_lines = text.split("\n")
    changed = {number + 1 for number, (old, new) in enumerate(zip(old_lines, moved.split("\n"))) if old != new}
    changed |= {number for number, _ in problems}
    return [(number, old_lines[number - 1]) for number in sorted(changed)]


def files(root):
    for name in ROOTS:
        path = root / name
        candidates = [path] if path.is_file() else sorted(path.rglob("*"))
        for file in candidates:
            if file.is_file() and file.suffix in KINDS:
                yield file


def read(file):
    return file.read_bytes().decode("utf-8")


def old_forms_in_repo(root):
    """Each line still in an old form, as "path:line: an old form: text"; the docs check refuses them too."""
    return [f"{file.relative_to(root).as_posix()}:{number}: an old form: {line.strip()}"
            for file in files(root) for number, line in old_forms(read(file), KINDS[file.suffix])]


def main(arguments, root):
    check = "--check" in arguments
    write = "--write" in arguments
    parts = {argument for argument in arguments if argument in ("headers", "parameters")}
    if not check and not parts:
        print(__doc__.strip())
        return 2
    if check:
        found = old_forms_in_repo(root)
        for problem in found:
            print(f"syntax: {problem}")
        return 1 if found else 0
    for file in files(root):
        path = file.relative_to(root).as_posix()
        text = read(file)
        kind = KINDS[file.suffix]
        moved, problems = move_text(text, kind, parts)
        for number, message in problems:
            print(f"syntax: {path}:{number}: {message}")
        changed = sum(old != new for old, new in zip(text.split("\n"), moved.split("\n")))
        if changed:
            print(f"{path}: {changed} lines")
            if write:
                file.write_bytes(moved.encode("utf-8"))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], Path(__file__).resolve().parent.parent))
