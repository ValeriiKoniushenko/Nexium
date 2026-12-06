#!/usr/bin/env python3
"""Report whether the pull request touches C++ sources, for gating the expensive CI steps.

Prints `CPP_CHANGED=true|false` and appends it to $GITHUB_ENV when that is set. Any error
reports `true`, so a broken detection never skips a check.
"""

import argparse
import os
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from scripts.ci.gitea.utils import get_target_branch

CPP_SUFFIXES = (".h", ".hpp", ".inl", ".cpp", ".cc")
# Submodules holding engine C++ (their gitlink changes when they are bumped).
CPP_SUBMODULE_PREFIX = "dependencies/"


def git(*arguments: str) -> str:
    return subprocess.run(
        ["git", *arguments],
        check=True,
        capture_output=True,
        encoding="utf-8",
        errors="replace",
    ).stdout


def resolve_base(branch: str) -> str:
    """Prefer the remote branch: CI checkouts have no local copy of the target."""
    for ref in (f"origin/{branch}", branch):
        try:
            return git("rev-parse", "--verify", "--quiet", f"{ref}^{{commit}}").strip()
        except subprocess.CalledProcessError:
            continue
    raise ValueError(f"cannot resolve base branch '{branch}'")


def is_cpp_change(path: str) -> bool:
    return path.endswith(CPP_SUFFIXES) or path.startswith(CPP_SUBMODULE_PREFIX)


def changed_paths(base: str) -> list[str]:
    # Three dots: changes since the merge base. Deletions and both sides of a rename count.
    return git("diff", "--name-only", "--no-renames", f"{base}...HEAD").splitlines()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", help="target branch; defaults to the pull request's base")
    args = parser.parse_args()

    try:
        paths = changed_paths(resolve_base(get_target_branch(args.base)))
        cpp_paths = [path for path in paths if is_cpp_change(path)]
        changed = bool(cpp_paths)
        print(f"{len(cpp_paths)} of {len(paths)} changed path(s) are C++ sources or submodules.")
    except (ValueError, subprocess.CalledProcessError) as error:
        print(f"cannot detect changed files, assuming C++ changed: {error}", file=sys.stderr)
        changed = True

    line = f"CPP_CHANGED={'true' if changed else 'false'}"
    print(line)
    env_file = os.environ.get("GITHUB_ENV")
    if env_file:
        with open(env_file, "a", encoding="utf-8") as stream:
            stream.write(line + "\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
