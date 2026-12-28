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

# The one place the version lives. LLVM's main, not the release Caracal builds with: no release up to 23.1.8 has the
# correctly rounded pow (docs/research/POWERS.md section 9). A release again once one does.
COMMIT = "c0d4a97f991185906495e98afd967911d9efbd83"
COMMITTED = "Dec 28 2026"
URL = "https://github.com/llvm/llvm-project.git"

# What LLVM libc's maths headers include, and nothing else of its 45 MB (docs/research/POWERS.md section 1).
FOLDERS = ["libc/src/__support", "libc/hdr", "libc/include"]


def main(arguments):
    folder = fetch.folder_argument(arguments, "fetch_llvm_libc.py")
    if folder is None:
        return 2
    return fetch_git.fetch_folders(f"LLVM libc of {COMMITTED}", URL, COMMIT, FOLDERS, folder / "llvm-libc")


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
