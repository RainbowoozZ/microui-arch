#!/usr/bin/env python3
"""Build the microui demo binaries.

Produces:
    bin/microui_demo.exe      -- SDL2 + OpenGL GUI demo (needs SDL2)
    bin/microui_headless.exe  -- zero-dependency ANSI C runner
    bin/microui_3d_demo.exe   -- 3D scene (cube/cone/axes) + microui overlay (needs SDL2)
    bin/microui_3d_test.exe   -- 3D unit tests + micro-benchmarks (no SDL2)

Toolchain discovery (Windows):
  * GCC   : $CC, else D:/msys64/ucrt64/bin/gcc.exe, else `gcc`.
            The gcc bin dir is prepended to PATH so the driver can load its DLLs.
  * SDL2  : third_party/SDL2 (populated by scripts/fetch_sdl.py), else the
            MSYS2 UCRT64 installation at D:/msys64/ucrt64.

Usage:
    python scripts/build.py            # build all
    python scripts/build.py demo       # build only the GUI demo
    python scripts/build.py headless   # build only the headless runner
    python scripts/build.py 3d         # build only the 3D demo
    python scripts/build.py test       # build + run the 3D unit tests & benchmarks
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

EXAMPLES_3D = PROJECT_ROOT / "examples" / "3d"
TESTS_3D = PROJECT_ROOT / "tests" / "3d"

# The 3D demo is modular: one file per concern, stitched by main.c's registry.
# Add/remove a module = add/remove its file here + one g_modules[] row in main.c.
DEMO3D_SRCS = [
    EXAMPLES_3D / "main.c",
    EXAMPLES_3D / "renderer.c",
    EXAMPLES_3D / "scene.c",
    EXAMPLES_3D / "camera.c",
    EXAMPLES_3D / "math3d.c",
    EXAMPLES_3D / "eventlog.c",
    EXAMPLES_3D / "metrics.c",
    EXAMPLES_3D / "ui.c",
    MICROUI / "src" / "microui.c",
]

# Pure modules (no SDL/GL/Windows) + the dependency-free test harness.
TEST3D_SRCS = [
    TESTS_3D / "test_runner.c",
    TESTS_3D / "test_math3d.c",
    TESTS_3D / "test_camera.c",
    TESTS_3D / "test_eventlog.c",
    EXAMPLES_3D / "math3d.c",
    EXAMPLES_3D / "camera.c",
    EXAMPLES_3D / "eventlog.c",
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


def build_3d(gcc: Path, sdl: Path, env):
    BIN.mkdir(parents=True, exist_ok=True)
    # needs microui demo dir too for atlas.inl (font/icon glyph atlas)
    inc = ["-I", MICROUI / "src", "-I", MICROUI / "demo"]
    for d in sdl_include_dirs(sdl):
        inc += ["-I", d]
    lib = []
    for d in sdl_lib_dirs(sdl):
        lib += ["-L", d]
    cmd = [gcc, *inc, *lib, *DEMO3D_SRCS,
           "-lmingw32", "-lSDL2main", "-lSDL2", "-lopengl32",
           "-lpsapi", "-lpdh",
           "-o", BIN / "microui_3d_demo.exe"]
    if not run([str(x) for x in cmd], env):
        return False
    dll = sdl_dll(sdl)
    if dll:
        shutil.copy2(dll, BIN / "SDL2.dll")
        print(f"[done] copied runtime {dll.name} -> {BIN}")
    return True


def build_test(gcc: Path, env):
    """Build + run the dependency-free 3D unit tests, capture output."""
    BIN.mkdir(parents=True, exist_ok=True)
    exe = BIN / "microui_3d_test.exe"
    cmd = [gcc, "-I", EXAMPLES_3D, "-I", TESTS_3D,
           "-Wall", "-Wextra", "-std=c11",
           *TEST3D_SRCS, "-lm", "-o", exe]
    if not run([str(x) for x in cmd], env):
        return False
    proc = subprocess.run([str(exe)], capture_output=True, text=True)
    combined = (proc.stdout or "") + (proc.stderr or "")
    out = TESTS_3D / "output.txt"
    out.write_text(combined, encoding="utf-8")
    print(combined.strip())
    print(f"[done] test output -> {out}")
    return proc.returncode == 0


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
    if target in ("all", "3d"):
        if not sdl:
            print("[error] SDL2 dev package not found. Run scripts/fetch_sdl.py "
                  "or `pacman -S mingw-w64-ucrt-x86_64-SDL2`.", file=sys.stderr)
            ok = False
        else:
            print(f"[build] 3d demo (SDL2 from {sdl})")
            ok = build_3d(gcc, sdl, env) and ok
    if target in ("all", "test"):
        print("[build] 3d unit tests")
        ok = build_test(gcc, env) and ok

    print("[done] build " + ("succeeded" if ok else "failed"))
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())