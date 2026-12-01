#!/usr/bin/env python3
"""Assemble docs/index.html from the template + the .puml sources + headless output.

This keeps a single source of truth: the diagram text lives only in
`diagrams/*.puml` (and the run log in `examples/headless/output.txt`); the page
is regenerated from those files, so the page can never drift from the diagrams.

Usage:
    python build_site.py
"""

from __future__ import annotations

import html
import re
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
TEMPLATE = PROJECT_ROOT / "docs" / "site.template.html"
OUTPUT = PROJECT_ROOT / "docs" / "index.html"
DIAGRAMS = PROJECT_ROOT / "diagrams"
HEADLESS_OUT = PROJECT_ROOT / "examples" / "headless" / "output.txt"

# placeholder -> source file
DIAGRAM_MAP = {
    "{{PUML_01_architecture}}": "01_architecture.puml",
    "{{PUML_02_frame_lifecycle}}": "02_frame_lifecycle.puml",
    "{{PUML_03_datastructures}}": "03_datastructures.puml",
    "{{PUML_04_command_list}}": "04_command_list.puml",
    "{{PUML_05_layout_system}}": "05_layout_system.puml",
    "{{PUML_06_rendering_pipeline}}": "06_rendering_pipeline.puml",
    "{{PUML_07_container_rewire}}": "07_container_rewire.puml",
    "{{PUML_08_mu_plot}}": "08_mu_plot.puml",  # mu_plot add
}


def main() -> int:
    template = TEMPLATE.read_text(encoding="utf-8")

    for placeholder, fname in DIAGRAM_MAP.items():
        src = (DIAGRAMS / fname).read_text(encoding="utf-8").rstrip("\n")
        if placeholder not in template:
            print(f"[warn] placeholder not found in template: {placeholder}")
        template = template.replace(placeholder, html.escape(src))

    headless = HEADLESS_OUT.read_text(encoding="utf-8").rstrip("\n")
    template = template.replace("{{HEADLESS_OUTPUT}}", html.escape(headless))

    OUTPUT.write_text(template, encoding="utf-8")
    print(f"[done] wrote {OUTPUT} ({OUTPUT.stat().st_size} bytes)")
    leftover = re.findall(r"\{\{[A-Z0-9_]+\}\}", template)
    if leftover:
        print(f"[warn] unresolved placeholders: {sorted(set(leftover))}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())