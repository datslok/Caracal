---
name: blind-reader
description: Use in each step that builds or changes a language rule, once its tests pass and before merging, or when the user asks whether a rule was built as it says. A fresh agent predicts from the rule alone, then the compiler is compared.
---

# A blind reader for a rule

It finds a rule built narrower than it says, which its builder can't see. Why, and its trial: `docs/research/BLIND_READER.md`; the script: `docs/architecture/blind-reader.md`. Not for a step that leaves the language as it is (a tool, speed, docs).

1. **The rule is written first,** in its topic file, "As built" notes apart from what the user decided: the reader sees only the decided part.
2. **Make its packet:** `python -I tools/run.py --name "Blind reader" -- python -I tools/blind_reader.py packet <topic> --rule "words of the rule"`, the rule's topic first, then any other it meets but doesn't link to.
    - **Read what was cut, and each `LOOK` line:** put back a decision in the packet's file, take out what tells what the compiler does.
3. **Send a fresh agent:** `subagent_type: "Explore"`, never a fork or a general one, which know the project's notes and latest commits; `model: "opus"`, unless the session's own is a smaller one.
    - **The whole prompt:** "Read <the brief's full path> and do what it says. Your final message is the report it describes." Never what was built, which bug you suspect, or what an earlier reader found.
    - A report saying it saw the project's notes or history doesn't count as blind: say so to the user.
4. **Run its predictions:** `python -I tools/run.py --name "Blind reader" -- python -I tools/blind_reader.py run <topic> <agent id>`. Never edit a prediction. Cases in another form: ask the same agent (SendMessage) for the whole report again.
5. **Judge each difference,** and each line under `ERRORS`, by the rule's words, never by what the compiler does:
    - **The compiler breaks the rule:** a test first, seen to fail (`add-test`), then the fix, in this step. One whose scope grows, or older than the step: `CLAUDE.md`, rule 6.
    - **The rule is silent or unclear:** a question for the user, one at a time (`plan-change`), after grepping `docs/design/` for an answer already given.
    - **The reader misread it:** see whether better words would have stopped that, and offer them to the user.
    - A silent wrong answer goes first, whatever the rest.
6. **Then it sees the tests:** send the same agent the paths of the rule's test files, and ask which of its cases no test covers and which tests rest on no rule. Add the missing ones that could break on their own; a test resting on no rule may hold a wrong answer in place.
7. **After a fix, run step 4 again:** the same predictions, kept, must now agree.
8. **Tell it** in the step's report and its `docs/BUILDLOG.md` entry: how many cases, what differed and what became of each, the tokens it took.

**Its limit:** it finds forms nobody thought of, but doesn't try every pair of them. Two readers in a row found one known bug and missed the other, a silent wrong number (Dec 27 2026). So a reading without a difference proves nothing; what goes by pairs needs its table (`add-test`, step 6).
