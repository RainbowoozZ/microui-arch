# microui 架构解析工程

拉取并剖析 [rxi/microui](https://github.com/rxi/microui)（rxi 的即时代模式 GUI 库，
~1100 行 ANSI C），用 **PlantUML** 画出它的<b>软件架构 / 运行机制 / 内部实现</b>，
并合成为一个 **Web 展示页**。

> 本仓库只做「架构解析」；原来的 3D demo（方块/锥桶/坐标系 + 自由相机 + 状态栏）已
> **独立抽出**到 `microui-3d`（本地 `../microui-3d`，GitHub 地址推送后补），
> 它有自己的模块化架构、单元测试与文档。

## 成果一览

| 交付物 | 位置 |
|---|---|
| 📄 Web 展示页（架构图 + 讲解 + 真实运行输出） | [`docs/index.html`](docs/index.html) |
| 🖼️ 7 张 PlantUML 架构图（源文件 + SVG） | [`diagrams/`](diagrams/) |
| 🔧 拉代码脚本 | [`scripts/fetch_repo.py`](scripts/fetch_repo.py) |
| 🔧 拉 SDL2 脚本 | [`scripts/fetch_sdl.py`](scripts/fetch_sdl.py) |
| 🔧 编译脚本 | [`scripts/build.py`](scripts/build.py) |
| 🔧 渲染 puml→svg | [`scripts/render_diagrams.py`](scripts/render_diagrams.py) |
| 🔧 生成 Web 页 | [`scripts/build_site.py`](scripts/build_site.py) |
| ▶️ 无头运行器（零依赖） | [`examples/headless/main.c`](examples/headless/main.c) |

## 快速开始

```bash
# 1. 拉取 microui 源码
python scripts/fetch_repo.py

# 2. 下载 SDL2 开发库（GUI demo 需要；GitHub 不可达时可改用
#    MSYS2: pacman -S mingw-w64-ucrt-x86_64-SDL2）
python scripts/fetch_sdl.py

# 3. 编译两个可执行文件
python scripts/build.py

# 4. 运行
./bin/microui_demo.exe        # SDL2 + OpenGL 图形界面 demo
./bin/microui_headless.exe    # 无头运行器：打印命令列表 + 演示按钮点击
```

## 重新生成图表与页面

```bash
python scripts/render_diagrams.py   # diagrams/*.puml -> *.svg
python scripts/build_site.py        # 从模板 + puml 源生成 docs/index.html
```

> ⚠️ Windows 中文环境下 JVM 默认 GBK，直接跑 plantuml.jar 会丢中文字符；
> `render_diagrams.py` 已自动带上 `-Dfile.encoding=UTF-8 -Dsun.jnu.encoding=UTF-8`。

## 7 张架构图

1. **01_architecture** — 软件架构总览（三层：输入 / 核心 / 渲染后端）
2. **02_frame_lifecycle** — 帧生命周期与主循环机制（时序图）
3. **03_datastructures** — `mu_Context` 内存布局（6 栈 + 2 池）
4. **04_command_list** — 命令列表遍历与 JUMP 跳过机制
5. **05_layout_system** — 行/列布局与负宽度拉伸
6. **06_rendering_pipeline** — 单个控件的渲染管线
7. **07_container_rewire** — 容器 head/tail JUMP 重连（零拷贝 z 序重排）

## microui 转 git submodule（联网后，可选）

当前 `microui/` 由 `fetch_repo.py` 拉取为 vendored 副本。要改为跟踪上游，联网后执行：

```bash
git rm -r --cached microui && rm -rf microui
git submodule add https://github.com/rxi/microui microui
git commit -m "Track microui as a git submodule"
```

## 目录结构

```
.
├── microui/                  # 上游源码（rxi microui v2.01，见上 submodule）
├── examples/headless/        # 零依赖无头运行器 + 运行输出
├── scripts/                  # fetch_repo / fetch_sdl / build / render / build_site
├── diagrams/                 # *.puml（源）+ *.svg（渲染结果）
├── docs/                     # index.html（Web 展示）+ 模板
├── bin/                      # 编译产物（gitignore）
└── third_party/              # 下载的 SDL2（gitignore）
```

## License

microui 本体为 MIT（© rxi）。本工程的分析图表、脚本与 Web 页仅作学习交流用途。