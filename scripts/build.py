#!/usr/bin/env python3
"""Build the microui demo binaries.

Produces:
    bin/microui_demo.exe      -- SDL2 + OpenGL GUI demo (needs SDL2)
    bin/microui_headless.exe  -- zero-dependency ANSI C runner

Toolchain discovery (Windows):
  * GCC   : $CC, else D:/msys64/ucrt64/bin/gcc.exe, else `gcc`.
            The gcc bin dir is prepended to PATH so the driver can load its DLLs.
  * SDL2  : third_party/SDL2 (populated by scripts/fetch_sdl.py), else the
            MSYS2 UCRT64 installation at D:/msys64/ucrt64.

Note: the 3D demo (cube/cone/axes + free-fly camera + status bar) lives in its
own repo `microui-3d`; this repo is only the microui architecture analysis.

Usage:
    python scripts/build.py            # build all
    python scripts/build.py demo       # build only the GUI demo
    python scripts/build.py headless   # build only the headless runner
    python scripts/build.py qcp        # build only the QCustomPlot-style demo  # mu_plot add
"""

from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
MICROUI = PROJECT_ROOT / "microui"
BIN = PROJECT_ROOT / "bin"

DEMO_SRCS = [
    MICROUI / "demo" / "main.c",
    MICROUI / "demo" / "renderer.c",
    MICROUI / "src" / "microui.c",
]
HEADLESS_SRCS = [
    PROJECT_ROOT / "examples" / "headless" / "main.c",
    MICROUI / "src" / "microui.c",
]
# mu_plot add: standalone QCustomPlot-style demo sources (built by "qcp" only)
QCP_SRCS = [
    PROJECT_ROOT / "examples" / "qcp_demo" / "main.c",
    PROJECT_ROOT / "examples" / "qcp_demo" / "demos.c",  # mu_plot add
    PROJECT_ROOT / "examples" / "qcp_demo" / "sys_mon.c",  # mu_plot add
    PROJECT_ROOT / "examples" / "mu_plot" / "mu_plot.c",
    MICROUI / "demo" / "renderer.c",
    MICROUI / "src" / "microui.c",
]

GCC_CANDIDATES = [
    Path(r"D:\msys64\ucrt64\bin\gcc.exe"),
    Path(r"D:\msys64\mingw64\bin\gcc.exe"),
]
SDL2_CANDIDATES = [
    PROJECT_ROOT / "third_party" / "SDL2",
    Path(r"D:\msys64\ucrt64"),
]


def find_gcc() -> Path:
    import os

    if os.environ.get("CC"):
        return Path(os.environ["CC"])
    for c in GCC_CANDIDATES:
        if c.is_file():
            return c
    return Path("gcc")


def find_sdl2() -> Path | None:
    for c in SDL2_CANDIDATES:
        root = c / "x86_64-w64-mingw32"
        header = (root / "include" / "SDL2" / "SDL.h").is_file() or \
                 (c / "include" / "SDL2" / "SDL.h").is_file()
        if header:
            return c
    return None


def sdl_include_dirs(sdl: Path) -> list[Path]:
    """Return the list of -I dirs containing SDL2/SDL.h."""
    for base in (sdl / "x86_64-w64-mingw32" / "include", sdl / "include"):
        if (base / "SDL2" / "SDL.h").is_file():
            return [base]
    return [sdl / "x86_64-w64-mingw32" / "include"]


def sdl_lib_dirs(sdl: Path) -> list[Path]:
    for base in (sdl / "x86_64-w64-mingw32" / "lib", sdl / "lib"):
        if (base / "libSDL2.dll.a").is_file() or (base / "libSDL2.a").is_file():
            return [base]
    return [sdl / "x86_64-w64-mingw32" / "lib"]


def sdl_dll(sdl: Path) -> Path | None:
    for base in (sdl / "x86_64-w64-mingw32" / "bin", sdl / "bin"):
        dll = base / "SDL2.dll"
        if dll.is_file():
            return dll
    return None


def run(cmd: list[str], env) -> bool:
    print("$ " + " ".join(str(c) for c in cmd))
    return subprocess.run(cmd, env=env).returncode == 0


def build_demo(gcc: Path, sdl: Path, env):
    BIN.mkdir(parents=True, exist_ok=True)
    inc = ["-I", MICROUI / "src"]
    for d in sdl_include_dirs(sdl):
        inc += ["-I", d]
    lib = []
    for d in sdl_lib_dirs(sdl):
        lib += ["-L", d]
    cmd = [gcc, *inc, *lib, *DEMO_SRCS,
           "-lmingw32", "-lSDL2main", "-lSDL2", "-lopengl32",
           "-o", BIN / "microui_demo.exe"]
    if not run([str(x) for x in cmd], env):
        return False
    dll = sdl_dll(sdl)
    if dll:
        shutil.copy2(dll, BIN / "SDL2.dll")
        print(f"[done] copied runtime {dll.name} -> {BIN}")
    return True


def build_headless(gcc: Path, env):
    BIN.mkdir(parents=True, exist_ok=True)
    cmd = [gcc, "-I", MICROUI / "src",
           "-Wall", "-Wextra", "-std=c11", "-pedantic",
           *HEADLESS_SRCS, "-o", BIN / "microui_headless.exe"]
    return run([str(x) for x in cmd], env)


def build_qcp(gcc: Path, sdl: Path, env):  # mu_plot add
    BIN.mkdir(parents=True, exist_ok=True)
    inc = ["-I", MICROUI / "src", "-I", MICROUI / "demo",
           "-I", PROJECT_ROOT / "examples" / "mu_plot",
           "-I", PROJECT_ROOT / "examples" / "qcp_demo"]
    for d in sdl_include_dirs(sdl):
        inc += ["-I", d]
    lib = []
    for d in sdl_lib_dirs(sdl):
        lib += ["-L", d]
    cmd = [gcc, "-std=c11", *inc, *lib, *QCP_SRCS,
           "-lmingw32", "-lSDL2main", "-lSDL2", "-lopengl32", "-lm",
           "-lpsapi", "-lpdh",  # mu_plot add: sys_mon CPU/RAM/GPU samplers
           "-o", BIN / "qcp_demo.exe"]
    if not run([str(x) for x in cmd], env):
        return False
    dll = sdl_dll(sdl)
    if dll:
        shutil.copy2(dll, BIN / "SDL2.dll")
        print(f"[done] copied runtime {dll.name} -> {BIN}")
    return True


def main() -> int:
    import os

    gcc = find_gcc()
    env = dict(os.environ)
    env["PATH"] = str(gcc.parent) + os.pathsep + env.get("PATH", "")

    sdl = find_sdl2()
    target = sys.argv[1] if len(sys.argv) > 1 else "all"

    ok = True
    if target in ("all", "demo"):
        if not sdl:
            print("[error] SDL2 dev package not found. Run scripts/fetch_sdl.py "
                  "or `pacman -S mingw-w64-ucrt-x86_64-SDL2`.", file=sys.stderr)
            ok = False
        else:
            print(f"[build] demo (SDL2 from {sdl})")
            ok = build_demo(gcc, sdl, env) and ok
    if target in ("all", "headless"):
        print("[build] headless runner")
        ok = build_headless(gcc, env) and ok
    if target in ("qcp", "qcp_demo"):  # mu_plot add
        if not sdl:
            print("[error] SDL2 dev package not found. Run scripts/fetch_sdl.py "
                  "or `pacman -S mingw-w64-ucrt-x86_64-SDL2`.", file=sys.stderr)
            ok = False
        else:
            print(f"[build] qcp (SDL2 from {sdl})")
            ok = build_qcp(gcc, sdl, env) and ok

    print("[done] build " + ("succeeded" if ok else "failed"))
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())