# microui 架构解析工程

拉取并剖析 [rxi/microui](https://github.com/rxi/microui)（rxi 的即时代模式 GUI 库，
~1100 行 ANSI C），用 **PlantUML** 画出它的<b>软件架构 / 运行机制 / 内部实现</b>，
并合成为一个 **Web 展示页**。

> 本仓库只做「架构解析」；原来的 3D demo（方块/锥桶/坐标系 + 自由相机 + 状态栏）已
> **独立抽出**到 `microui-3d`（本地 `../microui-3d`，GitHub：
> https://github.com/RainbowoozZ/microui-3d ），
> 它有自己的模块化架构、单元测试与文档。

## 成果一览

| 交付物 | 位置 |
|---|---|
| 📄 Web 展示页（架构图 + 讲解 + 真实运行输出） | [`docs/index.html`](docs/index.html) |
| 🖼️ 8 张 PlantUML 架构图（源文件 + SVG） | [`diagrams/`](diagrams/) |
| 🔧 拉代码脚本 | [`scripts/fetch_repo.py`](scripts/fetch_repo.py) |
| 🔧 拉 SDL2 脚本 | [`scripts/fetch_sdl.py`](scripts/fetch_sdl.py) |
| 🔧 编译脚本 | [`scripts/build.py`](scripts/build.py) |
| 🔧 渲染 puml→svg | [`scripts/render_diagrams.py`](scripts/render_diagrams.py) |
| 🔧 生成 Web 页 | [`scripts/build_site.py`](scripts/build_site.py) |
| ▶️ 无头运行器（零依赖） | [`examples/headless/main.c`](examples/headless/main.c) |
| 📈 即时代绘图模块 mu_plot（坐标轴 / 刻度 / 图例 / 交互） | [`examples/mu_plot/`](examples/mu_plot/)（`mu_plot.h` / `mu_plot.c`） |
| 🧪 QCustomPlot 复刻 demo（8 个标签页） | [`examples/qcp_demo/`](examples/qcp_demo/) → `bin/qcp_demo.exe` |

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

# 5. 编译 QCustomPlot 风格绘图 demo（独立目标，不在默认 all 里）
#    mu_plot add
python scripts/build.py qcp
./bin/qcp_demo.exe            # 滚轮=以光标为中心缩放，左键拖=平移，
                              # 右键拖=框选缩放，双击=自适应，
                              # 底部系统资源条：CPU/RAM/GPU 进度
```

> `qcp` 是独立构建目标，`python scripts/build.py`（all）不会编译它；需要时显式指定。

## 重新生成图表与页面

```bash
python scripts/render_diagrams.py   # diagrams/*.puml -> *.svg
python scripts/build_site.py        # 从模板 + puml 源生成 docs/index.html
```

> ⚠️ Windows 中文环境下 JVM 默认 GBK，直接跑 plantuml.jar 会丢中文字符；
> `render_diagrams.py` 已自动带上 `-Dfile.encoding=UTF-8 -Dsun.jnu.encoding=UTF-8`。

## 8 张架构图

1. **01_architecture** — 软件架构总览（三层：输入 / 核心 / 渲染后端）
2. **02_frame_lifecycle** — 帧生命周期与主循环机制（时序图）
3. **03_datastructures** — `mu_Context` 内存布局（6 栈 + 2 池）
4. **04_command_list** — 命令列表遍历与 JUMP 跳过机制
5. **05_layout_system** — 行/列布局与负宽度拉伸
6. **06_rendering_pipeline** — 单个控件的渲染管线
7. **07_container_rewire** — 容器 head/tail JUMP 重连（零拷贝 z 序重排）
8. **08_mu_plot** — mu_plot 绘图扩展（Approach B：LINE / TRIANGLES / TEXTROT 命令流） <!-- mu_plot add -->

<!-- mu_plot add: begin 绘图扩展（Approach B） -->
## 绘图扩展（Approach B）

在**不修改 microui 既有行为**的前提下，给命令流增加三种绘图原语，再在其上实现一个
可整体删除的即时代绘图模块 `mu_plot`，并用它复刻 QCustomPlot 的经典 demo。
所有对 microui 的改动都集中在带 `/* mu_plot add */` 标记的小块内。

### 三条新命令

新枚举插在 `MU_COMMAND_MAX` **之前**，原有 `1..5`（JUMP/CLIP/RECT/TEXT/ICON）取值不变，
`MU_COMMAND_MAX` 由 6 变为 9。

| 命令 | 结构体 | 载荷 | 手写大小 |
|---|---|---|---|
| `MU_COMMAND_LINE (=6)` | `mu_LineCommand` | `base + rect(bbox) + color + count + points[]` | `32 + 8*count`（`count >= 2`） |
| `MU_COMMAND_TRIANGLES (=7)` | `mu_TrianglesCommand` | `base + rect(bbox) + color + count + points[]` | `32 + 8*count`（`count >= 3` 且为 3 的倍数） |
| `MU_COMMAND_TEXTROT (=8)` | `mu_TextRotCommand` | `base + font + pos + color + rot + str[]` | `sizeof(mu_TextRotCommand) + len` |

- **LINE**：一条折线（`GL_LINE_STRIP`），一个变长命令代替成百上千条 1px RECT。
- **TRIANGLES**：三角形列表（`GL_TRIANGLES`），用于填充区域、柱形、散点标记。
- **TEXTROT**：`rot` 为顺时针 1/4 圈数（0..3），渲染器对每个字形四角做同样的整数旋转，
  用于 y 轴标题等竖排文字。

三者都**只含整数与内联点数组**（无指针），复制进 256KB 定长命令缓冲区，天然可序列化。

### 裁剪与缓冲区

每个绘制函数沿用 `TEXT` / `ICON` 的裁剪模式：

1. 先算所有点的包围盒 `points_bbox`；
2. `mu_check_clip` 判定：`MU_CLIP_ALL` 直接丢弃，`MU_CLIP_PART` 先发一条 `CLIP`；
3. 追加命令后，若发生过裁剪再发 `CLIP` 恢复 `unclipped_rect`；
4. 追加前检查剩余空间（部分裁剪还要预留两条 CLIP），不够就丢弃该命令，保持命令流平衡。

因此渲染器无需扫描顶点，直接用命令自带的 bbox 交给 `glScissor` 即可。
缓冲区开销按 `32 + 8N` 字节线性增长（N 为点数），1000 点的曲线仅约 8KB。

### mu_plot API（`examples/mu_plot/mu_plot.h`）

- 视图：`mu_plot_init` / `mu_plot_set_range` / `mu_plot_set_mode`（`LINEAR` / `LOG` /
  `TIME`）/ `mu_plot_set_label` / `mu_plot_set_auto_fit` / `mu_plot_rescale` /
  `mu_plot_format_time`。
- 每帧：`mu_plot_begin(ctx, &plot, canvas)` 返回是否有效并压入裁剪；随后调用系列：
  `mu_plot_line`（5 种线型 `LINE` / `STEP_LEFT` / `STEP_RIGHT` / `STEP_CENTER` /
  `IMPULSE` + 线宽）、`mu_plot_scatter`（6 种标记 `DOT` / `DISC` / `SQUARE` /
  `CROSS` / `PLUS` / `DIAMOND`）、`mu_plot_scatter_discs`（抽样圆点，批量三角形）、
  `mu_plot_bars`、`mu_plot_stat_box`、`mu_plot_legend`；最后 `mu_plot_end` 绘制坐标轴、
  网格、刻度标签、图例与框选橡皮筋。
- 坐标变换：`mu_plot_to_screen` / `mu_plot_to_data`。
- 交互（滚轮以光标为中心缩放、左键拖平移、右键拖框选、双击自适应）直接从
  `mu_Context` 的鼠标/滚轮字段读取，**后端无需额外钩子**。

### 8 个复刻标签页

Quadratic（默认）、Bars、Candlestick、Line Style、Realtime、Sinc Scatter、Date、
Statistical —— 覆盖折线、分组柱、K 线、五种线型、滚动实时、散点、日期时间轴、
箱线图。窗口底部另有一条全宽系统资源条，用进度条实时显示 FPS / CPU / RAM / GPU
负载（GPU 计数器不可用时显示 N/A）。

### 完全移除

1. 删除 `examples/mu_plot/` 与 `examples/qcp_demo/` 两个目录；
2. 还原所有带 `/* mu_plot add */`（Python 为 `# mu_plot add`）标记的代码块：
   `microui/src/microui.{h,c}`、`microui/demo/renderer.{h,c}`、`scripts/build.py`、
   `scripts/build_site.py`；
3. 删除 `diagrams/08_mu_plot.puml` / `.svg`，并移除本文档与 `docs/site.template.html`
   中对应的说明段落（已用 `mu_plot add` 注释标出）；
4. 重新 `python scripts/build.py` 即可回到原始两目标、逐字节相同的状态。

<!-- mu_plot add: end 绘图扩展（Approach B） -->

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
├── examples/mu_plot/         # mu_plot 即时代绘图模块（mu_plot.h / mu_plot.c）  # mu_plot add
├── examples/qcp_demo/        # QCustomPlot 复刻 demo（8 个标签页）              # mu_plot add
├── scripts/                  # fetch_repo / fetch_sdl / build / render / build_site
├── diagrams/                 # *.puml（源）+ *.svg（渲染结果）
├── docs/                     # index.html（Web 展示）+ 模板
├── bin/                      # 编译产物（gitignore）
└── third_party/              # 下载的 SDL2（gitignore）
```

## License

microui 本体为 MIT（© rxi）。本工程的分析图表、脚本与 Web 页仅作学习交流用途。