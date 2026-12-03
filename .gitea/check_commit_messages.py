#!/usr/bin/env python3
"""Check that no commit added by the pull request has a co-author line in its message."""

import argparse
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from scripts.ci.gitea.utils import get_target_branch

# Matched against whole lines, so prose that merely mentions the trailer stays valid.
FORBIDDEN_LINE_RE = re.compile(r"\s*co.authored.by: .*", re.IGNORECASE)


def git(*arguments: str) -> str:
    return subprocess.run(
        ["git", *arguments],
        check=True,
        capture_output=True,
        encoding="utf-8",
        errors="replace",
    ).stdout


def find_forbidden_lines(message: str) -> list[str]:
    return [line.strip() for line in message.splitlines() if FORBIDDEN_LINE_RE.fullmatch(line)]


def resolve_base(branch: str) -> str:
    """Prefer the remote branch: CI checkouts have no local copy of the target."""
    for ref in (f"origin/{branch}", branch):
        try:
            return git("rev-parse", "--verify", "--quiet", f"{ref}^{{commit}}").strip()
        except subprocess.CalledProcessError:
            continue
    raise ValueError(f"cannot resolve base branch '{branch}'")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", help="target branch; only commits missing from it are checked")
    args = parser.parse_args()

    try:
        base = resolve_base(get_target_branch(args.base))
        commits = git("rev-list", "--reverse", f"{base}..HEAD").split()
        messages = {commit: git("show", "-s", "--format=%B", commit) for commit in commits}
    except (ValueError, subprocess.CalledProcessError) as error:
        print(f"cannot read commit messages: {error}", file=sys.stderr)
        return 2

    failed = False
    for commit, message in messages.items():
        for line in find_forbidden_lines(message):
            failed = True
            subject = message.splitlines()[0]
            print(f"{commit[:10]} ({subject}): forbidden line: {line}", file=sys.stderr)

    if failed:
        print("Remove these lines (git commit --amend or git rebase -i) and force-push the branch.",
              file=sys.stderr)
        return 1

    print(f"Checked {len(commits)} commit message(s): no co-author lines.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
