"""Photographs the window of a Caracal program without it being seen, so what it draws can be looked at while the user
works or plays (their ask, Jan 1 2027).

Run from the repo root: python -I tools/photo.py <program.car> <seconds> [seconds ...] [--build debug|release]
Writes build/photos/<program>_<seconds>.png, the seconds counted from the program's start. How it works:
docs/architecture/desktop-window.md, "Photographed unseen". Tested by tools/test_photo.py.
"""

import argparse
import ctypes
import struct
import subprocess
import sys
import threading
import time
import zlib
from ctypes import wintypes
from pathlib import Path

# python -I leaves the script's folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import tests_program  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
PHOTOS = ROOT / "build" / "photos"

# The title every window of Caracal's has.
TITLE = "Caracal"

# Rule 11: every run has a timeout. How long a build may take, a window may take to be there, and the program may go on
# after the last picture was due, as a program busy calculating answers late.
BUILD_SECONDS = 60
WINDOW_SECONDS = 10
LATE_SECONDS = 20

# Windows' own numbers: no command window, below normal priority.
UNSEEN = subprocess.CREATE_NO_WINDOW | subprocess.BELOW_NORMAL_PRIORITY_CLASS
# A window's extended style: a tool's window has no button in the taskbar, and one never active takes no keys.
EXTENDED_STYLE = -20
TOOL_WINDOW = 0x80
NEVER_ACTIVE = 0x08000000
# Shown where no screen reaches, its size kept, under all others and not made active.
OUTSIDE = -30000
UNDER_ALL = 1
SHOWN_AS_IT_IS = 0x0001 | 0x0010 | 0x0040
# The window's inside only, as the screen would get it.
INSIDE_AS_SHOWN = 3


class PhotoProblem(Exception):
    pass


class PictureHeader(ctypes.Structure):
    _fields_ = [("size", wintypes.DWORD), ("width", wintypes.LONG), ("height", wintypes.LONG),
                ("planes", wintypes.WORD), ("bits", wintypes.WORD), ("compression", wintypes.DWORD),
                ("bytes", wintypes.DWORD), ("across", wintypes.LONG), ("down", wintypes.LONG),
                ("used", wintypes.DWORD), ("important", wintypes.DWORD)]


LOOK_AT_WINDOW = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

user = ctypes.WinDLL("user32", use_last_error=True)
gdi = ctypes.WinDLL("gdi32", use_last_error=True)
user.EnumWindows.argtypes = [LOOK_AT_WINDOW, wintypes.LPARAM]
user.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
user.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
user.GetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int]
user.SetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int, wintypes.LONG]
user.SetWindowPos.argtypes = [wintypes.HWND, wintypes.HWND, *[ctypes.c_int] * 4, wintypes.UINT]
user.GetClientRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
user.PrintWindow.argtypes = [wintypes.HWND, wintypes.HDC, wintypes.UINT]
gdi.CreateCompatibleDC.argtypes = [wintypes.HDC]
gdi.CreateCompatibleDC.restype = wintypes.HDC
gdi.CreateDIBSection.argtypes = [wintypes.HDC, ctypes.POINTER(PictureHeader), wintypes.UINT,
                                 ctypes.POINTER(ctypes.c_void_p), wintypes.HANDLE, wintypes.DWORD]
gdi.CreateDIBSection.restype = wintypes.HBITMAP
gdi.SelectObject.argtypes = [wintypes.HDC, wintypes.HGDIOBJ]
gdi.SelectObject.restype = wintypes.HGDIOBJ
gdi.DeleteObject.argtypes = [wintypes.HGDIOBJ]
gdi.DeleteDC.argtypes = [wintypes.HDC]


def start_unseen(command):
    return subprocess.Popen(command, creationflags=UNSEEN, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL)


# Hidden ones too. Only this process's, so never a window of the user's own copy.
def window_of(process):
    found = []

    def look(window, _):
        owner = wintypes.DWORD()
        user.GetWindowThreadProcessId(window, ctypes.byref(owner))
        title = ctypes.create_unicode_buffer(len(TITLE) + 2)
        if owner.value == process and user.GetWindowTextW(window, title, len(title)) and title.value == TITLE:
            found.append(window)
        return True

    user.EnumWindows(LOOK_AT_WINDOW(look), 0)
    return found[0] if found else None


# Windows gives only black for a hidden window, so it is shown, but where nobody sees it.
def show_outside(window):
    style = user.GetWindowLongW(window, EXTENDED_STYLE)
    user.SetWindowLongW(window, EXTENDED_STYLE, style | TOOL_WINDOW | NEVER_ACTIVE)
    if not user.SetWindowPos(window, UNDER_ALL, OUTSIDE, OUTSIDE, 0, 0, SHOWN_AS_IT_IS):
        raise ctypes.WinError(ctypes.get_last_error())


# The width, the height and the dots of a window's inside, row by row from the top, four bytes each.
def dots_of(window):
    inside = wintypes.RECT()
    user.GetClientRect(window, ctypes.byref(inside))
    width, height = inside.right, inside.bottom
    # A height below zero puts the first row at the top.
    header = PictureHeader(size=ctypes.sizeof(PictureHeader), width=width, height=-height, planes=1, bits=32)
    dots = ctypes.c_void_p()
    target = gdi.CreateCompatibleDC(None)
    picture = gdi.CreateDIBSection(target, ctypes.byref(header), 0, ctypes.byref(dots), None, 0)
    try:
        if not picture:
            raise PhotoProblem("the window has no inside to photograph: it was closed, or is too small")
        before = gdi.SelectObject(target, picture)
        taken = user.PrintWindow(window, target, INSIDE_AS_SHOWN)
        gdi.SelectObject(target, before)
        if not taken:
            raise PhotoProblem("Windows gave no picture of the window")
        return width, height, ctypes.string_at(dots, width * height * 4)
    finally:
        if picture:
            gdi.DeleteObject(picture)
        gdi.DeleteDC(target)


# A picture file, from dots as Windows keeps them: blue, green, red and a spare byte.
def png(width, height, dots):
    def part(name, body):
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))

    colours = bytearray(3 * width * height)
    for place in range(3):
        colours[place::3] = dots[2 - place::4]
    # Each row starts with a 0: its dots are stored as they are.
    rows = b"".join(b"\0" + colours[row * 3 * width:(row + 1) * 3 * width] for row in range(height))
    return (b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
            part(b"IDAT", zlib.compress(rows)) + part(b"IEND", b""))


def built_program(compiler, program, folder):
    built = folder / f"{program.stem}.exe"
    done = subprocess.run([compiler, "build", program, "--set", "runName=claude", "--set", "color=never", "--set",
                           "showWindows=false", "-o", built], env=tests_program.environment(), timeout=BUILD_SECONDS,
                          creationflags=UNSEEN, capture_output=True, encoding="utf-8", errors="replace")
    if done.returncode != 0:
        raise PhotoProblem(f"{program.name} doesn't build:\n{done.stdout}{done.stderr}")
    return built


def opened_window(run, start):
    while time.monotonic() - start < WINDOW_SECONDS:
        ended = run.poll()
        window = window_of(run.pid)
        if window is not None:
            return window
        if ended is not None:
            raise PhotoProblem(f"the program ended, with exit code {ended}, before its window was there")
        time.sleep(0.01)
    raise PhotoProblem(f"no window after {WINDOW_SECONDS} s")


# The picture files, one for each moment, in seconds from the program's start.
def photograph(compiler, program, folder, moments):
    folder.mkdir(parents=True, exist_ok=True)
    run = start_unseen([built_program(compiler, program, folder)])
    start = time.monotonic()
    # Windows' calls wait for the program to answer, for ever if it hangs: stopped, it lets them go.
    limit = threading.Timer(max(moments) + LATE_SECONDS, run.kill)
    limit.start()
    try:
        window = opened_window(run, start)
        show_outside(window)
        pictures = []
        for moment in sorted(moments):
            time.sleep(max(0, start + moment - time.monotonic()))
            if run.poll() is not None:
                raise PhotoProblem(f"the program ended, with exit code {run.returncode}, before {moment:g} s")
            picture = folder / f"{program.stem}_{moment:g}.png"
            picture.write_bytes(png(*dots_of(window)))
            pictures.append(picture)
        return pictures
    finally:
        limit.cancel()
        if run.poll() is None:
            run.kill()
        run.wait()


def main():
    parser = argparse.ArgumentParser(description="Photographs a Caracal program's window without it being seen.")
    parser.add_argument("program", type=Path)
    parser.add_argument("seconds", type=float, nargs="+")
    parser.add_argument("--build", default="release", choices=["debug", "release"])
    options = parser.parse_args()
    # Else Windows gives a picture shrunk to a 100% screen's size.
    user.SetProcessDPIAware()
    try:
        for picture in photograph(ROOT / "build" / options.build / "caracal.exe", options.program.resolve(), PHOTOS,
                                  options.seconds):
            print(picture)
    except (PhotoProblem, OSError, subprocess.TimeoutExpired) as problem:
        print(problem)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
