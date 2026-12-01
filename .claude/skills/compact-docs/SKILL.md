---
name: compact-docs
description: Use when a doc, CLAUDE.md, rule or skill is over its budget, has grown hard to read, or the user asks to shorten docs. Shrinks them without losing a fact.
---

# Compact docs without losing meaning

Budgets and homes: `.claude/rules/docs.md`. The goal is the same facts in fewer words, each in its narrowest home.

**Meaning comes before size.** If a cut would drop or blur any meaning (a reason, a condition, a number, an example, who decided and when), do not make it: split the file instead. Two files that keep every meaning beat one file under budget.

## Order of cuts (cheapest loss first)

1. **Move, don't delete:** history and measurements go to `docs/BUILDLOG.md`; research to its research doc; a decision's long discussion to its research doc, the decision itself stays in `docs/DESIGN.md`; a procedure to a skill.
2. **Duplicates become links:** keep the fact in its one home, link to it from the others.
3. **Split by topic:** `DESIGN.md` past its budget becomes `docs/design/<topic>.md` files (syntax, numbers, arrays, structs, errors…), each listed in `docs/INDEX.md`. Never split mid-topic just to fit. Prefer this to step 5 whenever rewording would lose meaning.
4. **Rules a tool can check become the tool:** a hook, a test or `tools/docs_check.py` once it exists; then delete the prose.
5. **Then wording:** prose into bullets and tables, filler cut ("in order to" to "to"), one idea per bullet. Keep every name, number with its unit, link, example and reason.
6. **Delete only** what is no longer true (a decision the user reversed: check `DESIGN.md` first) or a duplicate whose home is named.

## Root CLAUDE.md: it cannot split

It loads into every session in full, so each byte costs context on every task.

1. **Before adding, ask whether it belongs there at all:** only a rule for almost every task does.
2. **Merge rules:** a new rule replaces or merges with the one it overlaps.
3. **Move detail out:** a one-line rule and a link in CLAUDE.md, the detail in a rule with `paths:` or a skill.
4. Then the order of cuts above, steps 1, 2, 4, 5 and 6.

## Check and report

- Every name, link and number in the old text is still somewhere: moved (say where), stale (say why), or restored.
- Tell the user in the reply what was dropped and why. Never compact and change meaning in the same commit.
