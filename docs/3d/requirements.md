# microui 3D demo —— 需求台账

> 本文件是 3D demo 的单一事实来源（需求 + 性能指标）。文档 Web 页
> （`docs/3d/index.html`）由 `scripts/build_site_3d.py` 从本文件 + 图表 + 测试输出生成。

## 0. 核心架构原则

**「增加一个模块 ≈ 需求 2 天；删除一个模块 ≈ 10 分钟。」**

- 一个文件一个关注点；模块自有状态全部 `static`，模块之间**只通过 `App` 共享态**通信。
- `main.c` 里一张 `Module[] g_modules` 注册表完成编排：增 = 加文件 + 一行注册表；
  删 = 删文件 + 一行（+ 可选链接库）。
- 分层：**纯逻辑层**（math3d / camera / eventlog，零依赖、可 UT）与 **IO 层**
  （renderer / scene / metrics / ui）严格分离。

## 1. 功能需求（FR）

| 编号 | 需求 | 模块 | 状态 |
|---|---|---|---|
| FR-1 | 3D 场景：旋转立方体 + 锥桶 + RGB 世界坐标轴（固定功能管线） | scene | ✅ |
| FR-2 | 相机切换：透视 / 顶视 / 前视 / 侧视 | camera / ui | ✅ |
| FR-3 | 自由视角：点 3D 区进入鼠标锁定，WASD 移动、鼠标转头、ESC 解锁 | camera / main | ✅ |
| FR-4 | 立方体转速滑条、坐标轴开关 | ui | ✅ |
| FR-5 | 底部状态栏：实时 FPS、CPU、DDR 总量、本程序内存、GPU 使用率 | metrics / ui | ✅ |
| FR-6 | 事件历史栏：相机切换 / 锁定进出 / 转速 / 坐标轴开关，带时间戳 | eventlog / ui | ✅ |
| FR-7 | 模块化架构：可整体增删、可替换、可改写 | module.h / main | ✅ |
| FR-8 | 单元测试（UT）+ 微基准，保证鲁棒性并产出性能指标 | tests/3d | ✅ |
| FR-9 | 架构 / 需求 / 性能 / 测试 一体的 Web 文档页 | docs/3d | ✅ |

## 2. 非功能需求（指标）

| 指标 | 来源 | 说明 |
|---|---|---|
| FPS（实时） | 帧间 dt 平滑 | 状态栏实时显示 |
| CPU 占用 | `GetSystemTimes` 差值 | 状态栏，~2 Hz 采样 |
| DDR 总量 | `GlobalMemoryStatusEx` | 状态栏 |
| 本程序内存 | `GetProcessMemoryInfo` WorkingSet | 状态栏 |
| GPU 使用率 | PDH `\GPU Engine(*engtype_3D)\...` | 不可用时显示 `N/A` |

## 3. 性能指标（本机微基准，见 `tests/3d/output.txt`）

| 对象 | 吞吐 | 单次耗时 |
|---|---|---|
| `mat_lookat`（手写视图矩阵） | ~11.7 M ops/s | ~85 ns |
| `cam_fly`（自由视角方向计算） | ~43.5 M ops/s | ~23 ns |
| `evlog_push`（事件日志） | ~2.2 M ops/s | ~455 ns |

> 注：上述为 UCRT64 / 本机的相对量级，随硬件波动；权威数值以 `python scripts/build.py test`
> 跑出的 `tests/3d/output.txt` 为准。

## 4. 验收口径

- `python scripts/build.py 3d` 编译通过，窗口正常创建、主循环存活。
- `python scripts/build.py test` → **0 失败**，并输出三项微基准。
- `python scripts/render_diagrams.py` 全部渲染成功（含 `diagrams/3d/`）。
- 增 / 删任一 feature 模块，改动点 ≤ 2 处（文件 + 注册表 + 可选链接库）。