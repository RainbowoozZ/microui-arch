# microui 架构解析工程

拉取并剖析 [RainbowoozZ/microui](https://github.com/RainbowoozZ/microui)（rxi 的即时代模式
GUI 库，~1100 行 ANSI C），用 **PlantUML** 画出它的<b>软件架构 / 运行机制 / 内部实现</b>，
并合成为一个 **Web 展示页**。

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
| 🧊 3D demo（方块/锥桶/坐标系 + 可切换摄像头） | [`examples/3d/main.c`](examples/3d/main.c) |
| 📄 3D 模块化文档页（架构 / 需求 / 性能 / 测试） | [`docs/3d/index.html`](docs/3d/index.html) |
| 🧪 3D 单元测试 + 微基准（42 例，零依赖） | [`tests/3d/`](tests/3d/) |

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
./bin/microui_3d_demo.exe     # 3D：旋转方块 + 锥桶 + RGB 坐标系，microui 面板切摄像头
```

> 补充：`python scripts/build.py 3d` 只编译 3D demo。它是**固定功能管线（立即模式）**
> 直接画 3D（`glBegin/glEnd`），microui 只负责 2D 覆盖层面板（切摄像头 / 转速滑条 /
> 坐标轴开关）。没用现代 GL/GLSL，也没有第三方数学库（`lookAt` 手写）。
>
> 操作：**点击 3D 区域**（在左上角面板之外）进入自由视角——`W/A/S/D` 移动、鼠标转头，
> `ESC` 退出锁定回到可点面板状态；左上角面板可切换 透视/顶视/前视/侧视/自由 相机。
> 注意：microui 自带字体图集 `atlas.inl` 只有 ASCII 字形，没有中文字形，所以面板文案用英文。
>
> 另有**底部状态栏**（实时 FPS、CPU 占用、DDR 总量、本程序内存、GPU 使用率）和
> **事件历史栏**（相机切换 / 鼠标锁定进出 / 转速 / 坐标轴开关）。指标用 Windows API
> （`GetSystemTimes`/`GlobalMemoryStatusEx`/`GetProcessMemoryInfo`/PDH GPU 计数器），
> 编译时需 `-lpsapi -lpdh`；GPU 计数器不可用时显示 `N/A`。

> 说明：`microui_demo.exe` 依赖 `bin/SDL2.dll`（build.py 会自动复制）。核心库
> `microui/src/microui.c` 是**纯 ANSI C**，无任何第三方依赖。

## 重新生成图表与页面

```bash
python scripts/build.py test        # 编译 + 运行 3D 单元测试/微基准 -> tests/3d/output.txt
python scripts/render_diagrams.py   # diagrams/**/*.puml -> *.svg（含 diagrams/3d/）
python scripts/build_site.py        # 从模板 + puml 源生成 docs/index.html
python scripts/build_site_3d.py     # 从模板 + puml + 测试输出生成 docs/3d/index.html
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

## 目录结构

```
cc_xyz_project/
├── microui/                  # 上游源码（rxi microui v2.01）
├── examples/headless/        # 零依赖无头运行器 + 运行输出
├── examples/3d/              # 3D demo（模块化：math3d/camera/eventlog/metrics/
│                             #   renderer/scene/ui + main 组合根）
├── tests/3d/                 # 3D 单元测试 + 微基准（零依赖，42 例）
├── scripts/                  # fetch / build / render / build_site / build_site_3d
├── diagrams/                 # *.puml（源）+ *.svg（渲染结果）
│   └── 3d/                   # 模块化架构 5 图（架构/帧流/生命周期/增删/测试）
├── docs/                     # index.html（Web 展示）+ 模板
│   └── 3d/                   # index.html（3D 架构/需求/性能/测试页）+ requirements.md
├── bin/                      # 编译产物（gitignore）
└── third_party/              # 下载的 SDL2（gitignore）
```

## 3D demo 的模块化设计

`examples/3d/` 已按「**增加一个模块 ≈ 需求 2 天；删除一个模块 ≈ 10 分钟**」拆分：一个文件一个
关注点，`main.c` 里一张 `Module[] g_modules` 注册表完成 init → step → render → shutdown 的编排，
增/删/替换模块 = 增/删一个文件 + 注册表改一行（+ 可选链接库）。分层：**纯逻辑层**
（math3d / camera / eventlog，零依赖、可 UT）与 **IO 层**（renderer / scene / metrics / ui）严格分离。

架构、需求、性能指标与测试发起入口汇编在 [`docs/3d/index.html`](docs/3d/index.html)
（对应 5 张图见 [`diagrams/3d/`](diagrams/3d/)、需求台账见
[`docs/3d/requirements.md`](docs/3d/requirements.md)）。

## License

microui 本体为 MIT（© rxi)。本工程的分析图表、脚本与 Web 页仅作学习交流用途。