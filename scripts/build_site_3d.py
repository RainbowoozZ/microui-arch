#!/usr/bin/env python3
"""Assemble docs/3d/index.html from the template + the 3d .puml sources + test output.

Mirrors `build_site.py`, but targets the modular 3D demo: single source of truth is
`diagrams/3d/*.puml` + `requirements.md` + `tests/3d/output.txt`; the page is
regenerated from those files so it cannot drift from code / diagrams / metrics.

Usage:
    python build_site_3d.py
"""

from __future__ import annotations

import html
import re
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
TEMPLATE = PROJECT_ROOT / "docs" / "3d" / "site.template.html"
OUTPUT = PROJECT_ROOT / "docs" / "3d" / "index.html"
DIAGRAMS = PROJECT_ROOT / "diagrams" / "3d"
TEST_OUT = PROJECT_ROOT / "tests" / "3d" / "output.txt"

# placeholder -> source file
DIAGRAM_MAP = {
    "{{PUML_01_ARCHITECTURE}}": "01_architecture.puml",
    "{{PUML_02_FRAME_FLOW}}": "02_frame_flow.puml",
    "{{PUML_03_RUNTIME_LIFECYCLE}}": "03_runtime_lifecycle.puml",
    "{{PUML_04_ADD_REMOVE_MODULE}}": "04_add_remove_module.puml",
    "{{PUML_05_TESTING}}": "05_testing.puml",
}


def main() -> int:
    template = TEMPLATE.read_text(encoding="utf-8")

    for placeholder, fname in DIAGRAM_MAP.items():
        src = (DIAGRAMS / fname).read_text(encoding="utf-8").rstrip("\n")
        if placeholder not in template:
            print(f"[warn] placeholder not found in template: {placeholder}")
        template = template.replace(placeholder, html.escape(src))

    test_out = TEST_OUT.read_text(encoding="utf-8").rstrip("\n")
    template = template.replace("{{TEST_OUTPUT}}", html.escape(test_out))

    OUTPUT.write_text(template, encoding="utf-8")
    print(f"[done] wrote {OUTPUT} ({OUTPUT.stat().st_size} bytes)")
    leftover = re.findall(r"\{\{[A-Z0-9_]+\}\}", template)
    if leftover:
        print(f"[warn] unresolved placeholders: {sorted(set(leftover))}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())