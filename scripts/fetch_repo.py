#!/usr/bin/env python3
"""Fetch the microui repository from GitHub into E:\\workspace\\cc_xyz_project.

Pulls the source (via git clone when available, otherwise a tarball fallback),
so the rest of the pipeline (reading + diagramming + web presentation) has a
local copy to work from.

Usage:
    python fetch_repo.py
"""

from __future__ import annotations

import shutil
import subprocess
import sys
import urllib.request
from pathlib import Path

REPO_URL = "https://github.com/RainbowoozZ/microui"
ARCHIVE_URL = "https://codeload.github.com/RainbowoozZ/microui/tar.gz/refs/heads/master"

PROJECT_ROOT = Path(__file__).resolve().parent.parent
DEST_DIR = PROJECT_ROOT / "microui"


def clone_with_git(dest: Path) -> bool:
    if shutil.which("git") is None:
        return False
    print(f"[git] cloning {REPO_URL} ...")
    result = subprocess.run(
        ["git", "clone", "--depth", "1", REPO_URL, str(dest)],
        capture_output=True,
        text=True,
    )
    if result.returncode != 0:
        print(f"[git] clone failed: {result.stderr.strip()}")
        return False
    print(f"[git] cloned into {dest}")
    return True


def download_tarball(dest: Path) -> bool:
    print(f"[http] downloading {ARCHIVE_URL} ...")
    archive_path = PROJECT_ROOT / "microui.tar.gz"
    try:
        urllib.request.urlretrieve(ARCHIVE_URL, archive_path)
    except Exception as exc:  # noqa: BLE001
        print(f"[http] download failed: {exc}")
        return False

    import tarfile

    with tarfile.open(archive_path, "r:gz") as tf:
        members = tf.getmembers()
        # strip the leading top-level directory
        prefix_len = len(members[0].name.split("/")[0]) + 1
        for member in members:
            member.name = member.name[prefix_len:]
            if member.name:
                tf.extract(member, dest, filter="data")
    archive_path.unlink()
    print(f"[http] extracted into {dest}")
    return True


def main() -> int:
    project_root = PROJECT_ROOT
    project_root.mkdir(parents=True, exist_ok=True)

    if DEST_DIR.exists():
        print(f"[skip] {DEST_DIR} already exists")
        return 0

    if clone_with_git(DEST_DIR) or download_tarball(DEST_DIR):
        print("[done] repository fetched successfully")
        return 0

    print("[error] could not fetch repository", file=sys.stderr)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())