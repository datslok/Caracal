"""Fetches the pinned LLVM libc folders the runtime's maths uses into <folder>/llvm-libc (tools/fetch_git.py).

CMake runs it at configure time (src/runtime/CMakeLists.txt): python -I tools/fetch_llvm_libc.py <folder>. The user's
go for this outside code, and why git: docs/design/building.md.
"""

import sys
from pathlib import Path

# -I leaves the script's own folder off the import path.
sys.path.insert(0, str(Path(__file__).resolve().parent))

import fetch  # noqa: E402
import fetch_git  # noqa: E402

# The one place the version lives: the LLVM Caracal builds with. The commit is what the signed tag points to; the
# fetch is by commit, so a tag moved later changes nothing.
VERSION = "23.1.3"
TAG = f"llvmorg-{VERSION}"
COMMIT = "0d261d1ca552c95a8f007e061c787ac7132fbcbc"
URL = "https://github.com/llvm/llvm-project.git"

# What LLVM libc's maths headers include, and nothing else of its 45 MB (docs/research/POWERS.md section 1).
FOLDERS = ["libc/src/__support", "libc/hdr", "libc/include"]


def main(arguments):
    folder = fetch.folder_argument(arguments, "fetch_llvm_libc.py")
    if folder is None:
        return 2
    return fetch_git.fetch_folders(f"LLVM libc {VERSION}", URL, COMMIT, FOLDERS, folder / "llvm-libc")


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
