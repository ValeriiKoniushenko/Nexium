import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

GITEA_DIR = Path(__file__).resolve().parents[1]
SCRIPT = GITEA_DIR / "detect_cpp_changes.py"

sys.path.insert(0, str(GITEA_DIR))
from detect_cpp_changes import is_cpp_change  # noqa: E402


class IsCppChangeTests(unittest.TestCase):
    def test_cpp_sources_and_engine_submodules_count(self):
        for path in (
            "sources/NxWorld/Scene/Scene.h",
            "sources/NxWorld/Scene/Scene.cpp",
            "tests/World/SceneTests.cpp",
            "sources/Foo/Bar.hpp",
            "sources/Foo/Bar.inl",
            "dependencies/Utils",
        ):
            with self.subTest(path=path):
                self.assertTrue(is_cpp_change(path))

    def test_other_files_do_not_count(self):
        for path in (
            "AGENTS.md",
            "docs/nexium/modules/rendering/pages/pipeline.adoc",
            ".gitea/workflows/code-quality.yml",
            "data/scenes/Scene_5.json",
            "scripts",
            "sources/header.html",
        ):
            with self.subTest(path=path):
                self.assertFalse(is_cpp_change(path))


class ScriptTests(unittest.TestCase):
    def run_git(self, repo: Path, *arguments: str) -> None:
        subprocess.run(["git", "-C", str(repo), *arguments], check=True, capture_output=True)

    def commit(self, repo: Path, path: str) -> None:
        (repo / path).parent.mkdir(parents=True, exist_ok=True)
        (repo / path).write_text(path, encoding="utf-8")
        self.run_git(repo, "add", path)
        self.run_git(repo, "commit", "-q", "-m", f"add {path}")

    def detect(self, repo: Path) -> tuple[str, str]:
        env_file = repo / "env"
        env = {**os.environ, "GITHUB_ENV": str(env_file)}
        env.pop("GITEA_BASE_REF", None)
        env.pop("GITHUB_BASE_REF", None)
        result = subprocess.run(
            [sys.executable, str(SCRIPT), "--base", "develop"],
            cwd=repo,
            env=env,
            capture_output=True,
            encoding="utf-8",
            check=True,
        )
        return result.stdout.splitlines()[-1], env_file.read_text(encoding="utf-8").strip()

    def make_repo(self, directory: str) -> Path:
        repo = Path(directory)
        self.run_git(repo, "init", "-q", "-b", "develop")
        self.run_git(repo, "config", "user.email", "ci@example.com")
        self.run_git(repo, "config", "user.name", "CI")
        self.commit(repo, "README.md")
        self.run_git(repo, "checkout", "-q", "-b", "feature")
        return repo

    def test_docs_only_branch_skips(self):
        with tempfile.TemporaryDirectory() as directory:
            repo = self.make_repo(directory)
            self.commit(repo, "docs/page.adoc")
            self.assertEqual(self.detect(repo), ("CPP_CHANGED=false", "CPP_CHANGED=false"))

    def test_cpp_branch_runs(self):
        with tempfile.TemporaryDirectory() as directory:
            repo = self.make_repo(directory)
            self.commit(repo, "sources/A.cpp")
            self.assertEqual(self.detect(repo), ("CPP_CHANGED=true", "CPP_CHANGED=true"))

    def test_unknown_base_assumes_changed(self):
        with tempfile.TemporaryDirectory() as directory:
            repo = self.make_repo(directory)
            env = {**os.environ, "GITHUB_ENV": str(repo / "env")}
            result = subprocess.run(
                [sys.executable, str(SCRIPT), "--base", "missing"],
                cwd=repo,
                env=env,
                capture_output=True,
                encoding="utf-8",
                check=True,
            )
            self.assertEqual(result.stdout.splitlines()[-1], "CPP_CHANGED=true")


if __name__ == "__main__":
    unittest.main()
