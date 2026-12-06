#!/usr/bin/env python3
"""Reset a pull request's reused CI checkout, keeping JRM's generated code and state.

`git clean -ffdx` would delete the JRM-generated headers and JRM's incremental state, so
every run would regenerate all of them and recompile the whole project. This restores
tracked files, removes every other untracked file, then deletes generated files whose
source header is gone (a rename, for example), which a fresh checkout would not have.
Run it from the checkout root.
"""

import subprocess
from pathlib import Path

# JRM writes <stem>.generated.<ext> beside each reflected header (.jrm/config.yaml lists
# the header extensions it parses); its incremental state lives in KEPT_STATE.
GENERATED_SUFFIXES = (".generated.h", ".generated.inl", ".generated.cpp")
HEADER_SUFFIXES = (".h", ".hpp", ".hxx", ".hh", ".h++")
KEPT_STATE = ("/.jrm/cache.data", "/.cache/nexium-codegen/")


def git(*arguments: str) -> str:
    return subprocess.run(
        ["git", *arguments],
        check=True,
        capture_output=True,
        encoding="utf-8",
        errors="replace",
    ).stdout


def is_orphaned_generated_file(path: Path) -> bool:
    suffix = next((suffix for suffix in GENERATED_SUFFIXES if path.name.endswith(suffix)), None)
    if suffix is None:
        return False
    stem = path.name[: -len(suffix)]
    return not any((path.parent / f"{stem}{header}").is_file() for header in HEADER_SUFFIXES)


def main() -> int:
    git("reset", "--hard", "--quiet", "HEAD")
    keep = [f"*{suffix}" for suffix in GENERATED_SUFFIXES] + list(KEPT_STATE)
    git("clean", "-ffdxq", *(argument for pattern in keep for argument in ("-e", pattern)))

    # After the clean, only the kept files are untracked; git ls-files skips submodules.
    for name in git("ls-files", "-z", "--others").split("\0"):
        if name and is_orphaned_generated_file(Path(name)):
            Path(name).unlink()
            print(f"Removed {name}: its source header no longer exists.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
