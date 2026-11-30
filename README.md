# Backrooms — 程序化低恐后室（C++ / OpenGL 3.3）

《计算机图形图像处理》上机作业：不使用任何游戏引擎、外部模型、贴图或音频，完全用
C++ 与 OpenGL 在运行时生成一个第一人称的低恐“后室”场景。

![起始走廊](screenshots/01_start_corridor.png)

## 特性一览

- 每次启动用时间种子随机生成布局：随机 DFS 迷宫 + 环路 + 小房间，含大量转角与分支。
- 连续高度场：在死胡同走廊内生成上坡/下坡，地面、天花板、墙体与碰撞高度保持一致。
- 全部几何由代码生成：地板、天花板、墙、灯槽、出口牌都是运行时三角网格。
- 全部材质为片元着色器程序化生成：条纹墙纸、潮湿地毯、矿棉板吊顶、荧光灯灯罩。
- 第一人称 WASD + 鼠标视角、圆形碰撞体、贴地行走、轻微头部起伏。
- 13~16 个带距离衰减的点光源，对应场景中的荧光灯；轻微、非闪烁的电气抖动。
- 指数平方雾、色调映射、暗角、胶片颗粒。
- 窗口标题实时显示 FPS 与相机坐标 (x, y, z)。
- 右上角俯视小地图：墙体、灯光、出口、玩家朝向。
- 低恐氛围元素：远处会消失的“观察者”剪影、红色 EXIT 牌、随机布局带来的迷失感。
- 内置 `--capture` 确定性截图模式（2×2 超采样），一键生成文档所需场景图。

## 环境与依赖

- Windows 10/11 x64
- Visual Studio 2022 或更新版本（MSVC v143+，含“使用 C++ 的桌面开发”工作负载）
- OpenGL 3.3 Core（硬件驱动即可；Intel / NVIDIA / AMD 均可）

仓库已内置以下第三方依赖，无需联网：

| 依赖 | 位置 | 用途 |
| --- | --- | --- |
| GLFW 3.4 (Win64, VC2022) | `third_party/glfw/` | 窗口、输入、OpenGL 上下文 |
| GLAD (gl 3.3 core) | `third_party/glad/` | OpenGL 函数加载 |
| GLM 1.0.1 | `third_party/glm/` | 向量 / 矩阵数学 |

> GLAD 使用 `--omit-khrplatform` 生成，`glad.h` 顶部补充了标准整型 typedef，
> 因此不依赖额外的 `khrplatform.h`。

## 构建

双击或在命令行执行：

```bat
build.bat
```

脚本会用 `vswhere` 定位 Visual Studio，调用 `vcvars64.bat`，然后用 `cl.exe` 编译
`src/main.cpp`、`src/Scene.cpp`、`third_party/glad/src/glad.c`，输出：

```
build/backrooms.exe
build/glfw3.dll
```

## 运行

**必须在项目根目录运行**（着色器按键路径 `shaders/` 读取）：

```bat
run.bat
```

或：

```bat
cd /d <仓库根目录>
build\backrooms.exe
```

### 操作

| 按键 | 功能 |
| --- | --- |
| `W` `A` `S` `D` | 前后左右移动 |
| 鼠标 | 转动视角 |
| `Shift` | 加速 |
| `Esc` | 释放 / 重新捕获鼠标 |
| `F12` | 保存当前画面到 `screenshots/manual_*.png` |
| 关闭窗口 | 退出 |

窗口标题会显示 `Backrooms | FPS xx | pos (x, y, z)`，每 0.25 秒刷新一次。

## 确定性截图

```bat
build\backrooms.exe --capture --shots screenshots
```

使用固定种子 `20261130`，渲染 7 个预设机位（起始走廊、荧光灯、坡道、分支、出口、
观察者、雾中远灯），以 2×2 超采样输出 1280×720 PNG 到 `screenshots/`。
文档中的场景图即由该模式生成，可复现。

其他参数：

```
--seed <N>        指定随机种子（默认取当前时间）
--fixed-seed      等价于 --seed 20261130
--width/--height  窗口或截图分辨率（默认 1280×720）
--shots <dir>     截图输出目录
```

## 目录结构

```
backrooms/
├─ build.bat                  # MSVC 构建脚本
├─ run.bat                    # 从仓库根目录启动
├─ shaders/
│  ├─ scene.vert / scene.frag       # 场景几何 + 程序化材质 + 光照 + 雾
│  ├─ figure.vert / figure.frag     # 观察者剪影（billboard）
│  └─ minimap.vert / minimap.frag   # 右上角小地图
├─ src/
│  ├─ main.cpp                # 窗口、主循环、输入、渲染、截图
│  ├─ Scene.h / Scene.cpp     # 迷宫生成、高度场、网格、碰撞、灯位
│  ├─ Shader.h                # 从磁盘读 GLSL 的编译封装
│  ├─ Camera.h                # 第一人称相机
│  └─ PngWriter.h             # 无依赖 PNG 写出（stored deflate）
├─ screenshots/               # 7 张场景图
├─ docs/                      # 项目说明文档（DOCX）
└─ third_party/               # GLFW / GLAD / GLM
```

## 关键实现

### 1. 随机布局

- 21×21 单元，单元边长 4 m，墙在地块边界上。
- 随机深度优先搜索（recursive backtracker）生成连通迷宫，保证至少一个分支。
- 随机拆除约 11% 的内部墙形成环路，再挖 3 个 2×2 小房间，避免过于线性的走廊。
- 固定种子下统计：**284 条走廊单元、118 个分支点、39 个死胡同、2 段坡道、13~16 盏灯**。

### 2. 高度场与坡道

`heightAt(x,z)` 由若干“坡道矩形”叠加而成：在一条笔直死胡同内，从路口到尽头线性抬升
（或下降）1.15 m / 0.85 m。因为坡道只覆盖封闭走廊，高度场在可行走区域内连续。
地板、天花板、墙脚、相机视点和碰撞都调用同一个函数，所以不会出现穿地、悬空或接缝。

### 3. 网格与材质

- 每个可行走单元生成 1 个地板四边形和 1 个天花板四边形，每条墙生成 1 个竖直四边形；
  统一写入 `position / normal / uv / material` 交错顶点缓冲，一次 draw call。
- 材质完全在 `scene.frag` 中按世界坐标计算：
  - 墙纸：3.4 条/米的竖条纹 + 周期性花纹 + 5 阶 fbm 污渍 + 底部踢脚线与潮气。
  - 地毯：1.2 m 方块拼花 + 高频纤维噪声 + 湿斑 fbm。
  - 吊顶：0.6 m 矿棉板网格 + 针孔 + 水渍。
  - 灯罩与出口牌：自发光，带缓慢电气抖动。

### 4. 光照

- 每个灯光上传 `position / color / (intensity, radius)`，片元着色器循环累加。
- 衰减：`att = 1/(1 + 0.28 d + 0.09 d²)`，并在半径边缘用 `smoothstep` 平滑收尾。
- 环境项按法线方向混合冷色天光与暖色地面反弹；指数平方雾 + Reinhard 色调映射 + 暗角。

### 5. 碰撞

- 所有墙面同时在 2D 中登记为线段；玩家为半径 0.34 m 的圆。
- 每帧移动后做 3 次迭代：求点到线段最近点，若距离小于半径则沿法线推出。
- 另外把位置钳制在地图边界内，避免任何情况下掉出场景。

## 约束对照

| 上机要求 | 实现 | 证据 |
| --- | --- | --- |
| C++ + OpenGL，禁用引擎/渲染框架/模型库 | 纯 C++17 + OpenGL 3.3 Core + GLFW/GLAD/GLM | `build.bat`、`src/` |
| 顶点/片元着色器为独立 `.vert/.frag`，运行时读盘 | `Shader::load` 用 `ifstream` 读文件并编译 | `src/Shader.h`、`shaders/` |
| 禁止内联 GLSL 字符串 | 源码中没有任何 GLSL 字符串常量 | `src/` |
| 几何全部代码生成，禁止外部图片/模型/贴图/音频 | 无资源文件；地板/墙/顶/灯/牌均由顶点生成 | `Scene::buildMesh` |
| 墙纸/地毯/天花板/灯光亮斑运行时算法生成 | 片元着色器 fbm / 周期函数 / 网格 | `shaders/scene.frag` |
| 随机布局，含上下坡、平地、≥6 条走廊、多个转角、≥1 分支 | DFS 迷宫 + 环路 + 2 段坡道，统计 284 走廊单元 / 118 分支 | `Scene::generate` |
| 空间连通、可走通、不掉地/穿顶/进入几何体 | 连续高度场 + 圆-线段碰撞 + 边界钳制 | `heightAt`、`resolveCollision` |
| 第一人称 WASD | 相机 + 输入 | `src/main.cpp` |
| 碰撞或边界约束 | 同上 | `Scene::resolveCollision` |
| 雾（线性或指数） | 指数平方雾 | `scene.frag` |
| ≥2 个来源明确的点/面光源，按距离衰减 | 13~16 个荧光灯点光源，位置与灯罩一致 | `Scene::lights`、`scene.frag` |
| 显示 FPS 与相机坐标，周期刷新 | 窗口标题每 0.25 s 更新 | `src/main.cpp` |
| 右上角俯视小地图 | 正交 2D 覆盖层，含墙/灯/出口/玩家 | `drawMinimap` |
| 禁止突然全屏强闪/血腥/肢体/强恐 | 灯光只做 8% 缓慢抖动；无血腥元素；观察者仅为远处剪影 | `scene.frag`、`figure.frag` |
| 低恐元素 | 观察者、EXIT 牌、雾、随机迷宫、冷绿灯光 | 见截图 |
| 项目说明文档 + ≥6 张截图 + 设计意图 | `docs/项目说明_低恐后室.docx`，7 张图 | `docs/`、`screenshots/` |

## 截图

| | |
| --- | --- |
| ![起始走廊](screenshots/01_start_corridor.png) | ![荧光灯](screenshots/02_lamp_corridor.png) |
| 起始走廊：长视距与暖色灯 | 荧光灯：主光源与冷绿反光 |
| ![坡道](screenshots/03_ramp.png) | ![分支](screenshots/04_junction.png) |
| 坡道：连续高度场 | 分支：需要选择路线 |
| ![出口](screenshots/05_exit_deadend.png) | ![观察者](screenshots/06_watcher.png) |
| 死胡同与红色 EXIT 牌 | 远处的观察者剪影 |
| ![黑暗](screenshots/07_dark_fog.png) | |
| 雾中远灯：指数雾与距离衰减一起吞没走廊尽头 | |

## 说明

本项目为课程上机作业，未使用任何第三方美术资源；GLFW/GLAD/GLM 仅作为窗口与数学库。