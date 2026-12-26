"""Tests of tools/hook_history.py, which adds what the hooks answered before they counted, from Claude Code's logs.

Run from the repo root: python -I tools/test_hook_history.py (docs/architecture/hook-counts.md)
"""

import datetime
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hook_counts  # noqa: E402
import hook_history  # noqa: E402

SED = "sed -i changes nothing in silence when its text isn't found: change the repo's files with Edit."
HOOK_ERROR = 'PreToolUse:Bash hook error: [python -I "$CLAUDE_PROJECT_DIR/tools/hooks/claude_hooks.py" commands]: '
AT = "2026-12-05T10:00:00.250Z"


# The time the log keeps for one of Claude Code's: this computer's own.
def local(when):
    moment = datetime.datetime.fromisoformat(when.replace("Z", "+00:00"))
    return moment.astimezone().replace(tzinfo=None).isoformat(timespec="seconds")


def about(entry, when=AT):
    return dict(entry, timestamp=when, gitBranch="lists", sessionId="s1")


def call(identity, command):
    return about({"type": "assistant", "message": {"content": [
        {"type": "tool_use", "id": identity, "name": "Bash", "input": {"command": command}}]}})


def blocked(identity, reason=SED, when=AT):
    return about({"type": "user", "message": {"content": [
        {"type": "tool_result", "tool_use_id": identity, "is_error": True, "content": HOOK_ERROR + reason}]}}, when)


def attached(kind, identity, **words):
    return about({"type": "attachment", "attachment": dict(words, type=kind, toolUseID=identity)})


class HookHistory(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name) / "repo"
        self.logs = Path(folder.name) / "logs"
        self.root.mkdir()
        self.logs.mkdir()

    def write(self, *entries, name="a.jsonl"):
        file = self.logs / name
        file.parent.mkdir(exist_ok=True)
        file.write_text("".join(json.dumps(entry) + "\n" for entry in entries), encoding="utf-8")

    def rules(self):
        answers, _ = hook_history.answers_in(self.logs)
        return [(answer["kind"], answer["rule"]) for answer in answers]

    def test_a_block_with_its_command(self):
        self.write(call("t1", "sed -i s/a/b/ x.py"), blocked("t1"))
        answers, unknown = hook_history.answers_in(self.logs)
        self.assertEqual(answers, [{"when": local(AT), "kind": "blocked", "rule": "sed-in-place", "reason": SED,
                                    "command": "sed -i s/a/b/ x.py", "branch": "lists", "session": "s1"}])
        self.assertEqual(unknown, [])

    # Claude Code keeps a second copy without a time, and a resumed session repeats the first one's lines.
    def test_copies_count_once(self):
        copy = {"type": "api-request-blob", "message": blocked("t1")["message"]}
        self.write(call("t1", "sed -i"), blocked("t1"), copy)
        self.write(blocked("t1"), name="b.jsonl")
        self.assertEqual(len(self.rules()), 1)

    def test_a_subagents_blocks_count(self):
        self.write(blocked("t1"), name="session/agent-1.jsonl")
        self.assertEqual(self.rules(), [("blocked", "sed-in-place")])

    # Text that only quotes a refusal: a failed search's output, or Claude's own words.
    def test_words_about_a_block_are_none(self):
        quoted = about({"type": "user", "message": {"content": [
            {"type": "tool_result", "tool_use_id": "t1", "is_error": True, "content": "found: " + HOOK_ERROR + SED}]}})
        said = about({"type": "assistant", "message": {"content": [{"type": "text", "text": HOOK_ERROR + SED}]}})
        self.write(quoted, said)
        self.assertEqual(self.rules(), [])

    def test_stops_formatting_and_reminders(self):
        stop = about({"type": "user", "uuid": "u1", "message": {
            "content": "Stop hook feedback:\n[command hook 1]: Your caracal runs are still going (process 5)."}})
        self.write(stop,
                   attached("hook_blocking_error", "t2", hookEvent="PostToolUse",
                            blockingError={"blockingError": "[command hook 1]: format: a.cpp:1: a word split"}),
                   attached("hook_system_message", "t3", content="Docs reminder: src/a.cpp changed"),
                   attached("hook_additional_context", "t3", content=["Docs reminder: src/a.cpp changed"]))
        self.assertEqual(self.rules(), [("blocked", "runs-going"), ("reminded", "formatting"),
                                        ("reminded", "docs-reminder")])

    # Newer versions of Claude Code keep the reminder as the hook's own output.
    def test_a_reminder_in_the_hooks_output(self):
        said = json.dumps({"systemMessage": "Gone from every doc since HEAD: x"})
        self.write(attached("hook_success", "t4", hookEvent="PreToolUse", stdout=said),
                   attached("hook_success", "t5", hookEvent="PreToolUse", stdout=""))
        self.assertEqual(self.rules(), [("reminded", "docs-reminder")])

    # Most lines name the hook by its number, not its file; and some rules once said it otherwise.
    def test_older_forms(self):
        numbered = blocked("t1")
        numbered["message"]["content"][0]["content"] = "PreToolUse:Bash hook error: [command hook 2]: " + SED
        self.write(numbered, blocked("t2", "Backups go in the scratchpad (the system prompt names it), never /tmp."),
                   blocked("t3", "Tests run at low priority (the user's rule): in Bash, 'nice -n 10 x'."),
                   blocked("t4", "A build runs at low priority, in the progress window, so the user sees it."))
        self.assertEqual([rule for _, rule in self.rules()],
                         ["sed-in-place", "write-outside", "normal-priority", "outside-window"])

    # A wording no rule is known by is told, never dropped in silence.
    def test_an_unknown_wording_is_told(self):
        self.write(blocked("t1", "Something new."))
        self.assertEqual(hook_history.answers_in(self.logs), ([], ["Something new."]))

    def test_adding_twice_adds_once(self):
        self.write(blocked("t1"), blocked("t2"))
        self.assertEqual((hook_history.add_older(self.root, self.logs)[0], hook_history.add_older(self.root, self.logs)[0]),
                         (2, 0))
        page = (self.root / hook_counts.PAGE).read_text(encoding="utf-8")
        self.assertIn("**2 blocked since Dec 5 2026.**", page)

    # What the hooks counted themselves is in Claude Code's logs too, a moment later.
    def test_an_answer_already_counted_is_left_out(self):
        when = datetime.datetime.fromisoformat(local(AT)) - datetime.timedelta(seconds=2)
        hook_counts.record(self.root, "blocked", "sed-in-place", SED, command="sed -i", when=when)
        self.write(call("t1", "sed -i"), blocked("t1"), call("t2", "sed -i"),
                   blocked("t2", when="2026-12-05T10:00:01.000Z"), blocked("t3", when="2026-12-05T11:00:00.000Z"))
        self.assertEqual(hook_history.add_older(self.root, self.logs)[0], 2)


if __name__ == "__main__":
    unittest.main(testRunner=unittest.TextTestRunner(stream=sys.stdout, verbosity=1))
