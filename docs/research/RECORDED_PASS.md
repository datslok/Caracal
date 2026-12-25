# A merge needs a recorded pass

Research for `merge-needs-pass`: a merge into `main` goes through only when the whole suite passed on the very files it brings (the user's choice, Dec 25 2026, over the hook only waiting for a run to end, which costs nothing to build but leaves the last look to Claude's memory). Read Dec 25 2026 through a web search's summaries, not the pages themselves; what git does was tried.

## How others do it

| Who | How |
|---|---|
| Git's own project | Its test runs store the tree of each commit that passed, and skip a commit whose tree is known. Jeff King proposed the tree, `git rev-parse HEAD^{tree}`, over the commit, as a reworded or needlessly rebased commit holds the same files (his mail to git's list, Jul 14 2017; [the script](https://gitlab.com/pclouds/git/-/blob/9cc2c76f5eaab557c42f67b9d574db89fd0865c2/ci/lib-travisci.sh)) |
| Rust's bors | Merges into a branch of its own, tests that, and moves `main` to exactly what passed, so `main` never holds what wasn't tested ([Graphite](https://graphite.com/blog/bors-google-tap-merge-queue)) |
| GitHub | Required checks must pass on the newest commit, and may ask that the branch holds all of `main` first; a merge queue does that by itself ([docs](https://docs.github.com/en/pull-requests/how-tos/merge-and-close-pull-requests/troubleshooting-required-status-checks)) |

All three tie a pass to exact files; bors and GitHub's stricter setting test the merged result before `main` has it.

## What git's hooks see

Tried in a throwaway repo, git 2.51.2 on Windows:

- **`commit-msg` runs at a merge,** with `MERGE_HEAD` set, the merged files staged (`git write-tree` gives their tree) and the message at hand. Refusing leaves the merge begun; `git merge --abort` puts everything back.
- **With `main` not moved,** the merge's tree is the branch's. With `main` moved it is a new one, seen before `main` holds it.
- **A fast-forward runs no `commit-msg`;** `pre-push` sees its tree.
- **Asking git for a tree** takes 0.05 s (laptop).
