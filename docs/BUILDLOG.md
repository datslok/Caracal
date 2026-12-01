# Build log

When each roadmap item was built, why, what was measured, and what was tried and dropped, grouped by phase. At most 10 bullets a branch; when this file passes 30 KB, a finished phase moves to a part of its own, listed here.

---

## Phase 1: Tooling

### `personal-check` (Dec 1 2026)

- Ocelot's `tools/personal_check.py`, its 17 tests and its two git hooks copied as they are; only the private list's name changed, to `~/.caracal-private.txt` (outside the repo, written with the user's go).
- Seen to fail: 13 planted bugs, one per behaviour, each caught (Windows and Linux home folders, the three exempt kinds of address, the private list ignored or case-sensitive, its comments kept, a missing list, frozen line numbers, removed lines checked, message comments checked, a find that never fails).
- Two plants first did not apply: their search text carried backslashes the shell rewrote, so nothing changed. The plant script reports a plant that does not apply rather than counting it; replanted without backslashes, it was caught.
- The first scan of all 28 files and every commit message found one address: a public mailing list's, in a Nim research link. Left as it is and noted in `docs/architecture/personal-check.md`.
