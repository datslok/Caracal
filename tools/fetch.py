"""Downloading a pinned release, checking it and unpacking it once for every build folder; from Ocelot's.

Used by tools/fetch_ucd.py, which CMake runs at configure time (src/unicode/CMakeLists.txt). A release lands in its
folder with a stamp naming its version; a later run with the same version does nothing. A download is untrusted
until its SHA-256 matches the pinned one (docs/architecture/unicode.md).
"""

import hashlib
import shutil
import sys
import urllib.request
import zipfile
from pathlib import Path, PurePosixPath

STAMP = "caracal-version.txt"

# Rule 11: every run has a timeout.
DOWNLOAD_SECONDS = 60


class FetchError(Exception):
    pass


def check_sha256(archive, expected):
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    if digest != expected:
        raise FetchError(f"{archive.name}: SHA-256 is {digest}, expected {expected}")


def is_current(target, version):
    stamp = target / STAMP
    return stamp.is_file() and stamp.read_text(encoding="utf-8").strip() == version


def write_stamp(target, version):
    (target / STAMP).write_text(version + "\n", encoding="utf-8")


def is_safe_member(name):
    """A zip name that stays inside the folder it is unpacked into: relative, no "..", no drive. Backslashes need no
    care: Python's zipfile turns them into slashes when it reads a zip on Windows, and elsewhere they are ordinary
    characters in a file name."""
    path = PurePosixPath(name)
    return not path.is_absolute() and ".." not in path.parts and ":" not in name


def unpack_zip(archive, target, version):
    """Unpacks a .zip's files as they are into target (the UCD's zip has no top folder), refusing any name that
    would leave it. The stamp is written last, so a run that fails half-way leaves none and the next starts again."""
    if target.exists():
        shutil.rmtree(target)
    with zipfile.ZipFile(archive) as zipped:
        names = zipped.namelist()
        unsafe = [name for name in names if not is_safe_member(name)]
        if unsafe:
            raise FetchError(f"{archive.name}: names outside the folder: {unsafe[:3]}")
        zipped.extractall(target)
    write_stamp(target, version)


def download(url, path):
    with urllib.request.urlopen(url, timeout=DOWNLOAD_SECONDS) as response, open(path, "wb") as file:
        shutil.copyfileobj(response, file)


def fetch(name, version, url, sha256, target, download=download):
    """Downloads url beside target, checks it, unpacks it and deletes the archive; download is replaced by the tests.
    The exit code for main: 0 done or already current, 1 failed."""
    if is_current(target, version):
        return 0
    target.parent.mkdir(parents=True, exist_ok=True)
    archive = target.parent / PurePosixPath(url).name
    try:
        print(f"Downloading {name} {version}")
        download(url, archive)
        check_sha256(archive, sha256)
        unpack_zip(archive, target, version)
    except (OSError, FetchError, zipfile.BadZipFile) as error:
        print(f"{name}: {error}", file=sys.stderr)
        return 1
    finally:
        archive.unlink(missing_ok=True)
    return 0


def folder_argument(arguments, script):
    """The one argument every fetch script takes: the folder downloads land in."""
    if len(arguments) != 1:
        print(f"usage: {script} <folder>", file=sys.stderr)
        return None
    return Path(arguments[0])
