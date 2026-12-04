"""Fetching chosen folders of a git repository at one pinned commit, once for every build folder.

Used by tools/fetch_llvm_libc.py, which CMake runs at configure time (src/runtime/CMakeLists.txt). Git checks every
object it receives against its id, and the ids chain up to the commit, so the commit pins every byte (the user's
choice, docs/design/building.md). Only the folders' file contents are downloaded: a shallow clone without the other
files (a partial clone, git's --filter=blob:none) and a sparse checkout. The target gets the same stamp as an
unpacked archive (tools/fetch.py), naming the commit; .git is deleted once the files are out.
"""

import os
import shutil
import stat
import subprocess
import sys

import fetch

# Rule 11: every run has a timeout. LLVM's libc takes about 8 s.
GIT_SECONDS = 300

# The bytes as committed whatever this machine's git does with line endings: Git for Windows sets core.autocrlf.
GIT_SETTINGS = ["-c", "core.autocrlf=false", "-c", "core.eol=lf", "-c", "advice.detachedHead=false"]


def git(folder, *arguments):
    result = subprocess.run(["git", *GIT_SETTINGS, *arguments], cwd=folder, check=True, timeout=GIT_SECONDS,
                            capture_output=True, text=True)
    return result.stdout.strip()


def remove_folder(folder):
    """Deletes a folder, read-only files too: git makes its object files read-only, which stops rmtree on Windows."""
    def make_writable_and_retry(function, path, error):
        os.chmod(path, stat.S_IWRITE)
        function(path)
    shutil.rmtree(folder, onexc=make_writable_and_retry)


def check_out(url, commit, folders, target):
    git(target, "init", "--quiet")
    git(target, "sparse-checkout", "set", "--cone", *folders)
    git(target, "fetch", "--quiet", "--depth", "1", "--filter=blob:none", url, commit)
    git(target, "checkout", "--quiet", "FETCH_HEAD")
    fetched = git(target, "rev-parse", "HEAD")
    if fetched != commit:
        raise fetch.FetchError(f"fetched commit {fetched}, expected {commit}")
    remove_folder(target / ".git")


def fetch_folders(name, url, commit, folders, target):
    """The exit code for main: 0 done or already current, 1 failed. The stamp is written last, so a run that fails
    half-way leaves none and the next starts again."""
    if fetch.is_current(target, commit):
        return 0
    if target.exists():
        remove_folder(target)
    target.mkdir(parents=True)
    try:
        print(f"Fetching {name}")
        check_out(url, commit, folders, target)
    except subprocess.CalledProcessError as error:
        print(f"{name}: git {error.cmd[len(GIT_SETTINGS) + 1]} failed: {error.stderr.strip()}", file=sys.stderr)
        return 1
    except (OSError, subprocess.TimeoutExpired, fetch.FetchError) as error:
        print(f"{name}: {error}", file=sys.stderr)
        return 1
    fetch.write_stamp(target, commit)
    return 0
