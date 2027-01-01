"""Tests of photo.py: the picture file it writes, and one real window photographed without being seen.

Run: python -I tools/test_photo.py
"""

import ctypes
import struct
import sys
import tempfile
import unittest
import unittest.mock
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import photo  # noqa: E402

# Red at the left and blue at the right, lower half only, until it is stopped.
TWO_COLOURS = """window := Window(300, 200)
while window.isOpen() do
    for i in 0 ..< 3 do
        window.square((i * 100, 0), 100, if i == 0 then (255, 0, 0) else (0, 0, 255))
    window.show()
"""


# The rows of a picture file whose rows are all stored as they are, each a list of (red, green, blue).
def read_png(data):
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    parts, at = {}, 8
    while at < len(data):
        length, name = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + length]
        assert struct.unpack(">I", data[at + 8 + length:at + 12 + length])[0] == zlib.crc32(name + body)
        parts[name] = body
        at += 12 + length
    width, height, bits, colours = struct.unpack(">IIBB", parts[b"IHDR"][:10])
    assert (bits, colours) == (8, 2)
    raw = zlib.decompress(parts[b"IDAT"])
    rows = [raw[row * (1 + 3 * width):(row + 1) * (1 + 3 * width)] for row in range(height)]
    assert all(row[0] == 0 for row in rows)
    return [[tuple(row[1 + 3 * x:4 + 3 * x]) for x in range(width)] for row in rows]


def newest_compiler():
    built = [path for path in (ROOT / "build").glob("*/caracal.exe") if path.parent.name in ("debug", "release")]
    return max(built, key=lambda path: path.stat().st_mtime, default=None)


class PictureFile(unittest.TestCase):
    # Windows keeps a dot as blue, green, red and a spare byte; a picture file as red, green, blue.
    def test_dots_keep_their_places_and_colours(self):
        dots = bytes([0, 0, 255, 9, 0, 255, 0, 9, 255, 0, 0, 9,
                      1, 2, 3, 9, 4, 5, 6, 9, 7, 8, 9, 9])
        self.assertEqual(read_png(photo.png(3, 2, dots)),
                         [[(255, 0, 0), (0, 255, 0), (0, 0, 255)], [(3, 2, 1), (6, 5, 4), (9, 8, 7)]])


class RealWindow(unittest.TestCase):
    def setUp(self):
        self.compiler = newest_compiler()
        if self.compiler is None:
            self.skipTest("no caracal.exe is built")
        folder = tempfile.TemporaryDirectory(prefix="caracal-photo-")
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)

    def photographed(self, text, moments):
        program = self.folder / "program.car"
        program.write_text(text, encoding="utf-8", newline="\n")
        return photo.photograph(self.compiler, program, self.folder, moments)

    # What the program drew is in the picture, while its window was on no screen, had no button in the taskbar and never
    # came to the front.
    def test_a_window_is_photographed_unseen(self):
        seen = []
        take = photo.dots_of

        def watched(window):
            user = ctypes.windll.user32
            seen.append((user.MonitorFromWindow(window, 0) or 0, user.GetForegroundWindow() == window,
                         bool(user.GetWindowLongW(window, photo.EXTENDED_STYLE) & photo.TOOL_WINDOW)))
            return take(window)

        with unittest.mock.patch.object(photo, "dots_of", watched):
            pictures = self.photographed(TWO_COLOURS, [0.5, 0.8])
        self.assertEqual([path.name for path in pictures], ["program_0.5.png", "program_0.8.png"])
        self.assertEqual(seen, [(0, False, True)] * 2)
        rows = read_png(pictures[1].read_bytes())
        # By shares of its size, as the screen's scale decides how many dots it has.
        height, width = len(rows), len(rows[0])
        self.assertEqual(rows[height // 4][width // 6], (0, 0, 0))
        self.assertEqual(rows[3 * height // 4][width // 6], (255, 0, 0))
        self.assertEqual(rows[3 * height // 4][width // 2], (0, 0, 255))

    # Nothing it started goes on after it, a failure included.
    def test_the_program_is_stopped(self):
        started = []
        start = photo.start_unseen

        def kept(command):
            started.append(start(command))
            return started[-1]

        with unittest.mock.patch.object(photo, "start_unseen", kept):
            self.photographed(TWO_COLOURS, [0.3])
            with unittest.mock.patch.object(photo, "dots_of", side_effect=OSError("no picture")):
                with self.assertRaises(OSError):
                    self.photographed(TWO_COLOURS, [0.3])
        self.assertEqual([run.poll() is None for run in started], [False, False])

    # A program that opens no window, has closed it, or doesn't build is told of, never waited for.
    def test_no_window_is_told(self):
        with self.assertRaisesRegex(photo.PhotoProblem, "ended, with exit code 0, before its window was there"):
            self.photographed("print(1)\n", [0.5])
        once = "window := Window(300, 200)\nfor i in 1 .. 10 do window.show()\n"
        with self.assertRaisesRegex(photo.PhotoProblem, "ended, with exit code 0, before 3 s"):
            self.photographed(once, [3])
        with self.assertRaisesRegex(photo.PhotoProblem, "`missing` isn't defined"):
            self.photographed("print(missing)\n", [0.5])


if __name__ == "__main__":
    unittest.main()
