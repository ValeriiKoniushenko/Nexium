import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

GITEA_DIR = Path(__file__).resolve().parents[1]
SCRIPT = GITEA_DIR / "clean_checkout.py"

sys.path.insert(0, str(GITEA_DIR))
from clean_checkout import is_orphaned_generated_file  # noqa: E402


class OrphanTests(unittest.TestCase):
    def test_generated_file_beside_its_header_is_kept(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for header in ("Foo.h", "Bar.hpp", "Baz.hxx", "Qux.hh", "Quux.h++"):
                (root / header).touch()
                generated = root / (header.split(".", 1)[0] + ".generated.h")
                with self.subTest(header=header):
                    self.assertFalse(is_orphaned_generated_file(generated))

    def test_generated_file_without_its_header_is_orphaned(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "Other.h").touch()
            for name in ("Gone.generated.h", "Gone.generated.inl", "Gone.generated.cpp"):
                with self.subTest(name=name):
                    self.assertTrue(is_orphaned_generated_file(root / name))

    def test_other_files_are_never_orphans(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for name in ("Gone.h", "notes.generated.txt", "string_metrics.csv"):
                with self.subTest(name=name):
                    self.assertFalse(is_orphaned_generated_file(root / name))


class ScriptTests(unittest.TestCase):
    def run_git(self, repo: Path, *arguments: str) -> None:
        subprocess.run(["git", "-C", str(repo), *arguments], check=True, capture_output=True)

    def write(self, repo: Path, path: str, text: str = "") -> Path:
        file = repo / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(text or path, encoding="utf-8")
        return file

    def make_repo(self, directory: str) -> Path:
        repo = Path(directory)
        self.run_git(repo, "init", "-q", "-b", "develop")
        self.run_git(repo, "config", "user.email", "ci@example.com")
        self.run_git(repo, "config", "user.name", "CI")
        for path in (
            ".gitignore",
            "sources/World/Scene.h",
            "sources/World/Scene.cpp",
            "tests/ECS/Dummy.hpp",
            "game-example/Player.h",
        ):
            self.write(repo, path)
        (repo / ".gitignore").write_text("*.generated.h\n/.jrm/cache.data\n/.cache\n", encoding="utf-8")
        self.run_git(repo, "add", ".")
        self.run_git(repo, "commit", "-q", "-m", "initial")
        return repo

    def test_keeps_jrm_state_and_live_outputs_and_removes_everything_else(self):
        with tempfile.TemporaryDirectory() as directory:
            repo = self.make_repo(directory)
            kept = [
                "sources/World/Scene.generated.h",
                "tests/ECS/Dummy.generated.h",
                "game-example/Player.generated.h",
                ".jrm/cache.data",
                ".cache/nexium-codegen/outputs",
            ]
            removed = [
                "sources/World/Removed.generated.h",
                "sources/World/Removed.generated.inl",
                ".cache/clangd/index.idx",
                ".gitea/__pycache__/helper.cpython-313.pyc",
                "data/scenes/Scene_9.json",
                "string_metrics.csv",
            ]
            for path in kept + removed:
                self.write(repo, path)
            self.write(repo, "sources/World/Scene.cpp", "locally modified")

            result = subprocess.run(
                [sys.executable, str(SCRIPT)],
                cwd=repo,
                capture_output=True,
                encoding="utf-8",
                check=True,
            )

            for path in kept:
                with self.subTest(kept=path):
                    self.assertTrue((repo / path).is_file())
            for path in removed:
                with self.subTest(removed=path):
                    self.assertFalse((repo / path).exists())
            self.assertEqual(
                (repo / "sources/World/Scene.cpp").read_text(encoding="utf-8"), "sources/World/Scene.cpp"
            )
            self.assertIn("sources/World/Removed.generated.h", result.stdout)


if __name__ == "__main__":
    unittest.main()
