#!/usr/bin/env python3
"""Render every diagrams/*.puml into an .svg using the local plantuml.jar.

PlantUML runs on the JVM, which on a Chinese-locale Windows defaults to GBK;
without `-Dfile.encoding=UTF-8 -Dsun.jnu.encoding=UTF-8` the CJK labels in the
.puml files are silently dropped. This script always passes those flags.

plantuml.jar is located:
  1. from --jar, or
  2. from env PLANTUML_JAR, or
  3. the project's tools/ dir, or
  4. a couple of well-known local paths.

Usage:
    python render_diagrams.py [--jar path/to/plantuml.jar]
"""

from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
DIAGRAMS_DIR = PROJECT_ROOT / "diagrams"

KNOWN_JAR_PATHS = [
    PROJECT_ROOT / "tools" / "plantuml.jar",
    Path(r"E:\workspace\cc_memory_oc-mem\tools\plantuml.jar"),
]


def find_jar(explicit: str | None) -> Path:
    candidates = []
    if explicit:
        candidates.append(Path(explicit))
    if "PLANTUML_JAR" in os_env():
        candidates.append(Path(os_env()["PLANTUML_JAR"]))
    candidates.extend(KNOWN_JAR_PATHS)
    for c in candidates:
        if c.is_file():
            return c
    raise FileNotFoundError(
        "plantuml.jar not found. Pass --jar /path/to/plantuml.jar "
        "or set PLANTUML_JAR."
    )


def os_env():
    import os

    return os.environ


def render_one(java: str, jar: Path, puml: Path, out_dir: Path) -> bool:
    cmd = [
        java,
        "-Dfile.encoding=UTF-8",
        "-Dsun.jnu.encoding=UTF-8",
        "-jar",
        str(jar),
        "-tsvg",
        "-charset",
        "UTF-8",
        "-o",
        str(out_dir),
        str(puml),
    ]
    proc = subprocess.run(cmd, capture_output=True, text=True)
    if proc.returncode != 0:
        print(f"  [fail] {puml.name}\n{proc.stderr.strip()}")
        return False
    return True


def java_exe() -> str:
    # On Windows, `java` may resolve; otherwise look next to it.
    return "java"


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--jar", help="path to plantuml.jar")
    args = parser.parse_args()

    jar = find_jar(args.jar)
    puml_files = sorted(DIAGRAMS_DIR.rglob("*.puml"))
    if not puml_files:
        print(f"[error] no .puml files in {DIAGRAMS_DIR}", file=sys.stderr)
        return 1

    print(f"[render] plantuml.jar = {jar}")
    ok, fail = 0, 0
    for puml in puml_files:
        rel = puml.relative_to(DIAGRAMS_DIR)
        print(f"[render] {rel} ...")
        # render into the same directory as the source (diagrams/**/*.svg)
        if render_one(java_exe(), jar, puml, puml.parent):
            ok += 1
        else:
            fail += 1

    print(f"[done] rendered {ok} ok, {fail} failed -> {DIAGRAMS_DIR}")
    return 0 if fail == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())