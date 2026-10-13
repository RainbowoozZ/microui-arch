#!/usr/bin/env python3
"""Fetch the SDL2 Windows (MinGW) development package for building the microui demo.

Queries the GitHub releases API for libsdl-org/SDL, picks the newest SDL2
release (tags `release-2.*`), downloads its `SDL2-devel-<ver>-mingw.zip` asset
and extracts it into `third_party/` so it can be dropped in without touching
the vendored `microui/` sources.

Usage:
    python fetch_sdl.py [version]     # e.g.  python fetch_sdl.py 2.30.6
                                      # (omitting version picks the newest)

Notes:
  * If api.github.com is unreachable, the script falls back to guessing a few
    known-good release URLs directly.
  * Set GITHUB_TOKEN to raise the unauthenticated API rate limit.
"""

from __future__ import annotations

import json
import os
import ssl
import sys
import urllib.request
import zipfile
from pathlib import Path

API_URL = "https://api.github.com/repos/libsdl-org/SDL/releases?per_page=100"
DL_URL_TMPL = (
    "https://github.com/libsdl-org/SDL/releases/download/"
    "release-{ver}/SDL2-devel-{ver}-mingw.zip"
)

PROJECT_ROOT = Path(__file__).resolve().parent.parent
THIRD_PARTY = PROJECT_ROOT / "third_party"

# Fallback list of recent SDL2 versions (kept current as of 2026-10).
FALLBACK_VERSIONS = ["2.30.9", "2.30.6", "2.30.4", "2.30.2", "2.28.5"]


def _open(url: str) -> urllib.request.Request:
    req = urllib.request.Request(url, headers={"User-Agent": "microui-fetch"})
    token = os.environ.get("GITHUB_TOKEN")
    if token:
        req.add_header("Authorization", f"Bearer {token}")
    return req


def _json_get(url: str):
    with urllib.request.urlopen(_open(url), timeout=30) as resp:
        return json.loads(resp.read().decode("utf-8"))


def find_sdl2_releases():
    """Return list of (version, asset_url_or_None) for SDL2 release tags."""
    out = []
    for rel in _json_get(API_URL):
        tag = rel.get("tag_name", "")
        if not tag.startswith("release-2."):
            continue
        ver = tag[len("release-"):]
        url = None
        for a in rel.get("assets", []):
            if a["name"].endswith("-mingw.zip") and "SDL2-devel" in a["name"]:
                url = a["browser_download_url"]
                break
        out.append((ver, url))
    return out


def download(url: str, dest: Path) -> None:
    print(f"[http] {url}")
    req = _open(url)
    with urllib.request.urlopen(req, timeout=120) as resp:
        data = resp.read()
    dest.write_bytes(data)
    print(f"[http] saved {len(data)} bytes -> {dest}")


def extract(zip_path: Path, dest: Path) -> None:
    dest.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(zip_path) as zf:
        # the archive has a single top-level folder; strip it
        top = zf.namelist()[0].split("/")[0]
        for name in zf.namelist():
            rel = name[len(top) + 1:]
            if not rel:
                continue
            target = dest / rel
            if name.endswith("/"):
                target.mkdir(parents=True, exist_ok=True)
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            with zf.open(name) as src, open(target, "wb") as dst:
                dst.write(src.read())
    print(f"[zip] extracted to {dest}")


def main() -> int:
    wanted = sys.argv[1] if len(sys.argv) > 1 else None
    THIRD_PARTY.mkdir(parents=True, exist_ok=True)

    # 1) try the GitHub API
    try:
        releases = find_sdl2_releases()
        if not releases:
            print("[warn] API returned no SDL2 releases")
            releases = [(v, None) for v in FALLBACK_VERSIONS]
    except Exception as exc:  # noqa: BLE001
        print(f"[warn] GitHub API unreachable ({exc}); using URL guessing")
        releases = [(v, None) for v in FALLBACK_VERSIONS]

    # pick version
    if wanted:
        releases = [(v, u) for v, u in releases if v == wanted] or [
            (wanted, None)
        ]

    url = None
    for version, asset_url in releases:
        url = asset_url or DL_URL_TMPL.format(ver=version)
        try:
            dest_dir = THIRD_PARTY / f"SDL2-{version}"
            if dest_dir.exists() and any(dest_dir.iterdir()):
                print(f"[skip] {dest_dir} already present")
                print(f"SDL2_VER={version}")
                return 0
            zip_path = THIRD_PARTY / f"SDL2-devel-{version}-mingw.zip"
            download(url, zip_path)
            extract(zip_path, THIRD_PARTY / "SDL2")  # canonical import dir
            zip_path.unlink()
            print(f"[done] SDL2 {version} ready at {THIRD_PARTY / 'SDL2'}")
            print(f"SDL2_VER={version}")
            return 0
        except Exception as exc:  # noqa: BLE001
            print(f"[warn] failed {version}: {exc}")
            continue

    print(
        "[error] could not download SDL2 from GitHub. "
        "Fallback: `pacman -S mingw-w64-ucrt-x86_64-SDL2` "
        "or set GITHUB_TOKEN.",
        file=sys.stderr,
    )
    return 1


if __name__ == "__main__":
    raise SystemExit(main())