import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

GITEA_DIR = Path(__file__).resolve().parents[1]
SCRIPT = GITEA_DIR / "check_commit_messages.py"

sys.path.insert(0, str(GITEA_DIR))
from check_commit_messages import find_forbidden_lines  # noqa: E402


class FindForbiddenLinesTests(unittest.TestCase):
    def test_trailer_is_found_in_any_case_and_separator(self):
        for line in (
            "co-authored-by: A <a@example.com>",
            "Co-Authored-By: A <a@example.com>",
            "CO_AUTHORED BY: A",
            "  Co-authored-by: A",
        ):
            with self.subTest(line=line):
                self.assertEqual(find_forbidden_lines(f"fix: x\n\nbody\n\n{line}\n"), [line.strip()])

    def test_every_trailer_is_reported(self):
        self.assertEqual(
            find_forbidden_lines("fix: x\n\nCo-authored-by: A\nCo-authored-by: B\n"),
            ["Co-authored-by: A", "Co-authored-by: B"],
        )

    def test_other_messages_are_valid(self):
        for message in (
            "",
            "fix: x\n\nSigned-off-by: A <a@example.com>\n",
            "ci: reject co-authored-by lines\n",
            "fix: x\n\nDrop the Co-authored-by: trailer from messages.\n",
        ):
            with self.subTest(message=message):
                self.assertEqual(find_forbidden_lines(message), [])


class CommitRangeTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.repo = directory.name
        # Ignore the developer's and the CI job's own git and pull-request settings.
        self.env = {
            key: value for key, value in os.environ.items()
            if not key.startswith(("GIT_", "GITEA_", "GITHUB_", "CI_"))
        }
        self.env.update(GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_SYSTEM=os.devnull)
        self.git("init", "--quiet", "--initial-branch=develop")
        self.commit("chore: old\n\nCo-authored-by: Already Merged")
        self.git("switch", "--quiet", "--create", "feature")

    def git(self, *arguments: str):
        subprocess.run(
            ["git", "-c", "user.name=Test", "-c", "user.email=test@example.com", *arguments],
            cwd=self.repo, env=self.env, check=True, capture_output=True,
        )

    def commit(self, message: str):
        self.git("commit", "--quiet", "--allow-empty", "--message", message)

    def check(self, *arguments: str, **env: str) -> subprocess.CompletedProcess:
        return subprocess.run(
            [sys.executable, str(SCRIPT), *arguments],
            cwd=self.repo, env=self.env | env, capture_output=True, text=True,
        )

    def test_commits_already_in_base_are_ignored(self):
        self.commit("fix: clean")
        self.assertEqual(self.check("--base", "develop").returncode, 0)

    def test_violation_below_the_branch_tip_fails(self):
        self.commit("fix: dirty\n\nCo-Authored-By: Someone")
        self.commit("fix: clean")
        result = self.check("--base", "develop")
        self.assertEqual(result.returncode, 1)
        self.assertIn("(fix: dirty): forbidden line: Co-Authored-By: Someone", result.stderr)
        self.assertNotIn("fix: clean", result.stderr)

    def test_base_comes_from_the_pull_request_environment(self):
        self.git("update-ref", "refs/remotes/origin/target", "develop")
        self.commit("fix: dirty\n\nCo-Authored-By: Someone")
        self.assertEqual(self.check(GITHUB_BASE_REF="target").returncode, 1)

    def test_unknown_base_is_an_error(self):
        result = self.check("--base", "missing")
        self.assertEqual(result.returncode, 2)
        self.assertIn("cannot resolve base branch 'missing'", result.stderr)


if __name__ == "__main__":
    unittest.main()
