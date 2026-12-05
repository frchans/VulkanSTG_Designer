[//]: # (定位到上次修改的地方：查找 _INDEX_ 条目)
[//]: # (开始一次修改时，请务必删除上次的 _INDEX_ 或增加时间标记修改日期)
[//]: # (结束一次修改时，请务必在新修改的位置加入 _INDEX_ )

# VulkanSTG Designer 开发者快速上手

> 此文档同样面向零基础学习者。

VulkanSTG Designer 是一个遵循C++17 Standard、基于Qt 6制作的桌面创作套件， 提供关卡、弹幕、符卡、界面、剧情、角色、背景、
音频、字体、游戏设置和子弹的编辑选项， 并支持了自动构建成品游戏的功能。 本指南默认读者基本掌握C++语法并具有一定的程序设
计基础， 但不乏有并不具有相关经验和能力的学习者， 因此本文在 C++、CMake、Qt、Vulkan 或 Git 子模块等内容的每个概念第一次
出现时都会用稍作解释。
<br>
本文第 1–5 章建立全景，第 6 章逐个文件讲解 Designer 的代码，第 7–10 章串起完整流程并给出学习路线、常见问题和术语表。

## 目录

- [1. 关于此项目](#1-关于此项目)
    - [1.1 开发套件](#11-开发套件)
    - [1.2 三个项目负责实现的特定功能](#12-三个项目负责实现的特定功能)
    - [1.3 Vulkan STG Designer提供的编辑选项](#13-Vulkan-STG-Designer提供的编辑选项)
    - [1.4 六个关键性的设计](#14-六个关键性的设计)
    - [1.5 版本、许可证与文档](#15-版本许可证与文档)
- [2. 快速开始：构建、运行、测试](#2-快速开始构建运行测试)
    - [2.1 环境要求](#21-环境要求)
    - [2.2 正确地获取代码](#22-正确地获取代码)
    - [2.3 三种构建方式](#23-三种构建方式)
    - [2.4 bin](#24-bin)
    - [2.5 运行](#25-运行)
    - [2.6 测试](#26-测试)
    - [2.7 生成一个示例项目并独立构建](#27-生成一个示例项目并独立构建)
    - [2.8 常见问题](#28-常见问题)
- [3. 零基础预备知识（按需阅读）](#3-零基础预备知识按需阅读)
    - [3.1 C++ 17 Standard](#31-c-17-standard)
    - [3.2 编译、链接与 CMake](#32-编译链接与-cmake)
    - [3.3 Qt 6 对象模型](#33-qt-6-对象模型)
    - [3.4 最小 Vulkan 概念](#34-最小-vulkan-概念)
    - [3.5 JSON 内容模型（schema v2）](#35-json-内容模型schema-v2)
    - [3.6 Git 子模块](#36-git-子模块)
- [4. 目录地图](#4-目录地图)
    - [4.1 顶层目录](#41-顶层目录)
    - [4.2 `designer/`：Qt 应用的分层](#42-designerqt-应用的分层)
    - [4.3 `framework/` 的十二个子系统](#43-framework-的十二个子系统)
    - [4.4 `modules/`：十个功能编辑器](#44-modules十个功能编辑器)
    - [4.5 `engine/` 与 `toolchain/`：本指南只记住入口](#45-engine-与-toolchain本指南只记住入口)
    - [4.6 辅助目录与代码规模](#46-辅助目录与代码规模)
    - [4.7 命名与路径约定](#47-命名与路径约定)
- [5. 总体架构与数据流](#5-总体架构与数据流)
    - [5.1 分层与依赖方向](#51-分层与依赖方向)
    - [5.2 应用外壳与会话：启动器加主窗口](#52-应用外壳与会话启动器加主窗口)
    - [5.3 共享服务与 `EditorContext`](#53-共享服务与-editorcontext)
    - [5.4 内容、文档与撤销：数据怎么流动](#54-内容文档与撤销数据怎么流动)
    - [5.5 唯一画布：渲染、时钟与分辨率](#55-唯一画布渲染时钟与分辨率)
    - [5.6 模块系统：一个契约，十个实现](#56-模块系统一个契约十个实现)
    - [5.7 两层国际化](#57-两层国际化)
    - [5.8 线程模型](#58-线程模型)
    - [5.9 关键不变量：读代码时的检查清单](#59-关键不变量读代码时的检查清单)
- [6. 代码详解](#6-代码详解)
    - [6.1 构建系统与仓库骨架](#61-构建系统与仓库骨架)
    - [6.2 `framework/assets` — 项目内容的资产索引](#62-frameworkassets--项目内容的资产索引)
    - [6.3 `framework/canvas` — 唯一 Vulkan 画布的三层契约](#63-frameworkcanvas--唯一-vulkan-画布的三层契约)
    - [6.4 `framework/documents` — 打开文档的全局账本](#64-frameworkdocuments--打开文档的全局账本)
    - [6.5 `framework/i18n` — 运行时切换五种界面语言](#65-frameworki18n--运行时切换五种界面语言)
    - [6.6 `framework/mathexpr` — 给创作者用的安全表达式语言](#66-frameworkmathexpr--给创作者用的安全表达式语言)
    - [6.7 `framework/module` — 插件边界与模块注册表](#67-frameworkmodule--插件边界与模块注册表)
    - [6.8 `framework/project` — 打开、保存、重命名与实际构建](#68-frameworkproject--打开保存重命名与实际构建)
    - [6.9 `framework/settings` — 重启后仍然记得的偏好](#69-frameworksettings--重启后仍然记得的偏好)
    - [6.10 `framework/shortcuts` — 一套动作，处处一致](#610-frameworkshortcuts--一套动作处处一致)
    - [6.11 `framework/theme` — 两套配色 + 给自绘控件用的调色板](#611-frameworktheme--两套配色--给自绘控件用的调色板)
    - [6.12 `framework/validation` — 把工具链校验器接进界面](#612-frameworkvalidation--把工具链校验器接进界面)
    - [6.13 `framework/widgets` — 检查器、时间轴与通用小控件](#613-frameworkwidgets--检查器时间轴与通用小控件)
    - [6.14 `platform/vulkan` — Qt 与 Vulkan 的唯一桥](#614-platformvulkan--qt-与-vulkan-的唯一桥)
    - [6.15 `app` 应用外壳](#615-app-应用外壳)
    - [6.16 `app/dialogs` 对话框](#616-appdialogs-对话框)
    - [6.17 `app/panels` 停靠面板](#617-apppanels-停靠面板)
    - [6.18 功能模块总览：十个编辑器如何插进同一个外壳](#618-功能模块总览十个编辑器如何插进同一个外壳)
    - [6.19 `modules/stage`：关卡编辑器](#619-modulesstage关卡编辑器)
    - [6.20 `modules/danmaku`：弹幕编辑器](#620-modulesdanmaku弹幕编辑器)
    - [6.21 `modules/bullet`：子弹设计器](#621-modulesbullet子弹设计器)
    - [6.22 `modules/screens`：界面（Screen）编辑器](#622-modulesscreens界面screen编辑器)
    - [6.23
      `modules/story`：视觉小说（visual novel）的剧情与结局编辑器](#623-modulesstory视觉小说visual-novel的剧情与结局编辑器)
    - [6.24 `modules/character`：角色、立绘与表情动画](#624-modulescharacter角色立绘与表情动画)
    - [6.25 `modules/background`：视差滚动背景](#625-modulesbackground视差滚动背景)
    - [6.26 `modules/audio`：音乐、音效、环境音与语音库](#626-modulesaudio音乐音效环境音与语音库)
    - [6.27 `modules/fonts`：游戏内字体（TTF/OTF）](#627-modulesfonts游戏内字体ttfotf)
    - [6.28 `modules/config`：游戏配置、按键、分辨率与画面布局](#628-modulesconfig游戏配置按键分辨率与画面布局)
    - [6.29 模块注册与模块开发指南](#629-模块注册与模块开发指南)
    - [6.30 `designer/tests`：给框架上保险的单元测试](#630-designertests给框架上保险的单元测试)
    - [6.31 `designer/resources`：翻译目录、主题样式与应用图标](#631-designerresources翻译目录主题样式与应用图标)
    - [6.32 `scripts`：构建、运行、测试与两个 Python 生成器](#632-scripts构建运行测试与两个-python-生成器)
    - [6.33 `examples/StarterProject`：一个"会自己构建"的生成项目](#633-examplesstarterproject一个会自己构建的生成项目)
    - [6.34 `templates` 与仓库辅助文件](#634-templates-与仓库辅助文件)
    - [6.35 第六章小结](#635-第六章小结)
- [7. 端到端流程串讲](#7-端到端流程串讲)
    - [7.1 流程一：启动——从双击到首屏](#71-流程一启动从双击到首屏)
    - [7.2 流程二：新建项目——从对话框到可玩工程](#72-流程二新建项目从对话框到可玩工程)
    - [7.3 流程三：打开已有项目](#73-流程三打开已有项目)
    - [7.4 流程四：切换编辑器并编辑文档](#74-流程四切换编辑器并编辑文档)
    - [7.5 流程五：画布预览与直接操作](#75-流程五画布预览与直接操作)
    - [7.6 流程六：保存、校验、构建、运行](#76-流程六保存校验构建运行)
    - [7.7 流程七：关闭项目与退出——顺序就是正确性](#77-流程七关闭项目与退出顺序就是正确性)
    - [7.8 一条总的因果链](#78-一条总的因果链)
- [8. 学习路线与动手练习](#8-学习路线与动手练习)
    - [8.1 分阶段学习路线](#81-分阶段学习路线)
    - [8.2 十个动手练习](#82-十个动手练习)
    - [8.3 阅读与调试技巧](#83-阅读与调试技巧)
- [9. 常见问题 FAQ](#9-常见问题-faq)
- [10. 术语表](#10-术语表)

## 1. 关于此项目

Vulkan STG Designer是一个基于Qt开发的STG游戏制作工具，使用Vulkan作为图形API进行开发。这是VulkanSTG Engine和VulkanSTG
BuildToolchains与VulkanSTG Editor三个项目的集大成者。

### 1.1 开发套件

本项目是一个开发套件，包含三个独立的仓库：Vulkan STG引擎、Vulkan STG构建工具链和基于Qt 6图形界面的Vulkan STG编辑器。

```text
VulkanSTG_Designer/                
├── designer/                      Qt 6 编辑器
├── engine/                        游戏引擎（git submodule）：模拟、渲染、内容 I/O、音频、回放
└── toolchain/                     构建工具链（git submodule）：校验、打包、回放、着色器、生成项目
```

三者都是独立的 Git 仓库，可以各自构建、各自测试。 仓库根目录的 `CMakeLists.txt` 把 `engine/` 和 `toolchain/` 作为依赖项
添加进Vulkan Designer这一项目， 再通过编译 `designer/`最终得到一整套程序。 本文档里的 **本项目** 均指整个
Vulkan STG Designer 仓库， `engine/`、`toolchain/`的内部代码由其指南逐文件讲解。

### 1.2 三个项目负责实现的特定功能

| 项目          | 代码位置                             | 它是什么                                                                                                                                | 快速导览                     |
|---------------|--------------------------------------|-----------------------------------------------------------------------------------------------------------------------------------------|------------------------------|
| **Designer**  | 仓库根目录（应用源码在 `designer/`） | Qt 6 桌面程序：启动器、主窗口、单画布、十个编辑器模块、设置、快捷键、主题、校验与构建入口                                               | Section 4 - 7                |
| **Engine**    | `engine/`（子模块）                  | 无 Qt 的 C++17 游戏Runtime：确定性 60 Hz 模拟、`Renderer2D`、内容数据库、预览、字体、音频、回放、GLFW 宿主                              | API（1.5、5）                |
| **Toolchain** | `toolchain/`（子模块）               | 遵循 C++17 的标准库、 `nlohmann/json` 的工具库、命令行程序 `vstg`：内容校验、`.vstgpack` 打包、`.vstgreplay` 回放、着色器编译、项目生成 | Debug and output（2.7、7.6） |

依赖方向严格单向：

```text
designer/  ──►  engine/  ──►  C++17 标准库
    │             ▲
    └────────►  toolchain/
```

### 1.3 Vulkan STG Designer提供的编辑选项

Vulkan STG Designer 的编辑器提供了十个基本的功能编辑选项，这些功能均在 `EditorModule` 中以子类的形式实现
（模块协议见 5.6）：

| 模块            | 编辑对象                                                             | 主要产物（`Content/` 下） |
|-----------------|----------------------------------------------------------------------|---------------------------|
| Stage 关卡      | 多轨时间轴、波次、Boss 与阶段、符卡、背景/音乐/音效事件              | `stages/<id>.json`        |
| Danmaku 弹幕    | 机体与子弹参数、机体时间轴、实时弹幕预览                             | `danmaku/<id>.json`       |
| Bullet 子弹     | 自定义数学运动（普通表达式 + LaTeX）、曲线绘图、形状、激光、高级子弹 | `bullets/*/<id>.json`     |
| Screens 界面    | 标题、主菜单、HUD、暂停、Game Over、结局画面、启动画面               | `screens/<id>.json`       |
| Story 剧情      | 场景、台词、选项、分支、旗标、结局（含 True End）                    | `stories/<id>.json`       |
| Character 角色  | 角色属性、立绘表情、帧动画、名称本地化                               | `characters/<id>.json`    |
| Background 背景 | 天空渐变、星场、滚动图层、使用情况统计                               | `backgrounds/<id>.json`   |
| Audio 音频      | 音乐/音效/语音库、循环与淡入淡出、风格标签、试听                     | `audio/<id>.json`         |
| Fonts 字体      | 导入 TTF/OTF、字号/行高/语言覆盖/回退链、字形预览                    | `fonts/<id>.json`         |
| Config 配置     | 分辨率与布局、音量、按键绑定、玩法参数、启动流程                     | `config/<id>.json`        |

除内容文档，模块还会导入二进制资源（纹理、音频、字体文件）到`Content/textures/`、`Content/audio/`、`Content/fonts/`中并
在内存中通过内容数据库统一管理。

### 1.4 六个关键性的设计

在阅读任何源码之前，请先记住以下六点，这或许能对您理解本项目中的代码产生帮助：

1. **Single Canvas**：所有游戏像素只在主窗口中央的 Canvas 上渲染，其他面板、时间轴、缩略图均由 Qt 绘制。此规则为结
   构保证，详见 5.5 和 `designer/platform/vulkan/CanvasWindow.cpp`。
2. **One Runtime**：编辑器预览和生成的游戏均使用 `engine/`模块实现 `PreviewScene`，真正的绘制由`StagePreview`、
   `ScreenPreview` 等实现，因此预览和实际产物理论上并不会存在较大的出入。
3. **Auto-building Project**：新建项目时，工具链会自动写出 `project.vstg.json`、`Content/`、`Source/`、`CMakeLists.txt`、
   `scripts/build.sh`等，生成的项目在脱离编辑器时也可以编译，因为引擎源码默认内嵌或指向项目仓库。
4. **JSON Storage**：`Content/` 下每个文档都是 schema v2 的 JSON，引用一律使用稳定 id 而非文件路径。`ContentDatabase`
   是唯一的读写入口，该模块参与 JSON 的生成。
5. **Dual Locallize**：界面字符串使用 JSON 语言目录（以英文源文本为键）存储，游戏内容使用 `LocalizedText`（每个字段可含
   五种语言）。 界面字符串和游戏内容两层相互独立，详见 5.7。
6. **Explicit Life Cycle**：启动顺序、关闭顺序、画布与模块的销毁顺序均要求必须显式安排，否则编辑器程序会崩溃。详见 7.7
   “关闭流程” 部分。

### 1.5 版本、许可证与文档

| 项目      | 版本字符串（写在各自的 CMake 文件里） | 说明                                                                                                   |
|-----------|---------------------------------------|--------------------------------------------------------------------------------------------------------|
| Designer  | `Release 26.12.102`                   | 顶层 `CMakeLists.txt` 中一行 `set(VSTG_DESIGNER_VERSION_STRING ...)`；启动器、窗口标题、关于页都显示它 |
| Engine    | `Release 26.12.100`                   | 品牌写作 VulkanSTG Engine 2.0，版本在 `engine/CMakeLists.txt`                                          |
| Toolchain | `Release 26.12.100`                   | 版本在 `toolchain/CMakeLists.txt`                                                                      |

本项目依赖项：C++ 17 Standard, Qt 6.5+ , CMake 3.24+ 。整个仓库使用 MIT License ，第三方组件各自保留许可证：
`nlohmann/json`（MIT）、`stb`（public domain/MIT）、`miniaudio`（public domain/MIT-0）， Qt 6 不会随仓库分发，需要由使用
者自行安装（LGPLv3/GPLv3/商业许可）。

您可能应该先了解：

| 文档                       | 内容                                                                          |
|----------------------------|-------------------------------------------------------------------------------|
| `README.md`                | 产品概览、需求、构建、运行、首项目流程、仓库布局                              |
| `docs/ARCHITECTURE.md`     | 分层、单画布所有权、启动器/主窗口会话、内容模型、关闭不变量（本指南大量引用） |
| `docs/OPERATION_MANUAL.md` | 完整的创作者手册：安装、每个编辑器、快捷键、项目格式、故障排查                |
| `docs/PROJECT_FORMAT.md`   | 项目目录与每种内容 JSON 的字段参考                                            |
| `designer/MODULE_GUIDE.md` | 如何制作一个新的功能模块（契约、预览场景、i18n、快捷键）                      |

## 2. 快速开始：构建、运行、测试

本章的目标：让开发者在自己的机器上顺利构建和运行本项目，解释每个构建产物，提供测试方案。如果您是第一次读这篇文档，您可以
不求甚解，大致地执行一遍下文的流程，在遇到问题时可参考 2.8。

### 2.1 环境要求

| 平台                    | 依赖                                                                                                                           |
|-------------------------|--------------------------------------------------------------------------------------------------------------------------------|
| macOS（arm64 / x86_64） | Xcode Command Line Tools, CMake 3.24+ , Ninja, Qt 6.5+, Vulkan Loader , MoltenVK, `glslc`（shaderc）                           |
| Linux                   | GCC 11+ or Clang 14+ , CMake 3.24+ , Ninja , Qt 6.5+（Core/Gui/Widgets/Concurrent/Svg）, Vulkan SDK（header, loader, `glslc`） |
| Windows                 | MSVC 2022 或 MinGW-w64（GCC ≥ 13）、CMake ≥ 3.24、Ninja、Qt 6.5+（MinGW 版）、Vulkan SDK                                       |

macOS 一键安装（需要先[安装Homebrew](https://brew.sh/)）：

```bash
brew install qt ninja cmake vulkan-loader vulkan-headers molten-vk shaderc
```

注意事项：
macOS 并没有原生的 Vulkan 支持，Qt 通过 MoltenVK 将 Vulkan 调用转译到 Metal。编辑器启动时会自动寻找 Homebrew 的 Vulkan
loader，也可使用环境变量 `QT_VULKAN_LIB` 显式覆盖。Linux/Windows 需要将 `-DCMAKE_PREFIX_PATH` 指向本机的 Qt 6 的安装位置
，并确保 Vulkan SDK 在环境变量 `VULKAN_SDK` 中。

Windows 在本项目的优势：CMake 构建后会将 Qt 的 DLL、平台插件和 MinGW 运行库复制到可执行文件附近，因此您在Windows上的 IDE
直接 `Run/Debug` 或直接运行 `.exe` 都不需要将 Qt 加入到 `PATH`中。

### 2.2 正确地获取代码

`engine/` 和 `toolchain/` 是 git 子模块（submodule，即「一个仓库里嵌套另一个仓库的某个提交」）。正常克隆要带
`--recurse-submodules`，否则这两个目录将会空的。正确的拉取方式：

```bash
git clone --recurse-submodules <VulkanSTG_Designer 仓库地址>
cd VulkanSTG_Designer
```

如果已经克隆但忘了子模块，可以在 `VulkanSTG_Designer` 目录下执行此命令：

```bash
git submodule update --init --recursive
```

子模块如果没有初始化，CMake 在配置阶段会直接抛出一条可操作的错误（`engine/ is empty: the git submodule is not checked 
out.`），而不会在编译过程中发生编译错误。这是我们在顶层 `CMakeLists.txt` 加入的检查机制。

### 2.3 三种构建方式

**1.使用 CMake 指令**：

```sh
cmake -S . -B build/dev -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/dev -j 8
 # 在 macOS 上使用 Homebrew 安装 Qt 通常会在/opt/homebrew/opt/qt
```

指令解析：
`-S` 描述源码目录，`-B` 描述构建目录，`-G Ninja` 指定Ninja作为生成器（Ninja 是一个快速构建工具），`CMAKE_PREFIX_PATH`
描述CMake引用 Qt 的路径。 `-j` 指定了允许构建系统最多并行执行构建任务的数量。

**2. 使用CMake 预设（presets）**

仓库根目录的 `CMakePresets.json` 定义了 `debug` `release` 以及 macOS Homebrew 专用的
`debug-homebrew-qt` `release-homebrew-qt`

```sh
cmake --preset release-homebrew-qt
cmake --build --preset release-homebrew-qt
```

预设将生成器、构建目录、构建类型和Qt 路径打包成名字，可以达到简化输入的目的。注意 `release` 预设实际使用了
`RelWithDebInfo`（带调试信息的优化版本），这是桌面应用的常见选择。

**3.使用仓库脚本**

`scripts/build.sh [debug|release]` 可以自动寻找 Qt（`QT_PREFIX` 可被覆盖）、在首次构建时配置并执行并行编译。

```sh
./scripts/build.sh debug
# 或：./scripts/build.sh release
```

三种方式最终都调用了同一个 CMake 工程，编译产物的位置由顶层 `CMakeLists.txt` 统一设置为构建目录下的 `bin/` 与 `lib/`。

顶层 CMake 暴露了一组开关，以下是常用的开关：

| 选项                         | 默认值 | 作用                                                |
|------------------------------|--------|-----------------------------------------------------|
| `VSTG_DESIGNER_BUILD_APP`    | `ON`   | 声明是否编译 Qt 编辑器本体                          |
| `VSTG_DESIGNER_BUILD_TESTS`  | `ON`   | 声明是否编译测试并注册 CTest                        |
| `VSTG_ENGINE_SHARED`         | `ON`   | 声明是否将引擎/核心编译为动态库，多个可执行文件共享 |
| `VSTG_ENGINE_BUILD_GLFW`     | `ON`   | 声明是否编译独立游戏的 GLFW 窗口后端                |
| `VSTG_ENGINE_BUILD_EXAMPLES` | `ON`   | 声明是否编译引擎示例游戏 `vstg_engine_demo`         |
| `VSTG_BUILD_VSTG_CLI`        | `ON`   | 声明是否编译命令行工具链 `vstg`                     |

`designer/` 的源文件由 `file(GLOB_RECURSE ... CONFIGURE_DEPENDS)` 收集，因此新增 `.cpp` 文件不需要手动修改
`CMakeList.txt` ，重新构建时会自动加入到项目文件，如果您使用的是老旧版本的 Ninja ，您可能需要手动重新运行一次 cmake 。

### 2.4 bin

| Item                                         | Details                                                                 |
|----------------------------------------------|-------------------------------------------------------------------------|
| `bin/vstg_designer`                          | 编辑器主程序（Qt 界面）                                                 |
| `bin/vstg`                                   | 命令行工具链：`validate`、`pack`、`replay`、`shader`、`init` 等子命令   |
| `bin/vstg_engine_demo`                       | 引擎示例游戏（GLFW 窗口，演示生成游戏如何用引擎）                       |
| `bin/vstg_tests`                             | 引擎测试套件                                                            |
| `bin/vstg_designer_tests`                    | 编辑器框架测试套件（几何、表达式、i18n、设置、快捷键、主题等）          |
| `bin/libvstg_core.*`、`bin/libvstg_engine.*` | 引擎的共享库，以上所有可执行文件均使用此库（Windows 库的目录为 `lib/`） |

在将 `-DVSTG_ENGINE_SHARED` 设置为 `Off` 后，项目将会以静态链接的方式构建程序，`bin/` 中将不会存在动态库。

### 2.5 运行

构建完成后，您可以以以下指令运行：

```sh
# macOS：在第一个窗口创建前将 Qt 指向 Vulkan loader / MoltenVK
QT_VULKAN_LIB=/opt/homebrew/lib/libvulkan.1.dylib ./build/dev/bin/vstg_designer
```

在macOS上，编辑器会自动寻找 Homebrew 的 loader，`QT_VULKAN_LIB` 仅起显式覆盖作用。在其他平台上直接运行即可。也可以使用
`scripts/run.sh`自动设置 macOS 的 loader 路径。

第一次启动时，您可以看到 **启动器（launcher）** 左侧有 Projects / Settings / About 三个页面，项目页分别有 新建项目、打开
项目、 搜索栏 和 最近项目 列表。点击 新建项目 程序会打开新的对话框，您可以设置项目名、项目ID（目录名）、父目录、逻辑分辨
率，再选模板 *Example project*（示例项目）或 *Blank project*（空的项目），通常程序默认会开启 Bundle engine sources（打包
引擎源码） 。工具链随后将生成项目并在主窗口出现时自动启动。

如果您的项目在您上次退出程序后并没有被正确关闭，程序在启动时会直接恢复您的项目。该行为由 *Tools → Settings → Startup* 中
的 恢复上次项目 和 总是显示启动器 控制，详情请参考 7.1。

`vstg_designer` 可以接受一组指令用于自动化测试和文档截图：

| 开关                                          | 作用                                              |
|-----------------------------------------------|---------------------------------------------------|
| `--project <folder>`                          | 启动时直接打开指定的项目目录                      |
| `--new-project <dir>`                         | 在指定目录下新建并打开项目                        |
| `--new-project-template starter\|empty`       | 配合 `--new-project` 选择内容模板                 |
| `--launcher`                                  | 跳过「恢复上次项目」，直接显示启动器              |
| `--launcher-page projects\|settings\|about`   | 指定启动器的初始页                                |
| `--open-project <dir>`                        | 通过启动器打开项目（测试启动器→主窗口的会话切换） |
| `--ui-screenshot <png>`、`--screenshot <png>` | 预热后截图并退出程序                              |
| `--exit-after <ms>`                           | 自动退出                                          |

维护者通常使用这些指令完成 CI 冒烟测试：比如以无头模式启动（`QT_QPA_PLATFORM=offscreen`）、新建项目、逐个激活模块、退出。

### 2.6 测试

您可以使用 `ctest` 测试项目的总入口：

```sh
ctest --test-dir build/dev --output-on-failure
```

仓库脚本 `scripts/test.sh` 在运行指令后会编译并运行引擎测试、编译并运行工具链测试、使用 `python3 scripts/extract_i18n.py
 --check` 检查五种语言的界面词条是否齐全，最后输出 `all checks passed`。

编辑器的开机自检功能实现在 `designer/tests/`，该功能不依赖第三方测试框架。我们在头文件 `TestHarness.hpp` 中提供了 `TEST`
, `EXPECT` , `EXPECT_EQ` , `EXPECT_NEAR` , `CHECK` , `WARN` , `NOTE` 等宏，实现程序`TestMain.cpp` 会收集以上指令运行的结
果并以非零退出码报告失败。

`ctest` 的测试内容包括：

- `TestCanvasGeometry`：内容尺寸到模拟分辨率的缩放/偏移换算（letterbox、stretch、integer）；
- `TestExpression`：安全表达式语言的解析、求值与 LaTeX 降级；
- `TestI18n`：语言目录查找顺序与回退；
- `TestMarkdown`：操作手册/关于页面的 Markdown 渲染（锚点、标题层级）；
- `TestProjectFolder`：删除项目文件夹的安全护栏；
- `TestSettings`、`TestShortcuts`、`TestTheme`：设置持久化、快捷键冲突检测、主题调色板。

这些通过性测试的指令只链接了 Qt 和少数框架实现源码，不会启动 Vulkan 相关的程序，因此您可以在无GPU和无法安装驱动程序的计
算机上测试本项目。

### 2.7 生成一个示例项目并独立构建

`examples/StarterProject` 是工具链生成好并签入仓库的完整示例，您可以直接在编辑器里打开（`File → Open Project…`选择项目所
在的目录，Vulkan STG Designer会根据`project.vstg.json`的内容构建项目），您也可以使用以下指令完全脱离编辑器构建：

```sh
cd examples/StarterProject
./scripts/build.sh          # 如果您在Windows环境下构建，请使用scripts\build.bat
./scripts/run.sh            # 启动 Builds/debug/bin/starter_project
```

该示例项目并不携带引擎副本，项目的 `cmake/ProjectDefaults.cmake` 指向的是上三层目录里的 `engine/`。用编辑器新建项目时如
果勾选了 打包引擎源码 ，工具链会将引擎复制到项目的 `vendor/VulkanSTG_Engine/` 目录下，该选项可允许用户将项目拷贝到其他编
辑器下编辑和独立构建。无论哪种方式，生成项目的 `CMakeLists.txt` 都接受 `-DVSTG_ENGINE_DIR=/path/to/engine` 覆盖引擎位置。

### 2.8 常见问题

| 现象                                                                | 原因与解决方案                                                                                                                               |
|---------------------------------------------------------------------|----------------------------------------------------------------------------------------------------------------------------------------------|
| 配置时抛出 `engine/ is empty: the git submodule is not checked out` | 子模块未被拉取，执行 `git submodule update --init --recursive` 可快速解决                                                                    |
| 配置时无法找到 Qt6                                                  | Qt 6 未正确安装 或 `CMAKE_PREFIX_PATH` 未指向正确的位置。在macOS上可执行 `brew install qt` 并 `-DCMAKE_PREFIX_PATH=$(brew --prefix qt)`      |
| 无法找到 Vulkan 头文件                                              | 安装 Vulkan SDK / `vulkan-headers`。如果您使用的是 macOS ，可以执行 `brew install vulkan-headers molten-vk` 安装Vulkan和MoltenVK             |
| 启动后画布显示 Vulkan 不可用                                        | Vulkan loader 缺失或路径错误。请检查 `QT_VULKAN_LIB` 是否指向 `libvulkan.1.dylib` 或 `libvulkan.1.lib`。其余功能仍然可用，编辑器不会发生崩溃 |
| 构建成功但运行提示找不到 Qt 库                                      | 运行时动态库搜索路径存在问题。在 Windows 上构建会自动部署 Qt DLL，其他平台确认 Qt 在动态库路径中                                             |
| `ctest` 找不到测试                                                  | 配置时传了 `-DVSTG_DESIGNER_BUILD_TESTS=OFF`，或没有构建测试目标                                                                             |
| 中文界面正常但部分文字仍是英文                                      | 该字符串尚未翻译，跑 `python3 scripts/extract_i18n.py --check` 能看到缺失项                                                                  |

## 3. 零基础预备知识（按需阅读）

### 3.1 C++ 17 Standard

此处默认读者已经掌握C++的基本语法，如果您只掌握C或Java其中一者，解读以下代码也并不会太过困难。

**命名空间（namespace）**用于避免冲突。本仓库大量使用了 C++ 17 的嵌套写法：

```C++
namespace vstg::designer      // 等价于 namespace vstg { namespace designer { ... } }
{
    class CanvasManager;     // 声明函数接口
} // namespace vstg::designer
```

此处的 `vstg::designer::CanvasManager` 是 命名空间 vstg 下的命名空间 designer 下的 CanvasManager 。
您可以将`vstg::data::Stage`理解为「引擎数据层里的 Stage 结构体」。

**类、继承与覆写 (`override`)**。C++ 标准允许类在头文件 ( `.h / .hpp`)中声明并在 `.cpp` 中实现，多态通过虚函数
（`virtual`）实现。本项目定义了一个模块接口`EditorModule`，编辑模块均继承此：

```C++
class EditorModule : public QObject
{
    Q_OBJECT
    public:
        explicit EditorModule(QObject *parent = nullptr) : QObject(parent) {}
        ~EditorModule() override = default;

    // 纯虚函数：子类必须实现
    [[nodiscard]] virtual QString id() const = 0; // "stage", "danmaku", ...
    virtual void initialize(EditorContext &context) = 0;
    // …
    virtual PreviewScene *previewScene() { return nullptr; }
};
```

`override` 表示该函数重写父类的虚函数，签名错误时编译器输出错误。`[[nodiscard]]` 用于声明该函数必须有返回值。`= 0` 为纯
虚函数（仅声明，细节必须由子类实现），`= default` 表示用编译器生成的默认实现。

**`enum class`（强类型枚举）**将一组常量限制在类型内，该方式不会发生意外和整数混用。如内容文档类型的定义
（`engine/include/vstg/data/ContentDatabase.hpp`）：

```C++
enum class DocumentType
{
    Manifest,
    Project,
    Character,
    Pattern,
    Stage,
    // …（共 17 种）
    SpellCard,
    GameConfig,
};
```

因此 `DocumentType::Stage` 合法，而不会出现 `Stage` 与其他整数混淆的问题。

**RAII 与智能指针**：C++ 并没有垃圾回收机制，对象何时释放由代码决定。RAII 即使用对象的生命周期管理资源，在构造时获取并在
析构时释放。`std::unique_ptr` 是只能有一个所有者的指针，离开作用域会自动被 delete。
`DesignerApplication` 用 `std::unique_ptr` 持有所有服务：

```C++
std::unique_ptr<EditorSettings> settings_;
std::unique_ptr<LanguageManager> i18n_;
std::unique_ptr<Project> project_;
// …
```

**Lambda 与 `std::function`**：lambda 是匿名函数。Qt 信号槽经常使用 lambda （见 3.3），而 `EditorContext` 使用
`std::function` 保存回调：

```C++
std::function<void(const QString &)> status;   // 显示一行状态信息
std::function<void(const QString & title, const QString & message)> error; // 弹错误框
```

**`std::filesystem`** 是 C++ 17 的标准文件系统库，在本项目中用于实现路径拼接、读写和目录遍历：

```C++
std::filesystem::path fsPath(const QString &path) { return std::filesystem::path(path.toStdString()); }
QString qPath(const std::filesystem::path &path) { return QString::fromStdString(path.string()); }
```

**其他会反复出现的写法**：`auto`（自动类型）、`nullptr`（空指针，等价于C中的NULL）、`std::string` 与 `QString` 两种字符
串并存（前者用于引擎/工具链，后者用于 Qt 界面）、`#pragma once`（头文件只包含一次的防重定义指令）、`if constexpr`（编译
期分支，测试框架 `TestHarness.hpp`用它把不同类型的值转成字符串）。

### 3.2 编译、链接与 CMake

C++ 程序从源码到运行需要经过三步：

1. **预处理**：展开 `#include` 和宏；
2. **编译**：将每个 `.cpp` 单独翻译成目标文件（`.o`/`.obj`）；
3. **链接**：将目标文件与库（Qt、Vulkan、引擎）合成可执行文件或动态库。

通常地，在C++项目中，头文件 `h` / `.hpp` 负责声明接口，`.cpp` 负责细节到实现，该模式可以高效避免多个 `.cpp` 共享同一份声
明。 如果您的程序在编译时发生了 **链接错误 `undefined reference`** ，这通常说明您在头文件中声明了接口但编译器并没有找到
该接口对应的实现，此时应该检查对应的库是否已经被正确链接或您的代码中是否已经给出对应的实现。

**CMake** 是管理这些步骤的工具。 `CMakeLists.txt` 用于向编译器描述目标及其源文件构成与链接的库，CMake 生成 Ninja /
Makefile 等构建文件后再由 Ninja 调用编译器。本仓库顶层 `CMakeLists.txt` 的核心声明如下：

```cmake
project(VulkanSTG_Designer VERSION ${VSTG_DESIGNER_VERSION_NUMERIC} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
```

几个重要概念：

| 概念                           | 含义                                 | 在本仓库的例子                                                                   |
|--------------------------------|--------------------------------------|----------------------------------------------------------------------------------|
| **目标（target）**             | 一个可执行文件或库                   | `vstg_designer`、`vstg::engine`、`vstg::toolchains`、`vstg`                      |
| `add_subdirectory()`           | 将子目录作为独立的 CMake 工程纳入    | `add_subdirectory(engine EXCLUDE_FROM_ALL)`                                      |
| `find_package()`               | 在系统的环境变量中寻找里已安装的依赖 | `find_package(Qt6 6.5 REQUIRED COMPONENTS ...)`、`find_package(Vulkan REQUIRED)` |
| `target_link_libraries()`      | 声明目标链接的库                     | `vstg_designer` 链接 `Qt6::Widgets`、`vstg::engine`、`Vulkan::Vulkan`            |
| `target_compile_definitions()` | 给目标添加编译宏                     | `VSTG_DESIGNER_VERSION="Release 26.12.102"`                                      |
| **构建类型**                   | Debug/Release/RelWithDebInfo 等      | `CMakePresets.json` 中的 `release` 预设使用 `RelWithDebInfo`                     |

本仓库的三个 CMake 工程通过 `add_subdirectory` 组合，最终形成的目标依赖关系是：

```文本
vstg_designer (可执行) ──► vstg::engine (库) ──► 引擎内部 static 库
        │                └► vstg::toolchains (库)
        └──► Qt6::Core/Gui/Widgets/Concurrent/Svg、Vulkan::Vulkan
vstg (CLI 可执行) ──► vstg::toolchains
vstg_engine_demo、vstg_tests ──► vstg::engine
```

此处的 `engine/` 和 `toolchain/` 以子项目的方式加入，因此这两个库可以独立完成构建。

### 3.3 Qt 6 对象模型

**（1）`QObject` 与父子所有权。** Qt 的对象可以指定父对象。父对象析构时会自动删除所有子对象，该设计可以显著减少需要手动
delete的情况。例如 `DesignerApplication::initialize()` 创建主窗口和服务：

```C++
window_ = new MainWindow(*this);
window_->initialize();
modules_->initializeAll(context_);
window_->finalizeModules();
launcher_ = new LauncherWindow(*this);
```

[//]: # (_INDEX_ 2026.12.05 19:13：50)

 `MainWindow` 的构造参数 `*this` 即父对象。另一个约定是模块创建的停靠面板以主窗口为父，由主窗口在切换模块时重新挂载，详
 见 5.6 。

**（2）信号槽（signal/slot）与 `Q_OBJECT`。** 信号是「发生了某件事」的广播，槽是「收到后执行的函数」。类里写 `Q_OBJECT` 
宏后，Qt 的 moc（元对象编译器）会生成信号槽所需的额外代码。连接方式如下（真实代码）：

```C++
QObject::connect(i18n_.get(), &LanguageManager::localeChanged, this,
                 [this](const QString &locale)
                 {
                     settings_->setLanguage(locale);
                     settings_->save();
                     emit languageChanged(locale);
                     retranslate();
                 });
```

读法：当 `LanguageManager` 发出 `localeChanged` 信号时，执行后面这段 lambda。Qt 5 起的「函数指针语法」让连接在编译期就能检查参数类型，比老式字符串写法安全。

**（3）`QWidget` 与 `QWindow` 的区别。** `QWidget` 是普通界面控件（面板、按钮、对话框），由 Qt 绘制；`QWindow` 是原生窗口，可以交给
Vulkan 直接渲染。本仓库的中央画布就是一个 `QWindow`（`CanvasWindow`），通过 `QWidget::createWindowContainer()`
嵌进主窗口——这是「唯一渲染游戏画面的地方」。其他所有面板都是 `QWidget`。

**（4）常用工具类。** `QAction` 表示一个可触发命令（菜单项、工具栏按钮都复用它）；`QUndoStack` 管理撤销/重做；`QTimer`
定时触发（画布渲染时钟就是它）；`QJsonDocument`/`QJsonObject` 读写 JSON；`QProcess` 启动外部程序（构建游戏时用）；`qrc`
资源系统把语言目录、主题、图标编进可执行文件。

**（5）`tr()` 与翻译。** Qt 的 `tr("...")` 是翻译入口。本仓库的 `LanguageManager` 装了一个自定义 `QTranslator`，所以源码里所有
`tr("英文原文")` 都会查语言目录并换成当前语言；同时框架层提供 `i18n->tr("key", "English fallback")` 显式写法。两种写法的目录键都是
**英文源文本**，这样翻译者每个字符串只需要一条记录。

### 3.4 最小 Vulkan 概念

Vulkan 是跨平台的底层图形 API。你不需要会写 Vulkan 才能读本仓库，因为真正复杂的部分封在 `engine/` 的 `Renderer2D`
里。但下面这些词会反复出现：

| 概念                     | 一句话解释                                 | 在本仓库的对应物                           |
|--------------------------|--------------------------------------------|--------------------------------------------|
| instance                 | 与 Vulkan 驱动建立会话的入口               | Qt 的 `QVulkanInstance`（Qt 创建并拥有）   |
| physical device / device | 选中的显卡与逻辑设备                       | 引擎 `Renderer2D` 内部创建                 |
| queue                    | 向 GPU 提交命令的通道                      | 渲染与呈现队列，引擎管理                   |
| surface                  | 可绘制窗口的抽象句柄                       | `QVulkanInstance::surfaceForWindow()` 生成 |
| swapchain                | 一组轮流显示到屏幕的图像（缓冲队列）       | 引擎管理，随窗口尺寸重建                   |
| render pass              | 一次渲染的流程描述（先清屏、再画、再呈现） | 引擎内部固定配置                           |
| pipeline                 | 渲染状态 + 着色器的组合                    | 引擎内建的 2D 精灵管线                     |
| command buffer           | 记录 GPU 命令的列表                        | 每帧重新录制                               |
| fence / semaphore        | CPU-GPU 同步原语                           | 帧间同步                                   |

对本指南最重要的一条分工是： **Qt 负责 `VkInstance` 和 `VkSurfaceKHR`，引擎负责其余一切**（
`vstg::gfx::ExternalVulkanContext` 接收 Qt 的句柄，引擎只创建自己的 device、swapchain、管线）。所以编辑器模块里永远看不到
Vulkan 类型；万一 Vulkan 不可用，画布退化为一行诊断文字，编辑器其他部分照常工作。

### 3.5 JSON 内容模型（schema v2）

游戏内容全部是 JSON：关卡、弹幕、界面、剧情、音频……都放在项目的 `Content/` 目录下，每种文档有固定目录和固定结构，版本号字段是
`"formatVersion": 2`。下面是一个真实的关卡文档（节选，来自 `docs/PROJECT_FORMAT.md`）：

```json
{
  "formatVersion": 2,
  "id": "stage1",
  "name": {
    "en": "Night Forest"
  },
  "background": "bg_forest",
  "music": "bgm_stage1",
  "length": 5400,
  "playerSpawn": [
    480,
    640
  ],
  "events": [
    {
      "tick": 120,
      "type": "wave",
      "wave": {
        "sprite": "enemy_fairy",
        "pattern": "spiral_orbs",
        "count": 6,
        "spawnInterval": 30,
        "hp": 30,
        "path": "left_to_right"
      }
    }
  ]
}
```

读这份 JSON 要掌握四条约定：

- **id 就是文件名**：`stages/stage1.json` 的 id 是 `stage1`，字符集 `[a-z0-9_-]+`。引用别的文档时写 id（
  `"background": "bg_forest"`），不写路径，所以项目可以整体搬走；
- **本地化文本**：需要显示给玩家的字段写成 `{"en": "...", "zh-CN": "..."}`，回退顺序是当前语言 → `en` → 第一个填写的语言；
- **单位**：时间用 tick（默认 60 tick = 1 秒），角度用度，坐标用 960×720 逻辑像素；
- **写盘确定性**：键排序、两空格缩进、先写临时文件再改名（原子写），所以版本管理里的 diff 稳定，生成的项目重新构建也稳定。

引擎的 `vstg::data::ContentDatabase` 是唯一的内容读写入口；编辑器把整个 `Content/` 加载进内存后编辑，由它负责保存。

### 3.6 Git 子模块

`engine/` 和 `toolchain/` 不是普通目录，而是 **git 子模块（submodule）**：主仓库只记住「这两个目录应该检出哪个外部仓库的哪个提交」，真正的文件在各自的独立仓库里（引擎是
VulkanSTG_Engine，工具链是 VulkanSTG_BuildToolchains）。仓库根目录的 `.gitmodules` 记录了路径与来源（下面的地址以省略号代替）：

```text
[submodule "engine"]
	path = engine
	url = …          # 引擎仓库：VulkanSTG_Engine
[submodule "toolchain"]
	path = toolchain
	url = …          # 工具链仓库：VulkanSTG_BuildToolchains
```

这样做的原因和好处：引擎、工具链可以独立开发、独立发版、被其他项目复用；Designer 只锁定「经过验证的版本」。代价是克隆后必须初始化子模块，否则那两个目录是空的：

```sh
git clone --recurse-submodules <url>     # 克隆时一并拉取
git submodule update --init --recursive  # 已经克隆后补拉
```

日常开发中，如果你只改 `designer/`，完全不用关心子模块；只有当引擎或工具链升级时才需要进入子模块更新提交，再回到主仓库提交「新的子模块版本」。这也是为什么生成的项目可以选择把引擎
**复制**到自己的 `vendor/VulkanSTG_Engine/`——那样项目就不依赖子模块也能构建。

**小结**

- C++17 层面重点掌握：命名空间嵌套、虚函数与 `override`、`enum class`、`unique_ptr`、lambda/`std::function`、
  `std::filesystem`。
- CMake 只需要会读目标、源文件、链接库和 `add_subdirectory`/`find_package`。
- Qt 的关键是 QObject 父子所有权、信号槽、QWidget/QWindow 区别和 `tr()` 翻译。
- Vulkan 细节在引擎里；记住「Qt 管 instance/surface，引擎管其余」即可。
- 内容是 schema v2 的 JSON：id 引用、LocalizedText、tick、确定性原子写入。
- 子模块让引擎/工具链保持独立仓库，克隆后记得 `git submodule update --init --recursive`。

## 4. 目录地图

这一章是一张「地图」：先看仓库整体，再逐层展开每个目录放什么、由谁负责、入口文件是谁。你不需要记住全部路径，只需要在听到「某个功能在哪里实现」时知道往哪一层找。本指南中的路径默认相对于
Designer 仓库根目录（即 `VulkanSTG_Designer/`），只有讲到 engine/toolchain 内部时才用它们各自仓库的路径。

### 4.1 顶层目录

```text
VulkanSTG_Designer/
├── CMakeLists.txt       顶层工程：定义版本与选项，拉入 engine/toolchain，编译 designer
├── CMakePresets.json    debug/release 及 macOS Homebrew Qt 预设
├── README.md            产品说明与快速开始
├── LICENSE              MIT
├── .gitmodules          engine/ 与 toolchain/ 子模块的来源
├── designer/            Qt 6 编辑器应用（本指南第 6 章逐文件讲解）
├── engine/              游戏引擎（子模块；有自己的指南）
├── toolchain/           构建工具链（子模块；有自己的指南）
├── docs/                架构、操作手册、项目格式、关于页、截图
├── scripts/             构建/运行/测试脚本与 i18n、图标工具
├── examples/            生成好的示例项目（StarterProject）
└── templates/           项目模板说明（模板内容由工具链生成）
```

顶层目录里没有「业务代码」：真正的代码全在 `designer/`、`engine/`、`toolchain/` 三个子目录。顶层文件只负责组合它们。

### 4.2 `designer/`：Qt 应用的分层

| 目录                        | 放什么                                             | 关键文件                                                                                                                                                                                                                                 |
|-----------------------------|----------------------------------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `designer/app/`             | 应用外壳：程序入口、会话、主窗口、启动器、公共动作 | `main.cpp`、`DesignerApplication.*`、`MainWindow.*`、`LauncherWindow.*`、`CanvasGlyphs.hpp`                                                                                                                                              |
| `designer/app/dialogs/`     | 所有对话框与帮助页面                               | `NewProjectDialog.*`、`SettingsDialog.*`、`SettingsPanel.*`、`HelpCenter.*`、`MarkdownDocument.*`、`ResolutionTestDialog.*`、`ShortcutEditorDialog.*`、`ShortcutCheatSheetDialog.*`、`AboutContent.*`、`AboutDialog.*`、`ManualDialog.*` |
| `designer/app/panels/`      | 三个常驻停靠面板                                   | `ProjectPanel.*`（项目/资源树）、`LogPanel.*`（构建日志）、`ValidationPanel.*`（校验结果）                                                                                                                                               |
| `designer/framework/`       | 与具体功能无关的编辑器基础设施（见 §4.3）          | 12 个子目录，全部是「框架」而非「功能」                                                                                                                                                                                                  |
| `designer/platform/vulkan/` | Qt 与 Vulkan 的桥：唯一渲染窗口                    | `CanvasWindow.hpp/.cpp`                                                                                                                                                                                                                  |
| `designer/modules/`         | 十个功能编辑器（见 §4.4）                          | 每个模块一个子目录，加一个 `BuiltinModules.cpp` 注册表                                                                                                                                                                                   |
| `designer/resources/`       | 编译进二进制的资源                                 | `i18n/*.json`（五种语言）、`themes/dark.qss`、`light.qss`、`icons/*.svg`、`app.rc.in`                                                                                                                                                    |
| `designer/tests/`           | 框架层单元测试                                     | `TestHarness.hpp`、`TestMain.cpp` 及 8 个测试源文件                                                                                                                                                                                      |
| `designer/MODULE_GUIDE.md`  | 写新模块的契约文档                                 | 模块开发必读                                                                                                                                                                                                                             |

这里有一个重要的分层思想：`framework/` 只包含「任何编辑器都可能用到」的能力（文档管理、画布托管、i18n、设置、快捷键、主题、校验、通用控件），而
`modules/` 只包含「某个具体编辑器」的逻辑。新功能如果只服务一个模块，就放在模块目录；如果两个以上模块需要，就下沉到
`framework/`。

### 4.3 `framework/` 的十二个子系统

| 子目录        | 职责                                                                          | 代表类型/文件                                                                                  |
|---------------|-------------------------------------------------------------------------------|------------------------------------------------------------------------------------------------|
| `assets/`     | 资产索引：按类别收集内容文档与二进制资源，提供本地化显示名、引用/使用情况查询 | `AssetDatabase`                                                                                |
| `canvas/`     | 单画布托管：显示设置、分辨率模拟、播放控制、预览场景接口与几何换算            | `CanvasManager`、`PreviewScene.hpp`、`CanvasGeometry.hpp`                                      |
| `documents/`  | 打开文档的全局登记：当前文档、脏标记、保存/全部保存                           | `DocumentManager`、`OpenDocument`                                                              |
| `i18n/`       | 运行时多语言：JSON 语言目录、回退顺序、`QTranslator` 桥                       | `LanguageManager`                                                                              |
| `mathexpr/`   | 安全数学表达式语言：词法/语法分析、求值、LaTeX 降级、编译成 C++               | `Expression.*`                                                                                 |
| `module/`     | 模块契约与注册表、激活与文档路由                                              | `EditorModule.hpp`、`ModuleRegistry.*`、`BuiltinModules.hpp`                                   |
| `project/`    | 项目生命周期：清单、内容加载、保存、导入、构建运行、文件夹安全删除            | `Project`、`ProjectFolder`、`BuildRunner`                                                      |
| `settings/`   | 用户偏好持久化（JSON 存于应用配置目录）                                       | `EditorSettings`                                                                               |
| `shortcuts/`  | 命令与快捷键的唯一来源：默认值、用户覆盖、冲突检测、恢复默认                  | `ShortcutManager`、`ShortcutSpec`                                                              |
| `theme/`      | 深色/浅色主题与自绘控件调色板                                                 | `ThemeManager`                                                                                 |
| `validation/` | 调用工具链内容校验器并转成界面可显示的问题列表                                | `ValidationService`、`ValidationIssue`                                                         |
| `widgets/`    | 可复用控件：属性表、时间轴、颜色按钮、二维向量输入、路径操作                  | `PropertyGrid`、`TimelineWidget`、`TimelineModel`、`ColorButton`、`Vector2Edit`、`PathActions` |

### 4.4 `modules/`：十个功能编辑器

| 目录          | 模块          | 典型文件构成                                                                                                                                                                                                             |
|---------------|---------------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `stage/`      | 关卡编辑器    | `StageModule.*`（模块）、`StageInspector.*`（右侧属性）、`StageTimeline.*`（时间轴）、`StagePreviewScene.*`（画布预览）、`StageEventEditor.*`、`StageCommands.*`（撤销命令）、`StageValidation.*`、`StageContentQuery.*` |
| `danmaku/`    | 弹幕编辑器    | `DanmakuModule.*`、`DanmakuInspector.*`、`DanmakuEmitterEditor.*`、`EmitterTimeline.*`、`DanmakuPreviewScene.*`、`DanmakuSupport.hpp`                                                                                    |
| `bullet/`     | 子弹设计器    | `BulletModule.*`、`MathMotionEditor.*`、`CurvePlot.*`、`ShapeEditor.*`、`LaserEditor.*`、`AdvancedBulletEditor.*`、`SpellCardEditor.*`、`BulletPreviewScene.*`                                                           |
| `screens/`    | 界面/启动画面 | `ScreensModule.*`、`ScreensInspector.*`、`ScreenElementPanel.*`、`ScreenPreviewScene.*`、`NarrativeWidgets.*`                                                                                                            |
| `story/`      | 剧情与结局    | `StoryModule.*`、`StoryStructurePanel.*`、`StoryFlowWidget.*`、`StoryNodeInspector.*`、`StoryEndingsEditor.*`、`StoryPreviewScene.*`                                                                                     |
| `character/`  | 角色与立绘    | `CharacterModule.*`、`CharacterInspector.*`、`PortraitEditor.*`、`CharacterPreviewScene.*`                                                                                                                               |
| `background/` | 滚动背景      | `BackgroundModule.*`、`BackgroundInspector.*`、`BackgroundPreviewScene.*`、`BackgroundSupport.*`                                                                                                                         |
| `audio/`      | 音频库        | `AudioModule.*`、`AudioInspector.*`、`AudioAuditioner.*`、`AudioPreviewScene.*`、`AudioTagEditor.*`                                                                                                                      |
| `fonts/`      | 游戏字体      | `FontsModule.*`、`FontsInspector.*`、`FontPreviewScene.*`、`FontsSupport.*`                                                                                                                                              |
| `config/`     | 游戏配置      | `ConfigModule.*`、`ConfigInspector.*`、`ScreenLayoutEditor.*`、`KeyBindingTable.*`、`ResolutionPresetTable.*`、`BgmStyleTable.*`、`ConfigPreviewScene.*`                                                                 |

可以看到一个稳定的命名模式：`XxxModule` 是契约实现，`XxxInspector` 是右侧属性面板，`XxxPreviewScene` 是画布场景，
`XxxSupport`/`XxxValidation` 是共享辅助逻辑。掌握这个模式后，进入任何一个模块目录都能快速定位入口。

### 4.5 `engine/` 与 `toolchain/`：本指南只记住入口

这两个子项目各有自己的代码导读，本指南不重复讲解。但读 Designer 代码时你会频繁遇到它们的名字，所以记住入口即可：

| 你可能遇到的引擎文件                                                                   | 作用                                                                                                       |
|----------------------------------------------------------------------------------------|------------------------------------------------------------------------------------------------------------|
| `engine/include/vstg/data/ContentDatabase.hpp` / `Types.hpp`                           | 内容模型与 JSON 读写接口（schema v2 的所有结构体）                                                         |
| `engine/include/vstg/preview/Previews.hpp` / `DanmakuPreview.hpp`                      | 编辑器预览用的引擎类（`StagePreview`、`ScreenPreview`、`StoryPreview`、`BulletPreview`、`DanmakuPreview`） |
| `engine/include/vstg/gfx/Renderer.hpp` / `Font.hpp`                                    | `Renderer2D`（精灵批处理渲染器）、`AssetManager`（纹理缓存）、`FontLibrary`（字体）                        |
| `engine/include/vstg/app/Application.hpp`                                              | 生成游戏使用的 GLFW 宿主与固定步长主循环                                                                   |
| `engine/include/vstg/stg/Simulation.hpp`、`audio/AudioEngine.hpp`、`replay/Replay.hpp` | 模拟、音频、回放                                                                                           |

| 你可能遇到的工具链文件                                                                      | 作用                                                                              |
|---------------------------------------------------------------------------------------------|-----------------------------------------------------------------------------------|
| `toolchain/include/vstg/toolchains/project_generator.hpp`                                   | 新建项目：`generateProject()` 与 `ProjectGenerator`                               |
| `toolchain/include/vstg/toolchains/content_validator.hpp`                                   | 内容校验：校验器与诊断列表                                                        |
| `toolchain/include/vstg/toolchains/pack_file.hpp`、`replay_file.hpp`、`shader_compiler.hpp` | 打包、回放、着色器编译                                                            |
| `toolchain/src/main.cpp`                                                                    | `vstg` 命令行入口（`init`/`validate`/`pack`/`replay`/`shader`/`crc32`/`version`） |

### 4.6 辅助目录与代码规模

`docs/` 是四份参考文档（架构、操作手册、项目格式、升级说明）加截图；`scripts/` 是构建/运行/测试脚本、`extract_i18n.py`
（从源码提取英文源字符串生成语言目录）和 `make_app_icon.py`（生成应用图标）；`examples/StarterProject` 是生成好的示例项目；
`templates/` 只有一份说明，真正的模板内容由工具链的生成器代码提供。

代码规模（按 `.cpp` + `.hpp` 行数统计，帮助你对各部分体量有直觉）：

| 部分                                  | 行数（约） | 说明                               |
|---------------------------------------|------------|------------------------------------|
| `designer/modules/`                   | 34,000     | 十个功能编辑器，是仓库里最大的部分 |
| `designer/app/`                       | 10,200     | 外壳、对话框、面板                 |
| `designer/framework/`                 | 10,000     | 编辑器基础设施                     |
| `designer/platform/`                  | 700        | 画布窗口，唯一接触 Vulkan 的地方   |
| `designer/tests/`                     | 3,500      | 框架测试                           |
| **designer 合计**                     | **58,400** | 本指南第 6 章讲解的范围            |
| `engine/include` + `engine/src`       | 21,800     | 引擎（另有约 7,600 行测试）        |
| `toolchain/include` + `toolchain/src` | 13,500     | 工具链（另有约 2,300 行测试）      |

### 4.7 命名与路径约定

- 文件名用大驼峰（`MainWindow.cpp`），目录名用小写（`framework/canvas/`）；
- 每个模块目录遵循 §4.4 的模式，模块以 `XxxModule` 结尾；
- 头文件用 `#pragma once`，没有 `.h` 老式头文件；
- 本指南中的路径 **一律相对于 Designer 仓库根目录**，例如 `designer/framework/canvas/CanvasManager.hpp`
  ；引擎与工具链的指南使用它们各自的根目录；
- 文档里提到的「内容路径」如 `Content/stages/stage1.json`，指的是 **项目**（不是本仓库）里的内容目录。

**小结**

- 顶层只有工程与文档，代码分在 `designer/`、`engine/`、`toolchain/` 三处。
- `designer/framework/` 是可复用基础设施，`designer/modules/` 是十个功能编辑器，二者边界清晰。
- 模块目录有稳定的命名模式：`Module` / `Inspector` / `Timeline` / `PreviewScene` / `Support`。
- 引擎与工具链只需记住入口头文件，细节看各自的指南。
- 规模上，模块代码占 designer 的一半以上；读代码时先框架后模块效率最高。

## 5. 总体架构与数据流

前四章解决了「是什么」和「在哪里」。这一章回答「怎么协作」：一次点击从窗口事件出发，经过哪些对象，最后如何变成画布上的一帧、磁盘上的一个
JSON 文件，或者一个跑起来的游戏。这是全书最重要的一章，第 6 章的每个文件、第 7 章的每条流程都建立在这里的模型上。

### 5.1 分层与依赖方向

```text
┌───────────────────────────────────────────────────────────────┐
│ designer/   Qt 6 应用                                          │
│   app/        外壳：会话、启动器、主窗口、对话框                 │
│   framework/  基础设施：文档、画布、项目、i18n、设置、模块系统    │
│   modules/    十个功能编辑器（只依赖 framework 的公共接口）       │
│   platform/vulkan/  Qt ↔ Vulkan 桥（唯一渲染窗口）              │
└───────────────┬───────────────────────────┬───────────────────┘
                │ 链接                       │ 链接
        ┌───────▼────────┐          ┌───────▼────────────┐
        │ engine/        │          │ toolchain/         │
        │ 模拟/渲染/内容  │          │ 校验/生成/打包/回放 │
        └───────┬────────┘          └───────┬────────────┘
                │                           │
                └────────► C++17 标准库 ◄───┘
```

三条规则贯穿全部代码：

1. **引擎不知道 Qt 存在**。`engine/` 的公共头文件里没有任何 `QString`、`QWidget`、`QObject`；它用 `std::string`、
   `std::filesystem` 和自己的数据类型。这让引擎可以被独立游戏、测试和工具复用。
2. **工具链不知道界面存在**。它只依赖标准库和 `nlohmann/json`，所以既能作为库被 Designer 链接，也能编译成独立的 `vstg`
   命令行工具。
3. **界面知道两者存在，但只在边界处使用**。Designer 用适配代码把 `std::string` 转成 `QString`
   、把引擎错误转成对话框文本，其余地方保持类型隔离。这个边界在 `framework/project/Project.cpp`、
   `framework/validation/ValidationService.cpp` 等文件里最清楚。

### 5.2 应用外壳与会话：启动器加主窗口

整个应用只有一个「总管家」：`designer/app/DesignerApplication`。它拥有全部服务、启动器和主窗口，负责决定一次运行从哪里开始、项目怎么打开、退出时按什么顺序收尾。
`main.cpp` 只做四件事：创建 `QApplication`、设置程序名/版本/图标、创建 `DesignerApplication`、进入事件循环（`app.exec()`）。

`DesignerApplication::initialize()` 的创建顺序值得记住（它同时解释了对象所有权）：

1. 准备 Vulkan 环境（macOS 上定位 MoltenVK 的 loader）；
2. 创建 `MainWindow`（ **隐藏创建**），主窗口再创建唯一的 Vulkan 画布和所有停靠面板；
3. 让 `ModuleRegistry` 用共享的 `EditorContext` 初始化十个模块；
4. 创建 `LauncherWindow`（启动器）；
5. 连接语言/主题/项目打开等全局信号。

然后 `start()` 决定首屏显示什么。规则是「启动器为主、会话恢复为例外」：

```text
 启动
   │  shouldRestoreLastProject()?
   │  = openLastProject && lastProjectWasOpen && project.vstg.json 可读
   ├─ 是 ──► 直接打开上次的项目 ──► 主窗口
   └─ 否 ──► 启动器（Projects / Settings / About）
                 │ 新建 / 打开项目
                 ▼
               主窗口 ──「关闭项目」──► 启动器
```

这条规则对应 `EditorSettings` 里持久化的两个值：启动偏好 `general.openLastProject`（默认「恢复上次项目」）和会话标志
`files.lastProjectWasOpen`。只有两者都为真、并且项目的 `project.vstg.json`
仍然存在时，才直接恢复项目；否则显示启动器。项目被移动或删除时静默退回启动器，不弹错误框。每个「打开/新建项目」的路径都会把会话标志置为
true；「关闭项目」置为 false；退出前也会在销毁项目之前写盘，所以下次启动知道该恢复还是该显示启动器。

这种「启动器 + 主窗口」的双窗口结构类似 JetBrains IDE。两者轮流显示，所以 `main.cpp` 里要设置
`app.setQuitOnLastWindowClosed(false)`——否则隐藏启动器的那一瞬间，Qt 会认为「最后一个窗口关了」而退出程序。退出是由
`DesignerApplication::requestQuit()` 显式发起的。

启动器本身（`LauncherWindow`）是 960×640、3:2 的固定尺寸窗口：左侧是 Projects / Settings / About 三个图标页，右侧是
`QStackedWidget`。三个页面共享主窗口的能力：Settings 页内嵌的 `SettingsPanel` 与主窗口「工具 → 设置」对话框是同一份面板代码；About
页的 `HelpCenter` 与「帮助 → 操作手册」共用 Markdown 渲染和 `AboutContent`
。项目页的最近项目行支持搜索、三点菜单（打开、在文件管理器中显示、复制路径、重命名、从最近移除、删除项目文件夹）。

### 5.3 共享服务与 `EditorContext`

`DesignerApplication` 用 `std::unique_ptr` 持有十一个服务，每个服务只负责一件事：

| 服务                | 职责                                                                             |
|---------------------|----------------------------------------------------------------------------------|
| `EditorSettings`    | 用户偏好的 JSON 持久化（语言、主题、最近项目、画布、构建、快捷键覆盖、会话标志） |
| `LanguageManager`   | 五种语言的 JSON 目录、运行时切换、`QTranslator` 桥                               |
| `ThemeManager`      | 深色/浅色主题、调色板、SVG 勾选标记                                              |
| `ShortcutManager`   | 所有命令的注册、默认快捷键、用户覆盖、冲突检测、恢复默认                         |
| `CanvasManager`     | 唯一画布的托管者：创建窗口、切换场景、播放控制、分辨率模拟                       |
| `Project`           | 当前项目：清单、`ContentDatabase`、保存、导入、资源路径                          |
| `AssetDatabase`     | 资产分类索引、本地化显示名、引用/使用查询                                        |
| `DocumentManager`   | 打开文档的全局列表、活动文档、脏标记、保存全部                                   |
| `ModuleRegistry`    | 十个模块的注册、初始化、激活、文档路由、关闭                                     |
| `BuildRunner`       | 用 `QProcess` 驱动 CMake 配置/构建/运行，日志回流到界面                          |
| `ValidationService` | 调用工具链校验器，把诊断转成界面问题列表                                         |

模块不直接依赖 `DesignerApplication`，而是通过一个 **上下文结构体**拿到这些服务的指针：

```cpp
struct EditorContext
{
    QMainWindow *window{nullptr};
    Project *project{nullptr};
    AssetDatabase *assets{nullptr};
    CanvasManager *canvas{nullptr};
    DocumentManager *documents{nullptr};
    ShortcutManager *shortcuts{nullptr};
    LanguageManager *i18n{nullptr};
    // …
    std::function<void(const QString &)> status;   // 状态栏提示
    std::function<void(const QString & title, const QString & message)> error; // 错误框
    std::function<void(const QString & actionId)> executeAction; // 执行命令
};
```

这是很典型的「依赖注入」：模块只知道自己需要什么能力，不关心这些能力由谁创建。好处是模块可以单独测试，并且框架层调整实现时模块代码不用改。注意最后的三个
`std::function` 是 **回调**而不是指针——模块通过它们请求「显示一条状态」或「执行某个全局命令」，而不直接操作主窗口。

### 5.4 内容、文档与撤销：数据怎么流动

内容数据的生命周期可以概括成一条链：

```text
项目文件夹 Content/*.json
        │  加载（启动打开项目时一次性读入）
        ▼
engine::data::ContentDatabase（内存中的全部文档，唯一数据源）
        │  模块按 id 取指针并修改
        ▼
模块的编辑状态 + QUndoStack（撤销快照）
        │  保存时交给 Project → ContentDatabase
        ▼
原子写回 Content/*.json（临时文件 + rename，键排序、两空格缩进）
```

几个关键角色：

- **`ContentDatabase`** 是内存中的内容数据库，它把 `Content/` 下每种文档解析成强类型结构体（`Stage`、`Character`、
  `ScreenSpec`……），并按 `DocumentType` + id 索引。模块通过 `content.findStage(id)` 之类的函数拿到可修改的指针。
- **`Project`** 代表一个打开的项目文件夹。它持有 `ContentDatabase`，负责打开/关闭、清单读写、内容文档的创建/删除/重命名、资源导入，以及
  `saveContentDocument()` 等持久化入口。
- **`DocumentManager`** 不存数据，只记录「哪些文档在编辑器中打开、哪一个是活动文档、哪些有未保存修改」。主窗口的标题星号、
  `File → Save`/`Save All`、关闭时的未保存提示都读它。
- **`QUndoStack`** 是每个文档一份的撤销栈。本仓库采用「快照命令」：编辑前保存文档的完整副本，撤销时整体还原。这种方式对内含量级（一个关卡几百个事件）足够简单可靠。连续拖动（例如时间轴上拖事件）在拖动过程中只更新临时状态，
  **松开鼠标时才提交一次命令**，所以一次拖动只对应一步撤销。

还有一条纪律： **任何模块都不许自己写 JSON**。所有保存都经过 `Project`/`ContentDatabase`，这样原子写、字段顺序、schema
迁移、错误处理只有一处实现。修改结构（增删事件、改引用）之后，模块还要通知画布刷新（`canvas->refreshProject()`），让纹理和预览重新加载。

### 5.5 唯一画布：渲染、时钟与分辨率

这是整套架构里最硬的一条规则： **所有游戏像素只出现在主窗口中央的 Canvas 上**。它是这样实现的：

```text
QMainWindow
├── QMenuBar / QToolBar / QDockWidget 面板     （纯 Qt 控件，永不渲染游戏像素）
└── 中央控件 = CanvasManager::widget()
        └── QWidget::createWindowContainer(CanvasWindow : QWindow)
                ├── QVulkanInstance（Qt 拥有：VkInstance + VkSurfaceKHR）
                └── vstg::gfx::Renderer2D（引擎拥有：device、swapchain、管线、命令）
                      └── PreviewScene::draw(...)   ← 唯一绘制游戏画面的调用
```

分工如下：

- **Qt 侧**创建并拥有 `QVulkanInstance` 与 surface，负责把原生窗口嵌进 Qt 布局；
- **引擎侧**通过 `vstg::gfx::ExternalVulkanContext` 接收这些句柄，只创建自己的 device、swapchain、管线和命令对象，绝不销毁
  Qt 拥有的对象；
- **模块侧**从不接触 Vulkan：它实现 `PreviewScene` 接口，把绘制委托给引擎的预览类。`CanvasWindow` 在每帧的 `beginFrame()`/
  `endFrame()` 之间调用当前场景的 `draw()`。

模块的预览场景非常薄，典型实现（真实代码，来自 `designer/MODULE_GUIDE.md`）：

```cpp
class StagePreviewScene final : public PreviewScene {
    QString previewName() const override { return tr("stage"); }
    QSize logicalSize() const override { return QSize(config.logicalWidth, config.logicalHeight); }
    bool usesTimeline() const override { return true; }
    void seek(int tick) override { preview.seek(tick); }
    void advance(int tick) override { preview.advance(1); }
    void draw(vstg::gfx::Renderer2D& r, const PreviewServices& s, double interpolation) override {
        preview.draw(r, *s.assets, *s.fonts, options);
    }
};
```

`preview` 就是引擎的 `vstg::preview::StagePreview`。这样「编辑器里看到的」和「游戏里跑的」是同一套模拟、同一套渲染、同一套字体，做到所见即所得。

**两个时钟。** `CanvasWindow` 同时维护两个时间源，理解它们的区别就理解了预览为什么不抖：

| 时钟     | 谁驱动                         | 速率         | 用途                        |
|----------|--------------------------------|--------------|-----------------------------|
| 渲染时钟 | `QTimer`（约 16 ms）加垂直同步 | 显示器刷新率 | 呈现每一帧画面              |
| 模拟时钟 | 固定步长累加器                 | 严格 60 Hz   | 确定性的 STG 逻辑帧（tick） |

`PreviewScene::advance(tick)` 每个模拟 tick 调用一次；`seek(tick)` 必须能把场景 **确定性地重建**到任意
tick（时间轴拖动依赖它）。渲染时可以用插值系数让画面更平滑，但插值绝不影响游戏状态——这和生成的游戏完全一致。

**分辨率模拟。** 画布同时跟踪两个尺寸： **内容尺寸**（当前场景 `logicalSize()`，即作者绘制像素的坐标空间，可能因游戏画面布局而变成
1280×720）和 **模拟帧尺寸**（用户在画布标题条选的分辨率，如 1920×1080）。默认情况下模拟帧跟随内容尺寸，所以不产生任何缩放；一旦显式选择分辨率，
`CanvasManager::setSimulatedResolution()` 会锁定它，并通过 `framework/canvas/CanvasGeometry.hpp` 的
`computeContentTransform()` 计算「缩放 + 偏移」，把内容按 letterbox（等比留黑边）、stretch（拉伸）或 integer
scale（整数倍像素完美）放进模拟帧。渲染器对每个顶点应用这个变换，而鼠标拾取用它的逆变换，所以点击坐标始终对应内容坐标。

**画布上的直接操作。** 画布不只是播放器，还是编辑面：鼠标事件先被 `mapWindowToLogical()` 从窗口像素换算成逻辑坐标，再交给
`PreviewScene::onPointerPress/Move/Release/DoubleClick`
；场景用和绘制完全相同的几何做命中测试（关卡事件标记、界面元素矩形、剧情节点、立绘表情……），选中后同步时间轴和检查器。拖动过程中状态是临时的，松开时才提交撤销命令。

**Vulkan 不可用时**，`CanvasManager::initialize()` 返回 false，画布位置显示一段诊断文字，编辑器其他部分（菜单、面板、项目树）照常可用，不会崩溃，也不会偷偷开第二个渲染面。

**关闭时的顺序**（详见 §7.7）：先停渲染、摘掉场景，再销毁拥有场景的模块，最后销毁窗口并释放 `QVulkanInstance`
。这个顺序是修掉一个退出崩溃（访问已销毁的 `PreviewScene`）后固化下来的，是仓库里最重要的生命周期约定。

### 5.6 模块系统：一个契约，十个实现

十个编辑器都是 `EditorModule` 的子类，契约定义在 `designer/framework/module/EditorModule.hpp`。一个模块必须回答这些问题：

| 契约方法                                                                        | 回答的问题                                                     |
|---------------------------------------------------------------------------------|----------------------------------------------------------------|
| `id()`、`titleKey()`、`iconText()`、`order()`                                   | 身份、显示名、在切换栏中的位置                                 |
| `initialize(EditorContext&)`                                                    | 启动时构建自己的控件与动作（只调用一次）                       |
| `retranslate()`                                                                 | 语言切换时重建所有可见文字                                     |
| `documentTypes()`、`openDocument()`                                             | 该模块编辑哪些内容文档、如何按 id 打开                         |
| `inspectorWidget()`、`timelineWidget()`、`extraPanelWidget()`                   | 右侧属性面板、底部时间轴、额外面板（模块拥有，主窗口负责挂载） |
| `previewScene()`                                                                | 该模块的画布预览场景（可为空）                                 |
| `onActivated()` / `onDeactivated()` / `onProjectOpened()` / `onProjectClosed()` | 生命周期回调                                                   |
| `hasUnsavedChanges()`、`saveCurrentDocument()`、`currentDocumentName()`         | 未保存状态与保存入口                                           |

`ModuleRegistry` 在启动时 **静态注册**全部模块（`designer/modules/BuiltinModules.cpp` 是唯一的注册表），随后依次调用每个模块的
`initialize()`。激活时，主窗口把该模块的面板从「模块自己创建的隐藏控件」重新挂到停靠区，并切换画布场景；停用时反向操作。因为面板始终由模块拥有，主窗口不能删除它们。

一个模块的面板创建有一个容易踩的坑，仓库里专门写了规则：模块用主窗口作为父对象、 **懒创建**检查器/时间轴控件，只有被激活时才重新挂到
dock 栈里。如果打开项目时主窗口还隐藏着，Qt 会把「从未被显式隐藏」的子控件直接显示在窗口原点——于是所有非活动模块的面板会堆在菜单栏上。修复方法是
`MainWindow::hideInactiveModulePanels()`：打开项目后和窗口显示时，把所有未挂载的模块控件显式隐藏。新增模块或停靠面板必须遵守同样的规则。

**写一个新模块的步骤**（如果以后你想扩展）：

1. 在 `designer/modules/<名字>/` 新建 `XxxModule.hpp/.cpp`，继承 `EditorModule`，实现上面的纯虚函数；
2. 提供一个工厂函数 `std::unique_ptr<EditorModule> createXxxModule();`；
3. 在 `BuiltinModules.cpp` 的 `registerBuiltinModulesImpl()` 里注册；
4. 需要新内容类型时，先扩展引擎的 `DocumentType`/`Types.hpp`/`ContentDatabase`（这是跨项目改动）；
5. 所有界面字符串走 i18n（`retranslate()` 里重建），所有命令通过 `ShortcutManager::defineAction()` 注册；
6. 若模块有画布预览，实现 `PreviewScene` 并委托引擎预览类；若允许画布直接编辑，实现指针回调并复用引擎的命中测试（
   `pickEventAt` 等）。

### 5.7 两层国际化

本仓库的本地化分成互不干扰的两层，混淆它们是最常见的误解：

```text
第一层：编辑器界面语言（LanguageManager）
  en.json（英文源文本为键，由 scripts/extract_i18n.py 生成）
     │
     ├── LanguageManager::tr(key, fallback) ── 显式 key 写法
     └── LanguageManager::JsonTranslator : QTranslator ── 使所有 QObject::tr("English") 也生效
     ▼
  菜单 / 停靠面板 / 对话框 / 模块控件 / 画布叠加文字

第二层：游戏内容语言（LocalizedText）
  每个内容文档里的本地化字段：{"en": "...", "zh-CN": "...", ...}
     ▼
  引擎预览与生成的游戏按「当前语言 → en → 首个填写项」解析
```

第一层的键是 **英文源文本**（或稳定的点分 key，例如 `module.stage.title`
），所以源码里两种调用风格都能被翻译，翻译者每个字符串只维护一条记录。缺失时依次回退：当前目录 → 当前目录的英文 fallback →
英文目录 → 调用点传入的 fallback → key 本身。五种目录是 `en`、`zh-CN`、`zh-TW`、`ja`、`ko`，用
`python3 scripts/extract_i18n.py --check` 检查覆盖率，缺条目会让检查失败。

第二层由引擎的 `vstg::data::LocalizedText` 承担：名称、台词、标题等玩家可见文本都是「语言 → 字符串」的映射，在编辑器里逐语言编辑，保存进内容
JSON，预览和最终游戏按同一个回退顺序解析。内容 id、文件名、JSON 字段名永远不翻译。

### 5.8 线程模型

规则简单但必须遵守：

- **UI、渲染、模拟都在 GUI 主线程**。固定步长模拟足够便宜（数千子弹也远低于 1 ms），放在主线程能省掉大量同步，也保证确定性；
- **音频有自己的设备线程**（miniaudio 回调），`AudioEngine` 用互斥锁保护记账数据，淡入淡出由 GUI 线程的 `update(dt)` 推进；
- **未来如果有耗时任务**（缩略图解码、打包）要用 `QtConcurrent` 在后台做，再把结果回主线程；任何 Vulkan 对象都只能在 GUI
  线程访问。

### 5.9 关键不变量：读代码时的检查清单

架构文档最后列了一份不变量清单，读第 6 章时可以把它当作检查表：

1. 游戏像素不出现在 `designer/platform/vulkan/CanvasWindow.cpp` 之外；
2. `engine/` 不包含 Qt 头文件、不包含 UI 代码；
3. `Content/` 里的引用一律用 id，不用绝对路径；
4. 所有保存都经过 `ContentDatabase`，模块不手写 JSON；
5. 每个用户可见字符串都有英文 fallback 和目录条目；
6. 每个用户动作都有 `ShortcutManager` 命令 id（可自定义、可显示）；
7. `PreviewScene::seek()` 是确定性的，渲染不修改模拟状态；
8. 构建保持警告干净（`-Wall -Wextra -Wpedantic`），测试保持绿色；
9. 画布命中测试与引擎预览绘制使用同一套几何，拖动一次只产生一步撤销；
10. 依赖布局的代码只读 `data::layoutMetrics()`，不写死 960×720；
11. 启动遵循启动器/会话规则，关闭时按 §5.5 的顺序拆卸。

**小结**

- `DesignerApplication` 拥有全部服务、启动器和主窗口；`main.cpp` 只是入口。
- 启动首屏由「恢复上次项目」偏好与会话标志共同决定，双窗口轮流显示。
- 模块通过 `EditorContext` 注入的指针使用共享服务，不直接依赖外壳。
- 内容以 `ContentDatabase` 为唯一数据源，保存走 `Project`，撤销用每文档一个 `QUndoStack` 快照。
- 单画布由 `CanvasWindow` 独占，模块只实现 `PreviewScene`；渲染时钟与 60 Hz 模拟时钟分离。
- 模块是静态注册的 `EditorModule` 子类，面板归模块所有、由主窗口挂载。
- 界面本地化（语言目录）与内容本地化（`LocalizedText`）是两层独立机制。

到这里，全景已经建立。接下来第 6 章会按目录逐个文件讲解 `designer/` 的代码；如果你在阅读某个文件时忘了它属于哪一层，回到本章的
§5.1 和 §5.3 对照即可。第 7 章则把本章的组件串成七条端到端流程。

## 6. 代码详解

这一章按目录顺序，把 Designer 的 **每一个第一方源码文件**讲一遍。第 6.1–6.14 节覆盖的是整个「外壳层」：仓库根目录的构建脚本、
`designer/framework/` 里所有编辑器基础设施，以及 `designer/platform/vulkan/` 里唯一的 Vulkan 画布。功能模块（
`designer/modules/`）、应用窗口（`designer/app/`）、测试与资源分别由后续章节讲解。

每个重要文件用同一套小标题：它解决什么问题、关键内容、工作流程、它和谁协作、初学者提示；小而重复的文件改用表格，术语第一次出现时给出简短解释。

### 6.1 构建系统与仓库骨架

本章导读：先看懂三个 CMake 文件和一份预设文件，你就知道整个仓库是怎样从一堆源码变成可执行程序的：谁负责引擎、谁负责工具链、谁负责编辑器窗口。

| 文件                      | 行数 | 角色                                                                 |
|---------------------------|------|----------------------------------------------------------------------|
| `CMakeLists.txt`          | 153  | 超级项目（superproject）入口：版本号、编译选项、三个子项目的装配顺序 |
| `CMakePresets.json`       | 85   | CMake 预设：一键选择 Debug/Release 与 Qt 路径，免去手敲长命令        |
| `designer/CMakeLists.txt` | 241  | 定义 `vstg_designer` 可执行文件、资源、测试目标与安装规则            |

#### `CMakeLists.txt` — 整个仓库的构建入口（153 行）

**它解决什么问题**：CMake 是「先描述、再生成」的构建工具：你写一份 `CMakeLists.txt` 描述目标（target，一个可执行文件或一个库），配置阶段读它并生成
Ninja/Make 可执行的构建文件。根目录这份文件把嵌入的引擎（`engine/`）、嵌入的工具链（`toolchain/`）与 Qt 6 编辑器（`designer/`
）装到一起；前两者是 git 子模块（submodule，指向另一个 git 仓库的固定提交），新克隆必须 `--recurse-submodules`。

**关键内容**：

- `VSTG_DESIGNER_VERSION_STRING` — 唯一需要改的版本行，当前为 `"Release 26.12.102"`；允许带阶段词与空格，显示在启动器、窗口标题和「关于」页。
  `-DVSTG_DESIGNER_VERSION_OVERRIDE=...` 可在打包/CI 时覆盖。
- `string(REGEX MATCH ...)` 与 `project(...)` — 从显示串里抽出纯数字版本，因为 `project(VERSION ...)` 只接受 `x.y.z`。
- `option(...)` 八项开关与 `foreach` 子模块检查 — 控制是否构建 Qt 应用/测试/安装规则/引擎音频/GLFW/示例/`vstg`
  命令行/共享库，并在配置阶段提前报出子模块未检出。
- `add_subdirectory(engine EXCLUDE_FROM_ALL)` — 把引擎加进同一次构建，但默认不构建它的全部目标；随后用
  `add_custom_target(... ALL DEPENDS vstg_tests)` 把真正需要的引擎测试二进制挂回默认构建。
- `find_package(Qt6 6.5 QUIET ...)` — 找不到 Qt 时只警告并跳过编辑器，引擎与工具链照常构建。

**工作流程**：

1. 读版本串、抠出数字，用 `project()` 定名与版本；设置 C++17、位置无关代码、`compile_commands.json` 输出，未指定构建类型时默认
   `RelWithDebInfo`。
2. 检查子模块、翻译缓存变量后 `add_subdirectory`，再找 Qt：找到就进入 `designer/`，找不到只警告。
3. 打印构建摘要（版本、引擎、工具链、Qt、构建类型）。

```cmake
string(REGEX MATCH "[0-9]+\\.[0-9]+(\\.[0-9]+)?" VSTG_DESIGNER_VERSION_NUMERIC
        "${VSTG_DESIGNER_VERSION_STRING}")
if (NOT VSTG_DESIGNER_VERSION_NUMERIC)
    message(FATAL_ERROR
            "VSTG_DESIGNER_VERSION_STRING 里没有数字版本号：'${VSTG_DESIGNER_VERSION_STRING}'\n"
            "请写成 \"Release 26.12.100\" 这样的形式（至少 major.minor），例如 26.12.100。")
endif ()
project(VulkanSTG_Designer VERSION ${VSTG_DESIGNER_VERSION_NUMERIC} LANGUAGES CXX)
```

**它和谁协作**：向下调用 `engine/CMakeLists.txt` 与 `toolchain/CMakeLists.txt`（通过 `add_subdirectory` 与缓存变量），横向调用
`designer/CMakeLists.txt`；`designer/CMakeLists.txt` 中使用的 `VSTG_ENGINE_VERSION`、`VSTG_TOOLCHAIN_VERSION`
正是这两个子项目导出到父作用域的变量。

**初学者提示**：CMake 的核心概念只有三对：配置阶段 vs 构建阶段、变量作用域（`PARENT_SCOPE` 才能把子目录变量交给父目录）、目标
vs 文件（链接的是 `vstg::engine` 目标，不是磁盘上的 `.a`）。

#### `CMakePresets.json` — 记住构建怎么配（85 行）

**它解决什么问题**：CMake 的命令行参数又多又长，每个人都容易配出不一样的构建目录。预设文件把「用什么生成器、构建目录在哪、关键缓存变量是什么」写成
JSON，之后只需 `cmake --preset debug-homebrew-qt`。

**关键内容**：

- `version: 3` 与 `cmakeMinimumRequired` 3.24 — 声明预设文件格式版本与最低 CMake 版本。
- `configurePresets` — 配置阶段预设。`base` 是 `hidden: true` 的模板（不直接使用），用 Ninja 生成器，构建目录固定为
  `${sourceDir}/build/${presetName}`，并打开 `CMAKE_EXPORT_COMPILE_COMMANDS`。
- `debug` / `release` — 继承 `base`，分别设 `CMAKE_BUILD_TYPE` 为 `Debug` 与 `RelWithDebInfo`。
- `debug-homebrew-qt` / `release-homebrew-qt` — 再继承一层，把 `CMAKE_PREFIX_PATH` 指到 macOS Homebrew 的 Qt 路径
  `/opt/homebrew/opt/qt`。
- `buildPresets` 与 `testPresets` — 分别给 `cmake --build` 和 `ctest` 用的配套预设；测试预设打开 `outputOnFailure`
  ，失败时才打印输出。

```json
{
  "name": "base",
  "hidden": true,
  "generator": "Ninja",
  "binaryDir": "${sourceDir}/build/${presetName}",
  "cacheVariables": {
    "CMAKE_EXPORT_COMPILE_COMMANDS": "ON"
  }
}
```

**工作流程**：`cmake --preset <name>` 读取预设 → 生成器与构建目录确定 → 配置阶段应用 `cacheVariables` → 之后
`cmake --build --preset <name>` 与 `ctest --preset <name>` 复用同一份配置。

**它和谁协作**：预设产出的构建目录名（`build/debug`、`build/release` 等）被 `.gitignore` 忽略，也被 `scripts/build.sh`一类脚本沿用；
`CMAKE_PREFIX_PATH` 的价值在于让 `find_package(Qt6)` 找得到 Qt。

**初学者提示**：生成器（generator）决定「用哪个底层构建工具」，`-G Ninja` 就是选 Ninja；`${sourceDir}`、`${presetName}`
是预设文件里的变量替换，不是 shell 变量。

#### `designer/CMakeLists.txt` — 编辑器可执行文件（241 行）

**它解决什么问题**：这个文件把 `designer/` 下的 `.cpp`/`.hpp`、五份翻译表、两套主题、图标，以及引擎库、工具链库、Qt、Vulkan
装成一个可执行程序 `vstg_designer`，并定义单元测试目标 `vstg_designer_tests`。

**关键内容**：

- `find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Concurrent Svg)` 与 `find_package(Vulkan REQUIRED)` — 依赖声明；
  `Svg` 用于 QSS 里的 SVG 指示器。
- `qt_standard_project_setup()` — Qt 官方推荐的一行初始化（自动开启 AUTOMOC/AUTOUIC 等，`Q_OBJECT` 宏因此会由 moc 处理）。
- `vstg_deploy_qt_runtime(target)` — 仅在 Windows 生效的函数：`windeployqt` 复制 Qt DLL、复制 MinGW 运行库、额外复制
  `qoffscreen.dll`/`qminimal.dll` 两个无头平台插件，让 GUI、`ctest`、双击 `.exe` 都能直接跑。
- `file(GLOB_RECURSE ...)` + `qt_add_executable(vstg_designer ...)` — 收集 `app/`、`framework/`、`platform/`、`modules/`
  下的源码（`CONFIGURE_DEPENDS` 让新增文件触发重配）并创建 Qt 可执行目标。
- `qt_add_resources(...)` — 把五份 `resources/i18n/*.json`、`dark.qss`/`light.qss`、SVG 图标与 `app.png` 编译进二进制，运行时用
  `:/i18n/en.json` 这类路径读取。
- `target_include_directories` / `target_link_libraries` — 加头文件搜索路径（`designer/`、`engine/include`、
  `toolchain/include`），链接 Qt 五个模块、`vstg::engine`、`vstg::toolchains`、`Vulkan::Vulkan`。
- Windows 图标 — `enable_language(RC)` + `configure_file(resources/app.rc.in ...)`；MinGW 下为了避免 `windres`
  因路径带空格失败，单独编译成 `.obj` 再链接。
- `target_compile_definitions` — 把版本串与源码目录编成宏：`VSTG_DESIGNER_VERSION`、`VSTG_ENGINE_VERSION_STRING`、
  `VSTG_TOOLCHAIN_VERSION`、`VSTG_ENGINE_SOURCE_DIR`、`VSTG_TOOLCHAIN_SOURCE_DIR`、`VSTG_DESIGNER_SOURCE_DIR`、
  `VSTG_QT_VULKAN_LIB`。
- `vstg_designer_tests` — 只挑「不依赖 Vulkan 设备」的测试源与少量框架实现（`Expression.cpp`、`LanguageManager.cpp`、
  `ProjectFolder.cpp`、`EditorSettings.cpp`、`ShortcutManager.cpp`、`ThemeManager.cpp`、`TimelineWidget.cpp`、
  `MarkdownDocument.cpp`），并定义测试用的源码目录与 i18n 目录宏。

**工作流程**：`find_package` 找到 Qt 与 Vulkan → 收集源文件 → 创建可执行目标 → 用 `qt_add_resources` 打包资源 →
链接库并定义版本宏 → （Windows）部署运行库 → 可选地注册测试目标与安装规则。

```cmake
qt_add_resources(vstg_designer "designer_resources"
        PREFIX "/"
        BASE "${CMAKE_CURRENT_SOURCE_DIR}/resources"
        FILES
        resources/i18n/en.json
        resources/i18n/zh-CN.json
        ...)
```

`PREFIX "/"` 决定运行时资源路径前缀，`BASE` 决定剥掉哪段目录，所以运行时读 `:/i18n/zh-CN.json`。

**它和谁协作**：被根 `CMakeLists.txt` 在找到 Qt 后 `add_subdirectory(designer)`；它链接的两个库由 `engine/` 与`toolchain/`
导出；它编出的宏被 `app/DesignerApplication.cpp`（关于页、启动器路径提示）和测试文件直接使用。

**初学者提示**：CMake 里「编译宏」是往编译器命令行塞 `-DFOO=...`，C++ 代码里用 `#ifdef FOO` 或字符串 `FOO` 读取。

**小结**：根 CMake 装配三个子项目并处理 git 子模块；预设文件把构建参数固化；`designer/CMakeLists.txt`
用资源系统把翻译、主题、图标打包进一个可执行文件；编译宏是 CMake 与 C++ 之间传递版本信息的通道。

### 6.2 `framework/assets` — 项目内容的资产索引

本章导读：引擎的 `ContentDatabase` 才是文档数据的唯一真源，`AssetDatabase` 只是在它之上做的一层「给人看、可查询」的索引。

| 文件                                 | 行数 | 角色                                                       |
|--------------------------------------|------|------------------------------------------------------------|
| `framework/assets/AssetDatabase.hpp` | 92   | 声明 `AssetEntry`、`AssetDatabase` 的公开接口              |
| `framework/assets/AssetDatabase.cpp` | 398  | 分类列举、本地化名称、二进制资产扫描、引用查询、新 id 建议 |

#### `framework/assets/AssetDatabase.cpp` — 资产索引的实现（398 行）

**它解决什么问题**：项目树、资产浏览器与删除确认框要回答同一类问题：有哪些关卡/背景/音频、这份背景被谁引用、新建文档该叫什么
id。这是编辑器视图层职责而非引擎运行时职责，因此单独立一个索引类。

**关键内容**：

- `collect<Map, GetName>(map, type, locale, getName)` — 内部模板函数：遍历 `ContentDatabase` 的某张 map，用文档自己的显示名经
  `LocalizedText::resolve(locale)` 解析，按 id 排序产出 `AssetEntry` 列表。
- `typeTitleKey()` / `typeEnglishName()` / `typeIcon()` — 三个纯查表函数，把 `DocumentType` 枚举映射到 i18n
  键、英文备用名、三字母缩写（`STG`、`DMK`、`UI`…）。
- `isDocumentType()` — 区分「真正的内容文档」与 `Manifest`/`Project` 这两个特殊类型。
- `rebuild()` / `scanBinaryAssets()` — 清空并用 `QDirIterator` 递归扫描 `Content/textures`（png/jpg/jpeg/bmp/tga）、
  `Content/audio`（wav/mp3/ogg/flac）、`Content/fonts`（ttf/otf/ttc），保存相对路径并排序，然后发 `rebuilt()`。
- `entries(DocumentType)` — 一个 switch，把类型分派到 `content.stages()`、`content.patterns()` 等 map，再交给 `collect`。
- `suggestNewId()` — 按类型选前缀（`stage`、`pattern`、`bg`…），从 `_01` 递增到 `_999` 找第一个未被占用的 id。
- `usagesOf()` / `isReferenced()` — 反向引用查询：遍历关卡、剧情、界面、弹幕、符卡、游戏配置，检查各字段是否等于目标
  id，返回「谁用了它」的可读标签。删除文档前用它提示，避免删掉仍被引用的资产。

**工作流程**：`Project` 打开项目后调用 `setProject()` → `rebuild()` 扫描二进制资产并发信号 → 面板调用 `entries()`
取某类文档列表 → 删除/改名流程调用 `usagesOf()`、`isReferenced()`、`suggestNewId()`。

```cpp
for (const auto &[patternId, pattern]: content.patterns())
{
    const QString label = QStringLiteral("Danmaku: %1").arg(QString::fromStdString(patternId));
    for (const auto &emitter: pattern.emitters)
    {
        if (type == DocumentType::BulletShape &&
            (contains(emitter.shapeId) || contains(emitter.bullet.shapeId)))
            add(label);
        if (type == DocumentType::BulletMotion && contains(emitter.motionId)) add(label);
        if (type == DocumentType::Laser && contains(emitter.laserId)) add(label);
        if (type == DocumentType::AdvancedBullet && contains(emitter.advancedId)) add(label);
    }
}
```

**它和谁协作**：由 `Project` 提供打开状态（`isOpen()`、`content()`、`contentRootPath()`），被项目面板/资产面板、模块的检查器（用
`typeTitleKey`）+ 删除流程调用；它自己不写盘、不改数据。

**初学者提示**：注意 `AssetDatabase` 的 `locale_` 只在构造时是 `"en"`，`entries()` 用的是这个默认值；如果界面上要按当前语言取名字，应调用
`displayName(type, id, locale)`。建议先看 `typeEnglishName()` 三张表理解「有哪些文档类型」，再看 `entries()` 的分派，最后看
`usagesOf()` 的引用图。

**小结**：`AssetDatabase` 是引擎内容数据库的 **只读视图**；它把十五种内容文档类型统一成 `AssetEntry`
，把磁盘上的图片/音频/字体扫描成列表，并用反向引用查询支撑删除安全与「谁引用了它」。

### 6.3 `framework/canvas` — 唯一 Vulkan 画布的三层契约

本章导读：整个编辑器只允许存在一块 Vulkan 渲染表面；这一节解释模块如何把自己的画面交给它（`PreviewScene`）、内容尺寸如何在模拟分辨率里缩放（
`CanvasGeometry`），以及画布的生命周期与播放时钟由谁管理（`CanvasManager`）。

| 文件                                  | 行数 | 角色                                                 |
|---------------------------------------|------|------------------------------------------------------|
| `framework/canvas/PreviewScene.hpp`   | 102  | 模块与画布之间的纯虚接口：绘制、时间轴、指针事件     |
| `framework/canvas/CanvasGeometry.hpp` | 94   | 纯几何计算：内容尺寸 → 模拟分辨率框的缩放与偏移      |
| `framework/canvas/CanvasManager.hpp`  | 212  | 画布管理器的接口与显示设置结构                       |
| `framework/canvas/CanvasManager.cpp`  | 401  | 创建画布、切换预览场景、分辨率模型、播放控制、工具栏 |

#### `framework/canvas/PreviewScene.hpp` — 模块画什么，画布怎么画（102 行）

**它解决什么问题**：如果每个模块各自创建 Vulkan 表面，编辑器就会有多块 GPU 画布、多套资源互相覆盖。这份头文件立下一条架构规则：
**只有 `CanvasWindow` 接触 `Renderer2D`**，模块实现 `PreviewScene` 接口、由画布每帧调用 `draw()`
。预览还要有自己的时钟、可拖动的时间轴与鼠标点选能力。

**关键内容**：

- `PreviewServices` — 渲染器、资产管理器、字体库、内容数据库、内容根目录、语言代码，在渲染器就绪后由画布交给场景。
- `PreviewPointerEvent` — 已经换算到「逻辑播放区坐标」的鼠标事件，包含像素坐标、按钮、修饰键、双击标记、滚轮增量。
- `PreviewScene` 纯虚基类 — 身份 `previewName()`；生命周期 `onAttached()`/`onDetached()`/`onProjectReloaded()`；
  `logicalSize()`（默认 960×720）；`usesTimeline()` 与 `timelineLength()`（默认 3600 tick）；`seek(tick)`、`advance(tick)`；纯虚的
  `draw(renderer, services, interpolation)`；`statusLine(tick)`；指针事件 `onPointerPress/Move/Release/DoubleClick/Wheel`与
  `wantsPointerInput()`、`pointerHint()`。
- 契约注释 — `seek()` 必须为请求的 tick **重建确定性状态**（编辑器会来回拖动刮擦）；`advance()` 只前进一个 tick；场景不得缓存
  GPU 对象，纹理要通过 `AssetManager` 申请（引擎内部有缓存）。

**工作流程**：

1. 模块构造自己的 `PreviewScene` 子类（例如关卡预览）。
2. 模块被激活时，`CanvasManager::setPreviewScene()` 把它交给 `CanvasWindow`。
3. 画布先调用 `onDetached()`（旧场景），再 `onAttached(services)`（新场景），并 `seek(tick_)` 让场景对齐当前时间。
4. 每帧：`beginFrame()` → `scene->draw()` → 编辑器叠层 → `endFrame()`。
5. 播放中每 1/60 秒调用一次 `advance()`；用户拖动时间轴时调用 `seek()`。

```cpp
virtual void draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                  double interpolation) = 0;
```

`= 0` 表示纯虚：任何具体场景都必须实现它，否则编译不过。`interpolation` 是「距离下一个逻辑帧的进度（0–1）」，让动画在两个 tick
之间也平滑。

**它和谁协作**：`CanvasManager` 持有它、`CanvasWindow` 每帧调用它；各功能模块实现它；`AssetDatabase`、`ContentDatabase`、
`Renderer2D` 通过 `PreviewServices` 出现在它的世界里。

**初学者提示**：这是「接口/实现分离」的典型：框架只定义「能做什么」（纯虚函数），模块提供「怎么做」。要注意虚析构函数
`virtual ~PreviewScene() = default;` 的存在，它保证通过基类指针删除派生对象时析构正确。

#### `framework/canvas/CanvasGeometry.hpp` — 内容尺寸如何放进模拟分辨率（94 行）

**它解决什么问题**：模拟分辨率（用户选的窗口分辨率，例如 1920×1080）可能与某个编辑器预览内容自己设计的尺寸（例如 1280×720
侧栏布局）不同，需要一组 `(scale, offset)` 把内容坐标映射到框坐标。这是纯数学，放进头文件后不依赖 Vulkan 也能单测。

**关键内容**：

- `CanvasContentTransform` — `scale` 与 `offset` 两个 `vstg::Vec2f`；`identity()` 判断是否恒等变换；`apply(content)`
  按渲染器同样的顺序做 `x*scale+offset`。
- `computeContentTransform(content, frame, scaling)` — 三种缩放模式：
    - `Letterbox`：取两个方向缩放比的较小值，等比缩放并居中，多出来的轴留黑边。
    - `Stretch`：x、y 各自缩放，填满整个框，可能变形。
    - `IntegerScale`：框比内容大时向下取整为整数倍（像素风游戏常用，避免半像素抖动）；框更小时退化为等比缩小。
- 尺寸相同（误差 0.5 像素内）直接返回恒等变换，这是默认情况——框跟随场景尺寸，什么都不缩放。

**工作流程**：`CanvasManager` 准备分辨率时对比内容尺寸与模拟框 → 按缩放模式算 `scale`/`offset` → `CanvasWindow`
把它推给渲染器；尺寸相同则返回恒等变换、跳过缩放。

```cpp
// …（Stretch / IntegerScale 分支略）
case vstg::gfx::ContentScaling::Letterbox:
default:
{
    const float scale = std::min(frameWidth / contentWidth, frameHeight / contentHeight);
    result.scale = vstg::Vec2f{scale, scale};
    break;
}
result.offset = vstg::Vec2f{
    (frameWidth - contentWidth * result.scale.x) * 0.5f,
    (frameHeight - contentHeight * result.scale.y) * 0.5f
};
```

**它和谁协作**：`CanvasManager::contentTransform()` 调用它；`CanvasWindow::applyContentTransform()` 把结果推给
`Renderer2D`；`TimelineWidget` 等自定义控件不涉及它。`designer/tests` 里有直接针对它的几何测试。

**初学者提示**：这个头文件是「把界面逻辑里可测试的部分抽出来」的示范：没有 widget、没有 Vulkan 句柄，只有 `QSize` 和两个向量，因此能在没有
GPU 的机器上跑测试。

#### `framework/canvas/CanvasManager.cpp` — 画布与播放的总管（401 行）

**它解决什么问题**：VSync、resize、暂停、倍速、截图、分辨率预设这些事必须只有一个主人，否则状态会互相打架。`CanvasManager`
就是那个主人：它创建 `QVulkanInstance`（Qt 对 Vulkan 实例的封装）与 `CanvasWindow`，把窗口包成普通 `QWidget`
放进主窗口中央区域，并维护「内容尺寸 vs 模拟分辨率」两套尺寸。

**关键内容**：

- `kResolutionPresets[]` — 七个预设（960×720、1280×720、1280×960、1920×1080、800×600、1024×768、1280×1024），带可翻译标签。
- `initialize(parent)` — 创建 API 1.1 的 `QVulkanInstance`；失败时 **不崩溃**，而是造一个居中带错误说明的 `QWidget` 占位返回
  false；成功则创建 `CanvasWindow`，用 `QWidget::createWindowContainer()` 把它嵌进 Qt 布局，并连接 `initialized`/
  `statusChanged`/`frameStats`/`playbackTick` 四个信号。
- `previewServices()` — 从画布取出渲染器、资产管理器、字体库，加上内容数据库与 locale，组装成 `PreviewServices`。
- `attachScene()` — 场景挂载的唯一入口：设置服务，交给画布；从 `scene->logicalSize()` 更新内容尺寸；若分辨率被用户锁定则套用，否则让框跟随场景。
- 分辨率模型 — `setContentResolution()`（场景自身尺寸变化）、`setSimulatedResolution()`（用户选分辨率 →
  `resolutionLocked_ = true`）、`clearSimulatedResolution()`（放弃锁定，框重新跟随场景）、`contentTransform()`。
- 播放与截图 — `setPaused`、`stepOnce`、`restart`、`setSpeed`、`seekToTick`、`tick` 全部转发给 `CanvasWindow`；
  `captureScreenshot()` 请渲染器在下一帧保存 PNG。
- `createToolbar()` — 向 `ShortcutManager` 要播放、网格、安全区、截图等 `QAction`，加一个分辨率下拉框，组装成画布工具栏；菜单、工具栏、快捷键因此永远是同一批动作。
- 头文件 `CanvasManager.hpp` — 声明 `CanvasDisplaySettings`（模拟宽高、缩放模式、网格/安全区/边框/FPS/VSync 开关）与五个信号（
  `statusMessage`、`previewChanged`、`settingsChanged`、`statsUpdated`、`playbackTick`）；`[[nodiscard]]`/`noexcept` 用来表达意图。
- 关闭顺序 — `prepareShutdown()` 先解绑场景、停渲染时钟（必须在模块销毁 **之前**，否则会渲染已经析构的场景）；
  `finalizeShutdown()` 在主窗口销毁 **之后**丢弃指针并释放 `QVulkanInstance`。

**工作流程**：`initialize()` 建实例与窗口 → 渲染器就绪后 `attachScene()` 绑定场景并决定分辨率 → 播放操作转发给
`CanvasWindow` → 退出时先 `prepareShutdown()` 再 `finalizeShutdown()`。

```cpp
const QSize logical = scene_->logicalSize();
if (logical.isValid() && logical != contentSize_) { contentSize_ = logical; }
if (resolutionLocked_) { applyFrameResolution(); } else { followContentResolution(); }
```

这两行体现了「用户显式选择优先」：只要用户没锁分辨率，画面框就跟着每个编辑器自己的设计尺寸走，保证像素精确。

**它和谁协作**：上接 `MainWindow`（取 `widget()` 放中央、取 `createToolbar()` 放工具栏），下接 `CanvasWindow`（真正渲染），横接
`ShortcutManager`（动作）与 `PreviewScene`（内容）；`DesignerApplication` 在启动时创建它、退出时按序关闭。

**初学者提示**：`QWindow` 是原生窗口句柄的抽象，`QWidget::createWindowContainer()` 是 Qt 提供的「把 QWindow 塞进 widget
布局」的桥。

**小结**：画布层把「谁画」锁进唯一窗口；`PreviewScene` 定义模块与画布的契约；`CanvasGeometry` 用纯函数处理缩放，因此可测试；
`CanvasManager` 统一管理分辨率、播放与关闭顺序。 **任何新编辑器都只能通过实现 `PreviewScene` 来上屏。**

### 6.4 `framework/documents` — 打开文档的全局账本

本章导读：每个模块一次只编辑一份内容文档，但「文件」菜单、关闭确认和标题栏的未保存标记需要全局视角——这个账本就由
`DocumentManager` 维护。

| 文件                                      | 行数 | 角色                                         |
|-------------------------------------------|------|----------------------------------------------|
| `framework/documents/DocumentManager.hpp` | 82   | `OpenDocument` 结构与 `DocumentManager` 接口 |
| `framework/documents/DocumentManager.cpp` | 180  | 增删查、激活、脏标记、按 owner 清理、保存    |

#### `framework/documents/DocumentManager.cpp` — 文档列表与保存回调（180 行）

**它解决什么问题**：引擎的 `ContentDatabase` 保存的是 **数据**，不关心「用户现在打开了哪个文件、哪些改了还没存」。
`DocumentManager` 保存的是 **编辑会话状态**：打开列表、当前激活项、脏（dirty，已修改未保存）标记，以及「怎样保存它」的回调。

**关键内容**：

- `OpenDocument` — `type`、`id`、`name`、`owner`（哪个模块打开它）、`dirty`、`save`（`std::function<bool(QString*)>`
  ，返回是否成功并可输出错误文本）。
- `openDocument()` — 已存在则更新名称/owner/保存函数并设为激活；不存在则追加到列表并激活。
- `closeDocument()` / `closeDocumentsOwnedBy()` — 删除条目并修正 `activeIndex_`
  （关闭激活项时选邻近项，关闭前面的项时索引前移）。模块析构时用它批量清理自己的文档。
- `setActive()` / `active()` / `find()` — 按 `(type, id)` 定位。
- `markDirty()` — 只在状态真的变化时发 `documentDirtyChanged()`，避免界面反复刷新。
- `saveActiveDocument()` / `saveAll()` — 调用 `save` 回调，成功后把 `dirty` 清零；`saveAll()` 只保存脏文档。

**工作流程**：模块打开文档 → `openDocument()` 入账并激活 → 编辑时 `markDirty()` → 保存或关闭时执行 `save`回调并清脏标记 →
模块销毁时 `closeDocumentsOwnedBy()` 清理自己的条目。

```cpp
bool DocumentManager::saveAll(QString *error)
{
    for (OpenDocument &document: documents_)
    {
        if (!document.dirty || !document.save) continue;
        QString localError;
        if (!document.save(&localError))
        {
            if (error != nullptr) *error = localError;
            return false;
        }
        document.dirty = false;
    }
    emit documentsChanged();
    return true;
}
```

**它和谁协作**：模块在打开文档时注册（带上自己的保存 lambda）、在编辑时 `markDirty`；`MainWindow` 用它判断关闭确认与「保存全部」；它不知道
`Project` 的存在，因此可以脱离引擎单测。

**初学者提示**：`std::function` 是「把函数当值传递」的工具；这里的 `save` 让 `DocumentManager` 不必认识任何文档类型，这是典型的「依赖倒置」。

**小结**：`DocumentManager` 只记录「打开了什么、改没改、怎么存」，数据本体始终在 `ContentDatabase`。

### 6.5 `framework/i18n` — 运行时切换五种界面语言

本章导读：Designer 界面支持 en、zh-CN、zh-TW、ja、ko 五种语言，翻译表是以 JSON 编译进二进制的；这一节看它如何加载、查找、回退，以及怎样让普通的
`tr()` 调用自动生效。

| 文件                                 | 行数 | 角色                                               |
|--------------------------------------|------|----------------------------------------------------|
| `framework/i18n/LanguageManager.hpp` | 83   | `LanguageInfo` 与 `LanguageManager` 接口           |
| `framework/i18n/LanguageManager.cpp` | 210  | 载入 JSON 目录、翻译查找、安装 Qt 翻译器、统计缺键 |

#### `framework/i18n/LanguageManager.cpp` — 翻译目录与 Qt 桥（210 行）

**它解决什么问题**：Qt 自带 `tr()` 机制，但翻译表一般是 `.ts` 编译成 `.qm` 的二进制格式，不方便直接阅读和自动检查。这个项目改用
JSON 目录（键值对），既能被脚本校验，又能让代码里两种写法都生效：`i18n->translate("action.save")`（键）和`tr("English source")`
（以英文原文作键）。

**关键内容**：

- `catalogPath(code)` — `:/i18n/<code>.json`，冒号前缀表示 Qt 资源系统。
- `JsonTranslator` — 继承 `QTranslator` 并重写 `translate()`：当语言不是 `en` 时，用英文原文去当前目录查表；查不到返回空串，Qt
  会自动回退原文。安装它之后，所有普通 `tr("...")` 都被同一批 JSON 翻译。
- `availableLanguages()` — 五个 `LanguageInfo`（代码、母语名、英文名）。
- `loadCatalog(code)` — 打开资源 JSON；若定义了 `VSTG_DESIGNER_I18N_DIR` 宏且资源打不开，则回退读源码目录（方便未打包的开发环境）；只收字符串值。
- `setLocale(code)` — 非法代码回退 `en`；设置 `QLocale::setDefault`；重装 Qt 自带翻译器（`qtbase_zh_CN` 等）；非英文时安装
  `JsonTranslator`；发 `localeChanged`。
- `translate(key, fallback)` — 四级回退：当前语言 `[key]` → 当前语言 `[fallback]` → 英文 `[key]` → 英文 `[fallback]` → 返回
  fallback（为空则返回 key）。
- `missingKeys(locale)` / `keyCount(locale)` — 以英文目录为基准找出缺键、统计条目数，供设置页与 CI 检查；`operator()(key)`让
  `i18n("action.save")` 这种调用可读。

**工作流程**：构造时载入全部五个目录 → 应用启动时按 `EditorSettings::language()` 调 `setLocale()` → 各界面订阅
`localeChanged` 重新调用 `retranslate()` → 用户切语言时重复上一步。

```cpp
QString LanguageManager::translate(const QString &key, const QString &fallback) const
{
    const QHash<QString, QString> &active = catalog(locale_);
    const auto found = active.find(key);
    if (found != active.end()) { return found.value(); }
    ...
    return fallback.isEmpty() ? key : fallback;
}
```

**它和谁协作**：`EditorSettings` 保存语言代码；`ThemeManager`、`ShortcutManager`、各面板都持有它的引用；游戏 **内容**
的本地化是另一套（`vstg::data::LocalizedText`），与本类无关。

**初学者提示**：`QHash<K,V>` 是哈希表；翻译查找是 O (1)。注意 `tr()` 与 `translate()` 是两条入口，最终都落到同一批 JSON
目录——这是「保持单一数据源」的工程取舍。

**小结**：JSON 翻译表可读、可校验、可回退；`JsonTranslator` 让旧式 `tr()` 代码无需改造；缺键查询为翻译完整性提供了自动检查手段。

### 6.6 `framework/mathexpr` — 给创作者用的安全表达式语言

本章导读：子弹设计器允许用户用 `4 + sin(t * 0.05) * 2` 或 LaTeX `\frac{...}{2}` 描述运动轨迹；这一节看它如何分词、递归下降解析、求值，并生成
C++ 代码。

| 文件                                | 行数 | 角色                                              |
|-------------------------------------|------|---------------------------------------------------|
| `framework/mathexpr/Expression.hpp` | 102  | `EvalContext`、`Expression` 与三个自由函数        |
| `framework/mathexpr/Expression.cpp` | 1167 | 词法、语法、AST、求值、C++ 生成、LaTeX 降级、自检 |

#### `framework/mathexpr/Expression.cpp` — 表达式引擎的全部实现（1167 行）

**它解决什么问题**：直接让用户写 C++ 再编译既危险又慢，C++ 也没有字符串求值。于是实现一个 **受限的**
表达式语言：只允许白名单变量与函数，未知名字在编译期报错而不是产生 NaN；同一棵语法树还能打印成 C++，让生成的游戏拿到编译进二进制的运动函数。

**关键内容**：

- `Token`/`TokenType` 与 `Lexer` — 切成数字、标识符、运算符、括号、逗号、问号、冒号，支持 `<=`、`>=`、`==`、`!=`、`&&`、`||`
  等多字符运算符，非法字符抛异常并带位置。
- `Node` — 语法树节点：数字、变量、函数名、运算符名，子节点用 `std::vector<std::unique_ptr<Node>>` 持有。
- 白名单 — `isFunctionName()`/`expectedArgCount()`/`isKnownVariable()` 限定允许的函数（`sin`、`lerp`、`clamp`、`if`…）与变量（
  `t`、`tick`、`speed`、`angle`、`playerX` 等），函数还校验参数个数。
- `Parser` — 递归下降解析器，优先级从低到高：三目 `? :` → `||` → `&&` → 比较 → 加减 → 乘除取模 → 一元 `+ - !` → 幂 `^`
  （右结合）→ 基本项（数字、变量、函数调用、括号）。
- 求值 — `evaluateNode()` 递归求值，`variableValue()` 从 `EvalContext` 取变量（`pi/e/tau` 是常量）；`evaluate()`
  对非法表达式与非有限结果（NaN/Inf，例如除以 0）一律返回 0；`at(t)` 是只设 `t`/`tick` 的便利方法。
- `Expression::compile()` — 解析成功则保存根节点并用 `collectVariables()` 收集变量排序；失败记录错误串。
- `toCpp()` — 把语法树打印成 C++ 表达式字符串（`lerp(...)` 展开成等价三元式），保证 `%.17g` 精度。
- `LatexReader` — 把 `\frac{a}{b}` 转成 `(a)/(b)`、`\sqrt{x}` 转成 `sqrt(x)`、`\cdot` 转成 `*`，并处理 `\left`/`\right`
  、上下标与隐式乘法。
- `selfTest()` — 内置 15 个求值用例 + 5 个必须被拒绝的非法表达式 + 4 个 LaTeX 降级用例，返回失败信息列表；测试与界面上的「自检」按钮共用它。

```cpp
double Expression::evaluate(const EvalContext &context) const
{
    if (!valid()) return 0.0;
    const double result = evaluateNode(*impl_->root, context);
    return std::isfinite(result) ? result : 0.0;
}
```

**工作流程**：源码 → `Lexer` 分词 → `Parser` 建树（并校验白名单）→ 要么得到可求值 AST，要么得到错误串 → 预览每帧用
`EvalContext` 求值；导出游戏时调用 `toCpp()` 生成 C++。

**它和谁协作**：子弹设计器、运动/曲线面板直接使用；生成器（`toolchain`）把 `toCpp()` 的产物写进游戏源码；测试通过 `selfTest()`
与公开 API 验证。

**初学者提示**：递归下降的诀窍是「每个优先级一个函数，低优先级调用高优先级」；看懂 `Parser` 那十几个 `parseXxx()`
的调用链，就理解了语法分析的最基本形态。`impl_` 指针（pimpl）隐藏庞大实现，让头文件保持干净。

**小结**：这是一个「小语言」的完整实现：白名单保证安全，AST 支持求值与代码生成，LaTeX 前端让数学公式可输入，`selfTest()`
把行为约定写成可执行用例。

### 6.7 `framework/module` — 插件边界与模块注册表

本章导读：Designer 的功能编辑器（关卡、弹幕、子弹、界面、剧情、角色……）不是散落的窗口，而是实现了同一份 `EditorModule`
契约的模块；这一节看契约长什么样，以及注册表如何统一创建、初始化和路由文档。

| 文件                                  | 行数 | 角色                                                   |
|---------------------------------------|------|--------------------------------------------------------|
| `framework/module/EditorModule.hpp`   | 141  | `EditorContext` 服务集合与 `EditorModule` 纯虚接口     |
| `framework/module/ModuleRegistry.hpp` | 73   | 注册表接口（含 pimpl 声明）                            |
| `framework/module/ModuleRegistry.cpp` | 118  | 注册、排序、初始化、按类型路由、批量保存               |
| `framework/module/BuiltinModules.hpp` | 11   | 声明 `registerBuiltinModulesImpl()`，实现在 `modules/` |

#### `framework/module/EditorModule.hpp` — 模块必须实现什么（141 行）

**它解决什么问题**：如果主窗口直接认识十个模块，每加一个编辑器就要改主窗口；如果模块直接操作主窗口，模块之间又会互相纠缠。
`EditorModule` 把两边隔开：模块只实现一组固定虚函数，主窗口只通过 `ModuleRegistry` 与 `EditorContext` 使用它们。

**关键内容**：

- `EditorContext` — 传给每个模块的共享服务指针集合：主窗口、项目、资产库、画布、文档管理器、快捷键、翻译、设置、主题、注册表本身、构建器、校验服务，外加三个回调
  `status`（状态栏）、`error`（弹窗）、`executeAction`（执行某个命令 id）。生命周期由 `DesignerApplication` 持有。
- `EditorModule`（`QObject` 派生）：
    - 身份与生命周期：`id()`、`titleKey()`、`iconText()`、`order()`（越小越靠前，默认 100）；纯虚 `initialize(EditorContext&)`、
      `shutdown()`、纯虚 `retranslate()`。
    - 文档路由：`documentTypes()` 声明自己编辑哪些文档类型；`openDocument(type, id)` 返回是否处理成功。
    - 停靠面板：`inspectorWidget()`、`timelineWidget()`、`extraPanelWidget()` 及标题键；组件由模块创建并拥有，主窗口只负责摆放。
    - 命令：`moduleActions()` 返回追加到「工具」菜单的 `QAction` 列表。
    - 画布：`previewScene()` 返回本模块的预览场景（可以返回空，表示保持上一个场景）。
    - 生命周期事件：`onActivated()`/`onDeactivated()`/`onProjectOpened()`/`onProjectClosed()`/`onProjectSaved()`。
    - 文档状态：`hasUnsavedChanges()`、`saveCurrentDocument(QString*)`、`currentDocumentName()`。
    - `protected context()` 取共享服务；`private context_` 由 `ModuleRegistry`（`friend`）赋值。

**工作流程**：`DesignerApplication` 创建注册表 → 注册内置模块 → `initializeAll()` 排序、注入 `EditorContext` 并调用
`initialize()` → 主窗口读取模块的面板与动作 → 项目打开/关闭、语言切换时调用对应虚函数。

```cpp
// 三行接口节选，分别来自身份/生命周期/画布部分
virtual void initialize(EditorContext &context) = 0;
virtual void retranslate() = 0;
virtual PreviewScene *previewScene() { return nullptr; }
```

三行概括了模块契约的三种职责：拿到服务、响应语言切换、向画布提供内容。

**它和谁协作**：`ModuleRegistry` 创建并初始化所有模块；`MainWindow` 通过注册表取模块的停靠面板和动作；模块实现
`PreviewScene` 后由 `CanvasManager` 显示。

**初学者提示**：`friend class ModuleRegistry;` 让注册表能写模块的私有 `context_`，而其它代码只能读。`= 0`
的纯虚函数让「模块」成为抽象概念：不能直接实例化，只有具体的 `StageModule` 等才行。

#### `framework/module/ModuleRegistry.cpp` — 模块的创建与路由（118 行）

**它解决什么问题**：十个模块需要统一的创建顺序、统一的初始化时机、统一的文档分派规则，还要能回答「关闭项目前有没有未保存内容」。

**关键内容**：

- `Impl`（pimpl）— `std::vector<std::unique_ptr<EditorModule>> modules` 与 `EditorContext *context`，实现细节藏在 `.cpp` 里。
- `registerBuiltinModules()` — 只在列表为空时调用一次 `registerBuiltinModulesImpl(*this)`；该函数在
  `modules/BuiltinModules.cpp`，当前依次注册 Stage、Danmaku、Bullet、Screens、Story、Character、Background、Audio、Fonts、Config
  十个模块，框架本身不随编辑器数量增长而修改。
- `addModule()` — 收下 `unique_ptr`（独占所有权），记下原始指针并发 `moduleAdded()`（主窗口据此建立模块切换按钮）。
- `initializeAll(context)` — 按 `(order, id)` 排序，然后给每个模块的私有 `context_` 赋值并调用 `initialize()`。
- `moduleById()` / `moduleForDocument(type)` — 前者按 id 找，后者找第一个 `documentTypes()` 包含该类型的模块。
- `openDocument(type, id)` — 找到主人后转发；没有主人返回 false。
- `hasUnsavedChanges()` / `saveAll()` / `retranslateAll()` — 遍历全部模块批量处理（`saveAll` 遇到失败立即返回并输出错误）。
- `setActiveModule()` / `activeModule()` — 记录当前激活模块。

**工作流程**：`registerBuiltinModules()` 一次性建好全部模块 → `initializeAll()` 先排序再注入上下文 → 运行时按 id
或文档类型查找并转发操作 → 关闭时 `shutdownAll()` 逐个调用 `shutdown()` 并清空列表。

```cpp
for (const std::unique_ptr<EditorModule> &module: impl_->modules)
{
    module->context_ = &context;
    module->initialize(context);
}
```

排序保证工具栏与菜单顺序稳定；`context_` 在 `initialize()` 之前赋值，所以模块在初始化函数里就能使用全部服务。

**它和谁协作**：`BuiltinModules.hpp` 声明、`modules/BuiltinModules.cpp` 实现的内置注册函数是唯一内容来源；`MainWindow`、
`DesignerApplication`、`ProjectPanel`（点击资产时路由）都通过它工作。

**初学者提示**：`std::unique_ptr` 表达「唯一所有权」，容器析构时模块自动删除；`std::sort` 的比较器必须满足严格弱序，否则可能越界崩溃。

**小结**：`EditorContext` 是服务总线，`EditorModule` 是插件契约，`ModuleRegistry` 是创建者与路由器；新增编辑器只需实现契约并在
`BuiltinModules.cpp` 注册。

### 6.8 `framework/project` — 打开、保存、重命名与实际构建

本章导读：一个「项目」就是一个带 `project.vstg.json` 的文件夹；这一节看它如何被打开与持久化（含跨文档引用改写）、如何安全删除，以及设计器怎样调用
CMake 把项目构建成可玩游戏。

| 文件                                  | 行数 | 角色                                                       |
|---------------------------------------|------|------------------------------------------------------------|
| `framework/project/Project.hpp`       | 173  | `ProjectCreationOptions`、`ProjectSummary`、`Project` 接口 |
| `framework/project/Project.cpp`       | 1164 | 建项目、开项目、存文档、改名改引用、导入资产               |
| `framework/project/BuildRunner.hpp`   | 90   | 构建状态机与接口                                           |
| `framework/project/BuildRunner.cpp`   | 279  | 用 `QProcess` 驱动 cmake 配置/构建/运行                    |
| `framework/project/ProjectFolder.hpp` | 39   | 删项目文件夹的安全契约说明                                 |
| `framework/project/ProjectFolder.cpp` | 196  | 带多重保护的递归删除实现                                   |

#### `framework/project/Project.cpp` — 项目文件夹的持久化中心（1164 行）

**它解决什么问题**：每次改动最终都要落到磁盘 JSON：打开时把 `Content/` 读进引擎的 `ContentDatabase`，保存时写回对应文件。改名尤其麻烦——id
被别的文档引用时必须同步改写，否则项目会「断链」。

**关键内容**：

- `ProjectCreationOptions` — 新建项目参数：目录、名称、是否把引擎源码复制进项目（`vendorEngine`）、模板 id（默认 `"starter"`
  ，另有空模板）、逻辑分辨率。
- `ProjectSummary` — 不打开项目就能读到的摘要（根路径、本地化名称、项目 id、引擎版本、默认语言、修改时间、是否有效、错误信息），启动器列表用它。
- `create(options)` — 通过 `__has_include` 检查工具链头文件是否存在，存在则调用 `vstg::toolchains::generateProject()`
  生成整个项目骨架，再 `open()`；否则返回「此构建未提供生成器」。
- `open(directory)` — 接受文件夹或 `project.vstg.json` 路径；读清单 → `close()` 清旧状态 →
  记录根路径/清单/内容目录/源码目录 → `content_.load()`；任何一步失败都回滚并 `close()`。
- `summarize()` / `renameProjectFolder()` — 静态函数，供启动器在 **没有打开项目**时使用；改名会写进清单里已有的每个语言，并额外写
  `en` 与默认语言。
- `engineSourcePath()` — 构建时引擎源码去哪找：清单里的 `enginePath` → 项目内 `vendor/VulkanSTG_Engine/` → 编译宏
  `VSTG_ENGINE_SOURCE_DIR`。
- `localizedName()` — 按类型依次尝试 `findCharacter`、`findPattern`、`findStage`…取 `LocalizedText` 解析。
- `saveAll()` / `saveManifest()` / `saveContentDocument(type, id)` — 全量或单文档保存；后者用一个 switch 分派到
  `content_.saveStage(*doc)` 等函数，成功后发 `documentSaved`；`deleteContentDocument()` 先移出内存再删文件，发
  `documentDeleted`。
- `renameContentDocument(type, oldId, newId)` — 三段式：① 用正则 `^[a-z0-9][a-z0-9_-]{0,63}$` 校验新 id 且查重；②
  按被改类型逐个扫描其它文档的引用字段并替换（例如改角色 id 要改关卡 boss、符卡角色、剧情说话人）；③ 复制文档改 id
  保存，成功后才删旧文件，最后 `saveAll` 并刷新 id 列表。
- `createContentDocument(type, id)` — 用引擎的 `makeDefaultStage()` 等工厂函数造一份默认文档，插入内存并立即写盘。
- `importTexture/Audio/Font()` — 复制外部文件进 `Content/textures`、`Content/audio/bgm|sfx`、`Content/fonts`；
  `copyIntoDirectory()` 遇到重名自动加 `_1`、`_2`，不静默覆盖。

**工作流程**：`open()` 读清单并加载内容 → 模块在内存里修改 `ContentDatabase` → 保存时写回对应 JSON 文件 →
改名时先改引用再搬文件 → 构建与运行交给 `BuildRunner`。

```cpp
const auto touch = [&anyReferenceChanged](bool changed) { anyReferenceChanged |= changed; };
const auto in = [&from, &to](std::string &field) { return replaceReference(field, from, to); };

case DocumentType::Pattern:
    for (auto &[id, stage]: content_.stages())
    {
        Q_UNUSED(id);
        for (auto &event: stage.events)
        {
            touch(in(event.wave.pattern));
            for (auto &phase: event.boss.phases) touch(in(phase.pattern));
        }
    }
    break;
```

`in` 是「就地替换」小函数，`touch` 累计是否改过；`[id, stage]` 是 C++17 结构化绑定，直接解包 map 的键值对。

**它和谁协作**：`DesignerApplication` 在打开/新建项目时调用它；`AssetDatabase` 只读它的 `content()`；`ValidationService`
校验它的内容目录；`BuildRunner` 用它的根路径与引擎源码路径；启动器用静态的 `summarize()`/`renameProjectFolder()`。

**初学者提示**：这是很典型的「领域对象 + 持久化」代码，建议按 `open()` → `saveContentDocument()` → `renameContentDocument()`
的顺序读；`std::filesystem::path` 与 `QString` 之间的 `fsPath()`/`qPath()` 转换贯穿全文件。

#### `framework/project/BuildRunner.cpp` — 用 QProcess 驱动 CMake（279 行）

**它解决什么问题**：生成出来的游戏项目是「自构建」的：它自己的 `CMakeLists.txt` 接受 `-DVSTG_ENGINE_DIR`
指向引擎源码。设计器要替用户完成「配置 → 编译 → 运行」并把输出显示到日志面板，因此需要一个受控的子进程执行器。

**关键内容**：

- `State` 枚举 — `Idle`、`Configuring`、`Building`、`Running`、`Failed`。
- 构造函数 — 设置 `QProcess`（Qt 的子进程类）合并 stdout/stderr，把 `readyReadStandardOutput` 接到日志、`finished` 接到状态机、
  `errorOccurred` 接到启动失败处理。
- `buildEnvironmentPath()` / `findTool(name)` — 在系统 PATH 之外补上 `/opt/homebrew/bin` 等目录再逐个查找，因此从 IDE
  启动（PATH 不完整）也能找到 `cmake`、`ninja`。
- `buildDirectory()` — `项目根/build/<preset>`，例如 `.../build/RelWithDebInfo`。
- `beginConfigure()` — 组参数
  `-S <root> -B <build> -DCMAKE_BUILD_TYPE=... -DVSTG_ENGINE_DIR=... -DVSTG_BUILD_TESTS=OFF -DVSTG_BUILD_EXAMPLES=OFF -DVSTG_BUILD_GLFW_BACKEND=ON`
  ，找到 ninja 时再加 `-G Ninja`，然后启动进程。
- `beginBuild()` — 上一个进程成功后触发：`cmake --build <build> --config <preset> --parallel 8`。
- `handleFinished()` — 状态机核心：成功且处于 `Configuring` → 进入编译；处于 `Building` → 找可执行文件并发
  `buildFinished(true, ...)`；`Running` → 回到 `Idle`；失败 → `Failed` 并给出退出码。
- `startRun()` — 找到构建产物就直接运行（工作目录设为 `Content/`，因为游戏按相对路径找资源）；找不到则自动先构建。
- `startClean()` / `cancel()` — 递归删除构建目录 / kill 子进程并回到 `Idle`。
- `findExecutable()` — 递归扫描构建目录中的可执行文件，排除 `.dylib`、`.so`、`.a`、`.cmake`、`.json`、`.txt` 与 `CMakeFiles/`
  里的中间产物，按路径长度排序取最短（最可能是游戏本体）。
- `appendLog()` / `setState()` — 累计日志并发信号。

**工作流程**：`startBuild()` → `Configuring` →（成功）`Building` →（成功）`Idle` + 报告可执行文件路径；用户点「运行」则进入
`Running`；任何一步失败都会通知界面。

```cpp
QStringList arguments = {
    QStringLiteral("-S"), project_->rootPath(), QStringLiteral("-B"),
    buildDir, QStringLiteral("-DCMAKE_BUILD_TYPE=") + preset_,
    QStringLiteral("-DVSTG_ENGINE_DIR=") + project_->engineSourcePath(),
    QStringLiteral("-DVSTG_BUILD_TESTS=OFF"),
    QStringLiteral("-DVSTG_BUILD_EXAMPLES=OFF"),
    QStringLiteral("-DVSTG_BUILD_GLFW_BACKEND=ON")
};
```

这是 `beginConfigure()` 组装的配置参数：告诉生成项目用哪个构建目录、哪种构建类型、引擎源码在哪。

**它和谁协作**：`Project` 提供路径；主窗口把 `logAppended` 接到日志面板、`buildFinished` 接到通知；`EditorSettings`
的构建首选项（预设、并行数）本文件目前使用固定值（`RelWithDebInfo`、8），是后续可接线的点。

**初学者提示**：`QProcess` 封装外部程序执行，`readyReadStandardOutput` 让输出边跑边读而不必等进程结束；这是「IDE 里点构建」的底层形态。

#### `framework/project/ProjectFolder.cpp` — 删除项目的安全护栏（196 行）

**它解决什么问题**：启动器允许删除项目文件夹，这是不可撤销的操作；如果最近项目列表里有一条过期或恶意路径（例如用户主目录），朴素的递归删除会造成灾难。因此删除逻辑被做成独立、可单测的函数并堆叠多重检查。

**关键内容**：

- `projectRoot()` — 接受文件夹或清单路径，统一成干净的绝对根路径。
- `isSameOrAncestor()` — 按路径段比较，判断某路径是否等于或包含另一路径（避免 `/home/user2` 被误判为 `/home/user` 的子目录）。
- `isProtectedFolder()` — 拒绝文件系统根、用户主目录、可执行文件目录、当前工作目录及其所有祖先。
- `widenPermissions()` — 第二次删除尝试前，先给目录树补上读写执行权限（主要照顾 Windows 上只读文件）。
- `deleteProjectFolder()` — 依次检查：路径为空 → 根路径是符号链接（拒绝，避免删除链接目标）→ 已不存在（视为成功）→ 不是目录 →
  受保护目录 → 文件夹里必须有 `project.vstg.json` → 递归删除并复查。

**工作流程**：规范化路径 → 符号链接/存在性/类型检查 → 受保护目录检查 → 清单存在检查 → 递归删除（失败时补权限重试）→
复查用户可见路径已消失。

```cpp
if (rootInfo.isSymLink())
{
    setError(error, QStringLiteral("The project folder is a symbolic link; refusing to delete it: %1")
             .arg(QDir::toNativeSeparators(root)));
    return false;
}
```

**它和谁协作**：启动器的项目行「删除」调用它，测试用 Qt 临时目录覆盖各种拒绝分支；它刻意不依赖 `Project`，所以能在项目未打开时使用。

**初学者提示**：这是「防御式编程」的样板：先验证再动手、每一步失败都返回可读错误、拒绝比后悔更安全；符号链接与路径比较是跨平台代码里的经典陷阱。

**小结**：`Project` 负责 JSON 数据的读写与引用一致性；`BuildRunner` 把「生成项目的自构建」变成一条可观察的状态机；
`ProjectFolder` 把最危险的删除操作变成带护栏的纯函数。三者共同构成「项目管理」这一层。

### 6.9 `framework/settings` — 重启后仍然记得的偏好

本章导读：语言、主题、最近项目、画布开关、构建参数、快捷键覆盖、各模块的小状态，全部持久化在用户配置目录的一份 JSON 里。

| 文件                                    | 行数 | 角色                             |
|-----------------------------------------|------|----------------------------------|
| `framework/settings/EditorSettings.hpp` | 139  | 分组访问器与 `changed` 信号声明  |
| `framework/settings/EditorSettings.cpp` | 385  | 默认值、深合并、读写文件、脏标记 |

#### `framework/settings/EditorSettings.cpp` — JSON 偏好的读写（385 行）

**它解决什么问题**：程序关闭后要能恢复上次的样子。手写「读文件、找不到就默认值、版本升级后补新键」很容易出错，所以把全部偏好收进一棵
`QJsonObject` 树，并集中管理默认值与合并规则。

**关键内容**：

- `defaults()` — 构造完整默认树：`designer.general`（language=`en`、theme=`dark`、openLastProject）、`designer.canvas`
  （网格/安全区/FPS/VSync、960×720、letterbox）、`designer.build`（预设、并行数、构建前校验、引擎源码目录）、`designer.files`
  （最近项目数组、上次项目、上次是否打开）、`designer.shortcuts`、`designer.modules`。
- `mergeObjects()` — 递归深合并：用户文件里的已知键覆盖默认值，文件里 **没有**的键保留默认值。这样旧版本配置文件缺新键也能正常工作。
- `settingsFilePath()` — `QStandardPaths::AppConfigLocation` + `designer.json`。
- `load()` — 文件不存在或不是对象就保持默认；存在则 `mergeObjects(defaults(), doc.object())` 并清脏标记。
- `save()` — 只在脏时写；用 `QSaveFile`（先写临时文件、`commit()` 时原子替换）避免写到一半崩溃导致配置损坏。
- `restoreDefaults()` — 重置但保留语言与最近项目列表，然后立即保存并发 `changed()`。
- `groupValue(group)` / `setValue(group, key, value)` — 内部统一走「取子树→改键→写回」，任何写操作都置脏并发 `changed()`。
- 访问器 — `language`、`theme`、`recentProjects`（增删改、去重、最多 12 条并更新 `lastProject`）、`lastProject`、`canvas*`、
  `build*`、`shortcutOverrides`、`moduleState`。`canvasResolutionOverride()` 带兼容逻辑：旧配置没有该键时，模拟分辨率只要不是默认
  960×720 就视为用户显式选择，避免升级后丢失分辨率。

**工作流程**：构造时建默认树 → `load()` 与文件深合并 → 界面读写都走 `groupValue()`/`setValue()` 并置脏 → 退出前 `save()`用
`QSaveFile` 原子落盘。

```cpp
QJsonObject EditorSettings::groupValue(const QString &group) const
{
    return root_.value(kRootGroup).toObject().value(group).toObject();
}
```

**它和谁协作**：`DesignerApplication` 启动时 `load()`、退出时 `save()`；`LanguageManager`、`ThemeManager`、`CanvasManager`、
`ShortcutManager` 从它读初始值并回写；模块用 `moduleState(id)` 保存自己的列宽、上次选中项等。

**初学者提示**：`QJsonObject` 与 `QJsonArray` 是 Qt 的 JSON 值类型；`QSaveFile`
是「原子写文件」的惯用法。注意本类采用「懒保存」策略：改设置只置脏，真正写盘由调用方在合适时机触发。

**小结**：默认值 + 深合并解决了配置迁移；`QSaveFile` 保证写入原子性；所有偏好集中在一棵树里，新增设置项只需加一个访问器。

### 6.10 `framework/shortcuts` — 一套动作，处处一致

本章导读：菜单项、工具栏按钮、快捷键提示要是同一个 `QAction`，用户改键后才能全局生效；这一节看命令表、冲突检测与持久化。

| 文件                                      | 行数 | 角色                                                 |
|-------------------------------------------|------|------------------------------------------------------|
| `framework/shortcuts/ShortcutManager.hpp` | 126  | `ShortcutSpec`、`ShortcutConflict` 与接口            |
| `framework/shortcuts/ShortcutManager.cpp` | 432  | 约 50 条标准命令、动作创建、改键、冲突检查、存取设置 |

#### `framework/shortcuts/ShortcutManager.cpp` — 命令的唯一真源（432 行）

**它解决什么问题**：一个命令会出现在菜单、工具栏、快捷键设置页、速查表四个地方；如果各自维护快捷键，改一处就漏三处。
`ShortcutManager` 为每个命令 id 只保留一份规格（标题键、分类、默认按键、当前按键），并据此创建唯一的 `QAction`。

**关键内容**：

- `kCategoryOrder` — 菜单分类顺序：file、edit、view、playback、project、tools、help。
- `kStandardSpecs[]` — 约 50 条内置命令，每条含 id、分类、i18n 标题键、默认键、描述键。默认键刻意贴近 VS Code / Blender 的习惯（
  `Ctrl+S` 保存、`Space` 播放/暂停、`F2` 重命名、`Ctrl+B` 构建等），并给了 `Ctrl+K, Ctrl+S` 这种两段式序列。
- `humanizeCommandKey()` — 从 id 自动生成英文备用标签：`action.saveAll` → `Save All`。
- `ShortcutSpec` — `defaults`（出厂默认）与 `current`（当前生效）两份列表；`current` 可以含多个备选键。
- `defineStandardActions()` — 注册全部内置命令，然后 `loadFromSettings()` 应用用户覆盖。
- `defineAction()` / `ensureAction()` — 模块可注册自己的命令；`ensureAction()` 首次调用时创建 `QAction`
  、设置文本与快捷键，之后返回同一个指针。
- `applyToAction()` — 把 `current` 转成 `QKeySequence` 列表设置给动作，文本取翻译，提示文本附上快捷键；上下文设为
  `Qt::WindowShortcut`。
- `setShortcuts()` — 改键前检查冲突：若目标键已被其它命令占用，返回错误并保持原样；成功后保存设置并发 `shortcutsChanged`/
  `shortcutApplied`。
- `conflicts()` — 用哈希表扫出所有重复绑定；`resetAction/Category/All()` 三档恢复默认。
- `loadFromSettings()` / `saveToSettings()` — 与 `EditorSettings` 的 JSON 覆盖表互转，只保存 **与默认不同**的项（含「显式清空」），并用
  `loading_` 防止加载时反触发保存；`retranslateActions()` 在语言切换后重设动作文本。

**工作流程**：注册命令表 → 建动作时按当前绑定设置 `QAction` → 用户改键先查冲突再应用并保存 → 语言切换后
`retranslateActions()` 重设文本。

```cpp
for (const ShortcutSpec &other: specs_)
{
    if (other.id == id) continue;
    for (const QString &existing: other.current)
    {
        if (wanted.contains(existing))
        {
            if (error != nullptr)
            {
                *error = QStringLiteral("%1 already uses %2")
                        .arg(i18n_.translate(other.titleKey),
                             QKeySequence::fromString(existing, QKeySequence::PortableText)
                             .toString(QKeySequence::NativeText));
            }
            return false;
        }
    }
}
```

**它和谁协作**：`MainWindow` 用 `ensureAction()` 建立菜单与工具栏；`CanvasManager::createToolbar()` 也向它要动作；设置页/快捷键编辑器用
`specs()`、`setShortcuts()`、`reset*()`；`EditorSettings` 负责落盘。

**初学者提示**：`QKeySequence::PortableText` 是跨平台的按键描述格式（`Ctrl+S`），保存到 JSON 时用它，显示时用 `NativeText`
（macOS 显示成 ⌘S）。

**小结**：命令表解决了「一处定义、处处一致」；冲突检测在改键瞬间给出反馈；只持久化差异项，让默认值将来可以安全升级。

### 6.11 `framework/theme` — 两套配色 + 给自绘控件用的调色板

本章导读：界面整体配色由 `ThemeManager` 统一给出；时间轴、画布叠层这类自绘控件也向它要颜色，因此切换主题时它们一起变。

| 文件                               | 行数 | 角色                                     |
|------------------------------------|------|------------------------------------------|
| `framework/theme/ThemeManager.hpp` | 60   | `ThemeColorRole` 枚举与接口              |
| `framework/theme/ThemeManager.cpp` | 168  | 深/浅两套调色板、Qt 调色板映射、QSS 加载 |

#### `framework/theme/ThemeManager.cpp` — 颜色从哪来（168 行）

**它解决什么问题**：原生控件由 Qt 样式系统绘制，自绘控件（`paintEvent` 里画的）只能自己取颜色。若两套颜色各自硬编码，主题切换就会出现「半新半旧」。本项目定义
17 个语义色角色（窗口、表面、边框、文字、强调、警告、错误、成功、轨道、播放头、选区、网格…），两套主题各自填一份值。

**关键内容**：

- `ThemeColorRole` — `Window`、`Surface`、`SurfaceAlt`、`Border`、`Text`、`TextDim`、`Accent`、`AccentAlt`、`Warning`、`Error`、
  `Success`、`Track`、`TrackAlt`、`Playhead`、`Selection`、`GridMajor`、`GridMinor`。
- `darkPalette()` / `lightPalette()` — 两套具体 RGB：深色是中性灰（避免纯黑与纯白、低对比边框），浅色是暖调米白，两者角色一一对应。
- `buildQtPalette()` — 把语义色映射到 `QPalette` 的各个角色（`Window`、`Base`、`Text`、`Highlight`、Disabled 组等），让原生控件跟随主题。
- `apply(app, themeName)` — 强制使用 `Fusion` 样式（跨平台一致），设置调色板，再读 `:/themes/dark.qss` 或 `light.qss`
  作为样式表；只有名字为 `light` 才用浅色，其余都归为 `dark`；最后发 `themeChanged`。
- `color(role)` / `withAlpha(role, alpha)` — 给自绘控件取色；`withAlpha` 便于画半透明选区。

**工作流程**：读取主题名 → 选调色板 → 设 Fusion 样式与 `QPalette` → 加载同名 QSS → 发 `themeChanged`，自绘控件重绘。

```cpp
void ThemeManager::apply(QApplication &app, const QString &themeName)
{
    theme_ = themeName == QStringLiteral("light") ? QStringLiteral("light") : QStringLiteral("dark");
    const Palette palette = theme_ == QStringLiteral("light") ? lightPalette() : darkPalette();
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    app.setPalette(buildQtPalette(palette));
    QFile qss(QStringLiteral(":/themes/%1.qss").arg(theme_));
    if (qss.open(QIODevice::ReadOnly)) { app.setStyleSheet(QString::fromUtf8(qss.readAll())); }
    emit themeChanged(theme_);
}
```

**它和谁协作**：`TimelineWidget`、画布叠层、曲线编辑器等自绘控件持有它并监听 `themeChanged`；启动器/设置页切换主题时调用
`apply()`；主题来自 `EditorSettings::theme()`。

**初学者提示**：`QSS`（Qt Style Sheets）语法类似 CSS，描述边距、圆角与悬停状态；`QPalette` 决定调色板角色的默认颜色，两者叠加是
Qt 换肤的常见做法。

**小结**：语义色角色把「配色」与「绘制代码」解耦；Fusion + QPalette + QSS 三层保证原生控件与自绘控件同步换肤。

### 6.12 `framework/validation` — 把工具链校验器接进界面

本章导读：工具链里有一个完整的内容校验器（检查 schema、范围、枚举、重复 id、跨文件引用），界面需要的是「扁平的问题列表」，这一节看两者中间的适配层。

| 文件                                         | 行数 | 角色                                        |
|----------------------------------------------|------|---------------------------------------------|
| `framework/validation/ValidationService.hpp` | 57   | `ValidationIssue`/`ValidationResult` 与接口 |
| `framework/validation/ValidationService.cpp` | 113  | 调用校验器、转换诊断、异常兜底              |

#### `framework/validation/ValidationService.cpp` — 校验结果的适配（113 行）

**它解决什么问题**：校验逻辑属于工具链（命令行也要用），不能塞进 Qt 界面；但界面需要 `QList<ValidationIssue>` 与
`validationFinished` 信号。因此这里做纯粹的「调用 + 转换」：不实现任何校验规则。

**关键内容**：

- `ValidationIssue` — `severity`（0 信息 / 1 警告 / 2 错误）、`code`（诊断码）、`file`、`pointer`（JSON 指针，指出文件内位置）、
  `message`。
- `ValidationResult` — 是否有效、是否严格模式、检查文件数、错误/警告数、问题列表、纯文本汇总。
- `convert(report)` — 把 `vstg::toolchains::ValidationReport` 转成本地结构，`Severity` 枚举映射成整数，逐条复制
  `Diagnostic` 字段。
- `failureResult(message)` — 构造一条 `validate.io` 错误，用于「没打开项目」这类前置失败。
- `validateProject(project)` — 用 `ContentValidationOptions`（不把警告当错误、检查纹理引用、不检查孤儿文件）构造
  `ContentValidator` 校验 `Content/` 目录，`try/catch` 兜住异常，无论成败都发 `validationFinished`；`validateFile()`
  供资源面板单文件校验。

**工作流程**：面板请求校验 → 检查项目是否打开 → 构造校验选项与校验器 → 校验内容目录 → 转换诊断 → 发 `validationFinished`
（异常也转成一条 `validate.io` 错误）。

```cpp
vstg::toolchains::ContentValidationOptions options;
options.strictWarnings = false;
options.checkTextureReferences = true;
options.checkOrphanFiles = false;
const vstg::toolchains::ContentValidator validator(options);
```

**它和谁协作**：`Project` 提供内容根目录；`ValidationPanel` 订阅 `validationFinished` 把问题列出来（错误双击可跳到对应文件）；工具链的
`content_validator.hpp` 才是规则本体。

**初学者提示**：`catch (const std::exception &)` 与 `catch (...)` 两层兜底，是为了让界面永远不因校验器抛异常而崩溃；这是「边界层必须防止底层异常穿透」的实践。

**小结**：校验规则留在工具链，界面只消费诊断列表；转换函数把两套类型隔开，使任意一层可以独立演进。

### 6.13 `framework/widgets` — 检查器、时间轴与通用小控件

本章导读：这一节是「界面零件库」：`PropertyGrid` 让检查器面板一行代码加一个属性，`TimelineWidget`
提供整套自绘时间轴，另有三件通用小控件负责颜色、二维数值与「打开文件夹」。

| 文件                                   | 行数 | 角色                                            |
|----------------------------------------|------|-------------------------------------------------|
| `framework/widgets/PropertyGrid.hpp`   | 141  | 属性表格接口声明                                |
| `framework/widgets/PropertyGrid.cpp`   | 303  | 滚动表单、各类行工厂、条件启用                  |
| `framework/widgets/TimelineModel.hpp`  | 220  | 时间轴纯数据模型（轨道/事件/id 分配），实现内联 |
| `framework/widgets/TimelineWidget.hpp` | 314  | 自绘时间轴的接口、私有状态与几何/绘制函数声明   |
| `framework/widgets/TimelineWidget.cpp` | 1480 | 绘制、命中测试、拖拽、缩放、键盘操作            |
| `framework/widgets/ColorButton.hpp`    | 72   | 颜色色块按钮声明                                |
| `framework/widgets/ColorButton.cpp`    | 128  | 自绘色块 + 透明棋盘格 + 取色对话框              |
| `framework/widgets/Vector2Edit.hpp`    | 57   | X/Y 双输入框声明                                |
| `framework/widgets/Vector2Edit.cpp`    | 83   | 两个 `QDoubleSpinBox` 的组合与静默设值          |
| `framework/widgets/PathActions.hpp`    | 96   | 路径标签与「打开文件夹」按钮声明                |
| `framework/widgets/PathActions.cpp`    | 206  | 用 `QDesktopServices` 打开文件管理器            |

#### `framework/widgets/PropertyGrid.cpp` — 检查器的行工厂（303 行）

**它解决什么问题**：十几个检查器面板都要「标签 + 输入框」的一行行控件，还要支持分区标题、整行按钮、「没有选中任何东西时整块灰掉」。与其每处重复搭建
`QFormLayout`，不如提供一个可复用的属性表格。

**关键内容**：

- 构造 — `QScrollArea`（可滚动区）+ 内容 `QWidget` + `QVBoxLayout` + `QFormLayout`（两列表单：左标签右编辑器）；
  `AllNonFixedFieldsGrow` 让输入框撑满右侧。
- 行工厂 — `addSection()`、`addLabelRow()`、`addLineEdit()`、`addSpinBox()`、`addDoubleSpinBox()`、`addCheckBox()`、
  `addComboBox()`、`addColor()`、`addVector2()`、`addButtonRow()`、`addWidgetRow()`；它们都返回控件指针，方便调用方后续改值或隐藏。
- 关键保证 — **先设值、后连接回调**：创建控件时先 `setText`/`setValue`，再 `connect`
  ，所以「构建面板」这个动作本身不会触发任何编辑回调，不会造成脏标记误报或递归刷新。
- `clear()` — 循环 `form_->takeRow(0)` 取出行，`releaseRowItem()` 先 `hide()` 再 `deleteLater()`（延迟删除）。之所以不立即
  `delete`，是因为检查器常在某个控件自己的回调里重建整个表格，同步删除会销毁仍在调用栈上的信号发送者。
- `addSection()` — 一个容器：1 像素 `SectionSeparator`（用文字色 55 透明度画线，跟随主题）+ 加粗标题。
- `setEnabledIf(predicate)` / `refreshEnables()` — 保存一个判断函数，整块内容按它启用/禁用，典型用法是「没有选中对象时置灰」。
- `setRowEnabled()` / `setRowVisible()` — 借助 `labelForField_` 哈希表同时控制标签与输入框。

**工作流程**：检查器先 `clear()` → 用行工厂逐行添加并保存控件指针 → 编辑触发回调写文档并置脏 → 选择变化时
`refreshEnables()` 或改某行可见性。

```cpp
void PropertyGrid::clear()
{
    rows_.clear();
    labelForField_.clear();
    while (form_->rowCount() > 0)
    {
        const QFormLayout::TakeRowResult row = form_->takeRow(0);
        releaseRowItem(row.labelItem);
        releaseRowItem(row.fieldItem);
    }
}
```

**它和谁协作**：每个功能模块的检查器都基于它构建；`ColorButton` 与 `Vector2Edit` 作为行控件被它创建；主题切换由 Qt
样式系统自动处理。

**初学者提示**：`QFormLayout` 是 Qt 的「标签-字段」两列表单布局；`deleteLater()` 把删除排进事件循环的下一次迭代，是「在信号回调里安全销毁对象」的标准做法。

#### `framework/widgets/TimelineModel.hpp` — 时间轴的数据形态（220 行）

**它解决什么问题**：时间轴视图要显示「几条轨道、每条轨道上若干带起止 tick 的事件」，并且编辑后要能稳定引用同一个事件（`int id`
比指针安全）。模型刻意 **不是** `QObject`：它不管理界面，只存数据，由模块拥有。

**关键内容**：

- `TimelineEvent` — `id`、`startTick`、`lengthTicks`、`label`、`color`、`selected`、`userData`（`QVariant` 存放模块自己的回指数据）；
  `endTick()` 与 `containsTick()`。
- `TimelineTrack` — 名称、颜色、`muted`、事件列表，以及 `containsEvent()`/`findEvent()`。
- `TimelineModel` — `addTrack`、`removeTrack`、`isValidTrack`、`track(index)`、`setLengthTicks`（默认 3600）、`setTickRate`（默认
  60 tick/秒）、`addEvent`、`removeEvent`、`findEvent`、`trackOfEvent`、`nextEventId`。
- 全部实现写成 `inline` 放在头文件底部，避免为这么小的容器另开一个 `.cpp`。
- id 策略：`addEvent` 遇到负数 id 就分配新 id；调用方显式给 id 时把 `nextEventId_` 推到它之后，保证 id
  单调递增、永不复用，这样「旧选中项」不会误指到新事件。
- 越界轨道返回一个共享的空轨道对象，让绘制与迭代代码不必层层判空。

**工作流程**：模块 `addTrack()` 建轨 → `addEvent()` 分配 id 并夹紧时间 → 视图读取、模块修改 → 删除时 `removeEvent()` →
随后调用视图的 `refresh()`。

```cpp
inline int TimelineModel::addEvent(int trackIndex, TimelineEvent event)
{
    if (!isValidTrack(trackIndex)) { return -1; }
    if (event.id < 0) { event.id = nextEventId_++; } else if (event.id >= nextEventId_)
    {
        nextEventId_ = event.id + 1;
    }
    ...
}
```

**它和谁协作**：模块创建并修改它（配合自己的撤销栈），然后调用 `TimelineWidget::refresh()`；视图只读，并通过信号报告手势，从不直接改模型。

**初学者提示**：`QVariant` 是能装多种类型的值容器；这里用 `userData` 让通用时间轴携带具体模块的数据。

#### `framework/widgets/TimelineWidget.cpp` — 自绘时间轴（1480 行）

**它解决什么问题**：STG 关卡的结构是「时间 → 事件」，用普通列表控件无法表达。这里用 `QPainter`
从零画一个专业时间轴：自适应标尺、多轨事件块、播放头、缩放、框选、拖拽改时间、跨轨移动。

**关键内容**：

- 常量 — 左侧栏宽 160、标尺高 28、行高 30、最小事件宽 6、最大缩放 32 像素/tick、最小标尺间距 64 像素。
- 构造 — 打开鼠标跟踪、强焦点、`WA_OpaquePaintEvent`；创建横向/纵向 `QScrollBar` 并接到视图偏移；监听
  `ThemeManager::themeChanged` 触发重绘。
- 坐标换算 — `tickToX()`、`xToTick()`、`trackY()`、`trackAt()`、`eventRect()`、`hitTest()`（从后往前命中，因为后画的事件在上层）。
- 视图 — `fitZoom()`、`zoomAround(anchorTick, factor)`（以光标为锚点缩放）、`clampView()`、`setTickRange()`、
  `visibleTickRange()` 与滚动条同步。
- 标尺 — `labelStepTicks()` 从「1、2、5、10… tick」与「1、2、5、10… 秒」两组候选里挑出第一个足够宽（≥64 像素）的步长；
  `minorStepTicks()` 再按 5/4/2 细分；`tickLabel()` 把 tick 换算成 `分:秒`（必要时带百分秒）。
- 绘制管线 — `paintEvent()` 依次画：轨道底色 → 网格 → 事件块 → 左侧栏 → 标尺 → 播放头 → 框选/悬停叠层；`repaintPlayhead()`
  只重绘播放头相关条带，保证播放时流畅。
- 交互 — `DragMode` 五种状态：`None`、`Playhead`（标尺拖动）、`MoveEvents`（拖事件块，带吸附与跨轨）、`RubberBand`（空白处框选）、
  `Pan`（中键平移）；`Ctrl+滚轮` 缩放（`1.0015^delta`）、`Shift+滚轮` 横向平移、普通滚轮纵向滚动。
- 信号 — `playheadMoved`/`playheadReleased`、`eventSelected`/`selectionChanged`、`eventDoubleClicked`、`eventMoved`/
  `eventDragPreview`、`contextMenuRequested`、`deleteRequested`、`zoomChanged`、`visibleRangeChanged`。
- 主题回退 — 未传 `ThemeManager` 时使用内置深色调色板，控件可独立使用。

```cpp
int TimelineWidget::labelStepTicks() const
{
    const int tickRate = qMax(1, model_ != nullptr ? model_->tickRate() : 60);
    const double actualZoom = zoom_ > 0.0 ? zoom_ : 1.0;
    QList<int> candidates;
    for (int step: {1, 2, 5, 10, 15, 20, 30, 50}) { if (step < tickRate) { candidates.append(step); } }
    for (int multiplier: {1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1200, 1800, 3600, 7200}) { ... }
    for (int step: candidates) { if (double(step) * actualZoom >= kMinLabelSpacing) { return step; } }
    ...
}
```

**工作流程**：模型提供轨道与事件 → 视图按 `zoom_` 与 `viewStartTick_` 换算几何 → 每一帧绘制 → 鼠标手势改的是
**视图内部的预览状态**并发出信号 → 模块据此修改模型（可撤销）→ 模块调用 `refresh()` → 视图重绘新数据。

**它和谁协作**：`TimelineModel` 与 `ThemeManager` 是它的两个输入；各模块的 `timelineWidget()` 返回它；`CanvasManager` 的
`playbackTick` 信号驱动 `setPlayhead(tick, fraction)`，让播放头与画布同步。

**初学者提示**：`QPainter` 是立即模式绘图接口，每个 `paintEvent` 从头画一遍；`QScrollBar`
在这里只作视图偏移控制器，这种「自绘 + 滚动条代理」是大型自定义控件的常见结构。推荐按「几何换算 → paintEvent → 鼠标事件 →
键盘/滚轮」的顺序阅读。

#### 小控件：`ColorButton`、`Vector2Edit`、`PathActions`

| 文件                                                    | 作用与关键点                                                                                                                                                                                                                                                                                                   |
|---------------------------------------------------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `framework/widgets/ColorButton.hpp` / `ColorButton.cpp` | `ColorButton` 继承 `QPushButton`，自绘圆角色块 + 十六进制文本（半透明时画棋盘格）；点击打开 `QColorDialog`。`setColor()` 静默不发信号（避免检查器刷新时回调循环），只有用户取色才发 `colorChanged`；`setAlphaEnabled(false)` 强制不透明。                                                                      |
| `framework/widgets/Vector2Edit.hpp` / `Vector2Edit.cpp` | `Vector2Edit` 把两个 `QDoubleSpinBox`（带 `X `/`Y ` 前缀）并排；任一变化时 `emitValue()` 合并成一个 `QPointF` 信号；`setValue()` 用 `QSignalBlocker` 与 `updating_` 标志静默更新；`setRange()` 自动交换反了的上下限。                                                                                          |
| `framework/widgets/PathActions.hpp` / `PathActions.cpp` | `openInFileManager()` 用 `QDesktopServices::openUrl(QUrl::fromLocalFile(...))` 打开系统文件管理器（传文件则打开其所在目录）；`OpenFolderButton` 是扁平文件夹图标按钮，路径为空或不存在时自动禁用；`PathLabel` 是中间省略、可点击、内嵌按钮的路径行，语言切换时 `retranslate()`；`createPathRow()` 是便捷工厂。 |

**小结**：检查器由 `PropertyGrid` 的行工厂拼装；时间轴由 `TimelineModel`（数据）+ `TimelineWidget`
（视图）分离；颜色、二维值、路径三件小控件把常见交互收敛成可复用部件。
**时间轴与检查器都不直接改数据，只发信号，由模块负责写入与撤销。**

### 6.14 `platform/vulkan` — Qt 与 Vulkan 的唯一桥

本章导读：上一节讲「谁画、画什么」，这一节讲「画到哪」：一块 `QWindow` 接管 Vulkan 表面，用固定 60 Hz 时钟推进预览并渲染所有编辑器画面。

| 文件                               | 行数 | 角色                                     |
|------------------------------------|------|------------------------------------------|
| `platform/vulkan/CanvasWindow.hpp` | 173  | `CanvasWindow` 接口、信号与渲染状态成员  |
| `platform/vulkan/CanvasWindow.cpp` | 540  | 渲染器初始化、帧循环、叠层绘制、指针转发 |

#### `platform/vulkan/CanvasWindow.cpp` — 渲染循环与表面交接（540 行）

**它解决什么问题**：Vulkan 与窗口系统的接合是全书最底层的一段：Qt 负责创建 `VkInstance` 和 `VkSurfaceKHR`（表面），引擎负责
`VkDevice`、交换链（swapchain，一组轮换呈现的图像）、渲染通道（render pass）与管线（pipeline）。中间必须有人把两边的句柄交给对方，并驱动「每
16 毫秒一帧」。

**关键内容**：

- 构造 — `setSurfaceType(QSurface::VulkanSurface)` 并绑定 `QVulkanInstance`；创建 16 ms 的 `QTimer`（`Qt::PreciseTimer`
  ），超时调用 `renderFrame()`。
- `ensureRenderer()` — 延迟初始化：等窗口已显示（`isExposed()`）且尺寸有效，用 `QVulkanInstance::surfaceForWindow()` 拿到表面；组装
  `vstg::gfx::ExternalVulkanContext`（实例、表面、两个 `vkGet*ProcAddr` 函数指针，转成 `void*` 交给引擎）；组装 `SurfaceState`
  （像素尺寸、DPI 缩放、是否可见）；调用 `renderer_.initializeExternal(...)`；随后创建 `AssetManager`（加载纹理）与`FontLibrary`
  ；成功后发 `initialized(true)` 并通知 `CanvasManager`。
- 失败路径 — 不崩溃：记录 `lastError_`，发 `initialized(false, error)` 与 `statusChanged`，画布显示占位文字。
- `renderFrame()` — 整个预览循环：
    1. 若未初始化则尝试初始化；
    2. `updateSurfaceState()`（尺寸变化或隐藏时通知渲染器）；
    3. 用 `QElapsedTimer` 算 `delta`，限制在 0–0.1 秒（防止断点/卡顿后一次补太多）；
    4. 未暂停时按固定步长累积：`accumulator_ += delta * speed_`，每满 `1/60` 秒就 `++tick_` 并调用
       `scene_->advance(tick_)`， **每帧最多补 8 个 tick**（`kMaxCatchUpTicks`，超出就丢弃积压，避免雪崩）；
    5. `beginFrame(清屏色)` → 应用内容变换 → `scene_->draw()` → 恢复变换 → `drawOverlays()`（编辑器叠层）→ `endFrame()`；
    6. 发 `playbackTick(tick_, accumulator_/kTickSeconds)` 给时间轴；每 0.5 秒统计一次 FPS 发 `frameStats`，并取场景的
       `statusLine()`。
- `drawOverlays()` — 用 `Renderer2D` 画：每 60 像素的网格与中心十字、5% 内缩安全区框、画布边框、右下角状态文字（播放状态、分辨率、缩放模式、tick、FPS）、暂停时的
  `PAUSED`。
- 指针转发 — `sendPointer()` 用 `renderer_.mapWindowToLogical()` 把窗口像素坐标（除以 DPR）换算成逻辑播放区坐标，再调场景的
  `onPointerPress/Move/Release`；拖动时移出边界也继续转发，让手势能收尾。
- `setScene()` — 先 `onDetached()` 旧场景，再 `onAttached(services)` 新场景并 `seek(tick_)`，最后请求一帧；同一场景重复设置时只更新服务。
- `shutdownRendering()` — 停表、停定时器、放弃场景指针； **必须在模块销毁之前调用**，否则窗口析构期间的一帧会解引用已销毁的场景（文件注释记录了退出时的
  0xC0000005 崩溃）。
- `applyDisplaySettings()` 把逻辑宽高与缩放模式推给渲染器。

**工作流程**：窗口显示 → `ensureRenderer()` 用 Qt 提供的实例与表面初始化引擎渲染器 → 定时器每 16 ms 调 `renderFrame()` →
固定步长推进场景 → 绘制场景与编辑器叠层 → 呈现；退出前 `shutdownRendering()` 冻结时钟。

```cpp
accumulator_ += delta * speed_;
int steps = 0;
while (accumulator_ >= kTickSeconds && steps < kMaxCatchUpTicks)
{
    accumulator_ -= kTickSeconds;
    ++tick_;
    if (scene_ != nullptr) { scene_->advance(tick_); }
    ++steps;
}
if (steps == kMaxCatchUpTicks) { accumulator_ = 0.0; }
```

这是**固定步长（fixed timestep）**的经典写法：游戏逻辑固定按每秒 60 次推进，与显示器实际帧率解耦，因此慢机器上逻辑不会变慢，快机器上也不会变快。

**它和谁协作**：`CanvasManager` 创建它并持有；`PreviewScene` 被它每帧调用；引擎的 `Renderer2D`、`AssetManager`、`FontLibrary`
通过 `initializeExternal()` 挂到 Qt 提供的实例/表面上；主窗口把它包成 widget 放进布局。

**初学者提示**：`QWindow` 是原生窗口，`QExposeEvent`/`QResizeEvent` 标记「第一次可画」「尺寸改变」的时机；
`QVulkanInstance::surfaceForWindow()` 完成 Qt 与 Vulkan 的第一次握手。`reinterpret_cast<void *>(instance_->vkInstance())`
是为了不把 Vulkan 类型泄漏给引擎接口。

**小结**：`CanvasWindow` 是 Qt 与 Vulkan 的唯一接合点；固定 60 Hz 时钟保证预览与运行时一致；渲染顺序是「场景 →
编辑器叠层」；关闭顺序（先停渲染、再销毁场景、最后释放实例）是退出稳定的关键。 **任何编辑器都不需要、也不允许自己创建 Vulkan
表面。**

### 6.15 `app` 应用外壳

本章导读：这一节讲 Designer 程序的“外壳”：从哪个函数启动、启动器（launcher）与主窗口（main
window）如何轮流出现、菜单和停靠面板（dock）在哪里创建。读完就能把入口、应用对象、启动器和主窗口串成一条线。

**文件地图**

| 文件                                   | 行数 | 作用                                                                            |
|----------------------------------------|------|---------------------------------------------------------------------------------|
| `designer/app/main.cpp`                | 46   | 程序入口：创建 `QApplication`，初始化并启动 `DesignerApplication`，进入事件循环 |
| `designer/app/CanvasGlyphs.hpp`        | 36   | 画布播放控制按钮使用的 Unicode 图标常量                                         |
| `designer/app/DesignerApplication.hpp` | 170  | 应用对象声明：拥有全部编辑器服务、启动器与主窗口                                |
| `designer/app/DesignerApplication.cpp` | 605  | 服务装配、会话恢复、新建/打开/关闭项目、退出清理与自动化开关                    |
| `designer/app/LauncherWindow.hpp`      | 182  | 启动器窗口声明：项目、设置、关于三页                                            |
| `designer/app/LauncherWindow.cpp`      | 1066 | 启动器界面、最近项目列表、右键菜单、重命名与删除项目                            |
| `designer/app/MainWindow.hpp`          | 311  | 主窗口声明：菜单、动作、停靠面板、画布中央区、全屏状态                          |
| `designer/app/MainWindow.cpp`          | 1989 | 主窗口的全部装配，以及项目、文档、模块切换、全屏与窗口状态逻辑                  |

合计 8 个文件、约 4,400 行，是整个 Designer 的“骨架”：具体编辑功能在模块（6.18 起）里，把它们拼成应用的工作在这里完成。

#### 先认识本章用到的 Qt 概念

下面这些概念会在本节反复出现，先建立印象，读代码时就不会被术语打断。

- **控件（widget）**：可见元素都继承自 `QWidget`，按钮、标签、输入框、表格都是控件；窗口本身也是控件，只是没有父控件。
- **布局（layout）**：控件交给布局管理器摆放：`QVBoxLayout` 竖排、`QHBoxLayout` 横排、`QFormLayout` 排“标签 + 输入框”、
  `QGridLayout` 排网格，窗口缩放时自动重算。
- **信号与槽（signal/slot）**：Qt 的对象通信机制。一个对象发信号（如按钮的 `clicked`），另一个对象的槽函数被自动调用；
  `QObject::connect(发出者, &类::信号, 接收者, &类::槽)` 建立连接，之后不需要轮询。
- **`QObject` 与 `Q_OBJECT`**：`QObject` 是 Qt 对象模型基类，提供信号槽、父子对象自动析构；类里写 `Q_OBJECT`
  宏，元对象编译器（moc）才会生成信号槽代码。
- **动作（`QAction`）**：一个“命令”的抽象，可同时挂到菜单、工具栏和快捷键，保存文字、图标、勾选与可用状态；改一处所有入口同步。
- **主窗口与停靠面板（`QMainWindow` / `QDockWidget`）**：`QMainWindow` 带菜单栏、状态栏和停靠区；`QDockWidget`
  是可拖动、浮动、可叠成标签页的面板。
- **设置（`QSettings`）与 Qt 资源系统**：`QSettings` 是跨平台键值存储，保存用户配置；`:/` 开头的虚拟路径把图标、翻译
  JSON、样式表（QSS）编译进可执行文件，如 `:/icons/app.png`。

#### `designer/app/main.cpp` — 程序入口（46 行）

**它解决什么问题**：任何 C++ 程序都要有一个 `main` 函数。这个文件负责三件事：把 Qt 应用对象建起来、把应用身份信息（组织名、版本、图标）设置好、把真正的应用对象
`DesignerApplication` 启动起来并在退出时清理。

**关键内容**：

- `main()` — 唯一全局函数：创建 `QApplication` → 设置身份信息 → 构造并 `initialize()` `DesignerApplication` → `start()` →
  `exec()` → `shutdown()`。
- `QApplication app(argc, argv)` — 每个 Qt 图形程序有且只有一个，接管命令行参数、字体、DPI、事件分发。
- `setOrganizationName()` / `setApplicationName()` / `setApplicationVersion()` — 决定 `QSettings` 的配置目录与系统显示名；版本优先用构建注入的
  `VSTG_DESIGNER_VERSION`，未定义时退回 `"2.0.0"`。
- `app.setQuitOnLastWindowClosed(false)` — Qt 默认“最后窗口关闭即退出”，但启动器和主窗口会互相隐藏，真正退出交给
  `DesignerApplication::requestQuit()`。
- `QApplication::setWindowIcon(QIcon(":/icons/app.png"))` — 任务栏与窗口图标，来自编译进程序的资源。
- `DesignerApplication::prepareVulkanEnvironment()` — 在任何 Vulkan 对象创建前调用，照顾 macOS 上 Qt 找不到 Vulkan
  动态库的情况。

**工作流程**：

```cpp
QApplication app(argc, argv);
QCoreApplication::setOrganizationName(QStringLiteral("VulkanSTG"));
QCoreApplication::setApplicationName(QStringLiteral("VulkanSTG_Designer"));
// …（设置版本、显示名、桌面文件名）
app.setQuitOnLastWindowClosed(false);
QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));

vstg::designer::DesignerApplication designer(app);
QString error;
if (!designer.initialize(&error)) { /* 弹错误框 */ return 1; }
designer.start();
const int exitCode = app.exec();
designer.shutdown();
return exitCode;
```

1. 创建 `QApplication`，设置组织名、应用名、版本、显示名、桌面文件名。
2. 关闭“最后窗口关闭即退出”，设置图标，并在 macOS 上准备 Vulkan 动态库路径。
3. 构造 `DesignerApplication` → `initialize()`（失败弹框返回 1）→ `start()` 决定先显示启动器还是恢复上次项目。
4. `app.exec()` 进入事件循环；返回后 `shutdown()` 有序清理，返回退出码。

**它和谁协作**：它只依赖 `app/DesignerApplication.hpp`。所有窗口、服务、对话框都由 `DesignerApplication`
间接创建，所以入口文件能保持很短——这是“入口只做装配，不写业务”的好例子。

**初学者提示**：这个文件最适合作为读整个 Designer 的起点。注意 `app.exec()` 是一个阻塞调用：它直到程序退出才返回，因此
`shutdown()` 写在它后面，而不是写在 `start()` 里。

#### `designer/app/DesignerApplication.hpp` / `.cpp` — 应用对象（170 + 605 行）

**它解决什么问题**：Qt 程序里需要有唯一的地方持有全局服务（设置、语言、主题、快捷键、画布、项目、资源数据库、文档管理器、模块注册表、构建器、校验服务），并决定“现在显示启动器还是主窗口”。
`DesignerApplication` 就是这个“总装车间”：把十几个互不认识的部件按依赖顺序创建、连接、启动和销毁，让两个窗口不必互相查找。

**关键内容**：

- 构造函数 — 按固定顺序创建服务：先 `EditorSettings`（读取配置），再 `LanguageManager`（按配置设语言）、`ThemeManager`（应用主题）、
  `ShortcutManager`（注册标准动作），然后 `CanvasManager`、`Project`、`AssetDatabase`、`DocumentManager`、`ModuleRegistry`
  （注册内置模块），最后 `BuildRunner`、`ValidationService`；全部由 `std::unique_ptr` 成员持有。
- `initialize(QString *error)` — 创建隐藏的 `MainWindow` 并 `initialize()`；把服务装进 `EditorContext` 交给模块初始化；创建
  `LauncherWindow`；连接三条全局信号：语言变化写回设置并 `retranslate()`、主题变化保存、项目打开时记录“上次项目”。
- `start()` — 解析自动化命令行开关（`--project`、`--new-project`、`--launcher`、`--open-dialog`、`--ui-screenshot`、
  `--exit-after` 等，供文档截图与冒烟测试使用），再按三种情况选启动窗口：指定 `--launcher`
  就显示启动器；有项目类自动化就显示主窗口；否则按会话规则恢复上次项目或显示启动器。
- `shouldRestoreLastProject()` / `persistSession()` — 会话规则：只有“启动行为设为恢复”且“上次退出时项目开着”且
  `project.vstg.json` 仍存在，才自动恢复；否则一律回启动器。
- `newProject()` / `openProjectDialog()` / `openProject()` / `closeProjectToLauncher()` — 项目生命周期四个入口，都先
  `window_->confirmDiscardChanges()` 处理未保存修改，再操作 `Project`，成功后才切换窗口、写最近项目并显示状态提示。
- `requestQuit()` — 退出前询问未保存修改、保存窗口布局与会话，最后 `QCoreApplication::quit()`；`quitting_` 标志防止重复询问。
- `shutdown()` — 严格顺序清理：保存窗口状态与会话 → `canvas_->prepareShutdown()` 停画布 → 关闭模块 → 关闭项目 →
  删除启动器与主窗口 → `canvas_->finalizeShutdown()` 释放 Vulkan。注释说明顺序错误会在析构时崩溃（0xC0000005）。

**工作流程**：一次“打开项目”的完整路径是：

```cpp
if (!window_->confirmDiscardChanges(parent)) { return false; }
QString error;
if (!project_->open(path, &error)) { /* 弹框 */ return false; }
const QString root = project_->rootPath();
settings_->addRecentProject(root);
settings_->setLastProject(root);
settings_->setLastProjectWasOpen(true);
settings_->save();
showMainWindow();
window_->showStatus(tr("Project opened: %1").arg(project_->name()), 4000);
```

1. `MainWindow`（或菜单、启动器）把请求交给 `DesignerApplication`。
2. `confirmDiscardChanges()` 检查文档和模块是否有未保存内容，有则弹出保存/放弃/取消。
3. `Project::open()` 读取清单并加载内容库；失败弹框返回 `false`。
4. 更新最近项目与“上次项目”设置并保存，然后 `showMainWindow()`（隐藏启动器、显示主窗口）。
5. `LauncherWindow::refreshProjects()` 刷新列表，状态栏提示“项目已打开”。

**它和谁协作**：上游是 `main.cpp` 和两个窗口；下游是 `framework/` 下的全部服务，以及 `dialogs/NewProjectDialog`。
`MainWindow`、`LauncherWindow` 都通过引用拿到它的服务，不自己 `new` 服务，这保证整个进程只有一份设置、一份项目、一份画布。

**初学者提示**：读 `.cpp` 时建议按“构造函数 → initialize → start → 项目函数 → shutdown”的顺序读。`start()`
里的命令行自动化分支很长，但逻辑只是“给文档截图工具用的后门”，第一遍可以只看会话恢复那段
`if (launcherRequested) … else if (mainWindowRun) … else …`。

#### `designer/app/LauncherWindow.hpp` / `.cpp` — 启动器（182 + 1066 行）

**它解决什么问题**：用户双击程序后，如果直接打开一个空白的编辑器会不知所措。启动器就是 JetBrains 风格 IDE
的欢迎页：左边是项目、设置、关于三个导航项，右边用 `QStackedWidget`
（一叠页面，只显示当前页）显示对应内容。项目页列出最近打开过的项目，并提供新建、打开、搜索、右键操作；设置页直接嵌入
`SettingsPanel`；关于页嵌入 `HelpCenter`。这样一个窗口就覆盖了“还没进入项目”时的所有操作。

**关键内容**：

- 窗口常量 — 固定 960×640（`static_assert` 强制 3:2），侧栏 200 px、项目行高 66 px；`kWindowAnchorWidth = 768` 让加宽只向右生长。
- `buildUi()` / `buildSidebar()` / `buildProjectsPage()` / `buildSettingsPage()` / `buildAboutPage()` — 逐块搭界面。侧栏用
  `QButtonGroup` 保证三个导航按钮互斥，点哪个就 `switchPage()` 切到对应页。
- `ProjectRow` — 文件内私有类（不是 `QObject`，用 `std::function` 回调，所以不需要
  moc）：显示项目首字母徽章、名称、路径、元信息和一个“⋯”按钮；双击或回车打开，单击选中，右键弹菜单，悬停切换样式。`ElidedLabel`
  负责把长路径省略成“中间用 …”。
- `rebuildProjectRows()` — 清掉旧行，遍历 `EditorSettings::recentProjects()`，用 `Project::summarize(path, locale)`
  取得显示名、引擎版本、修改时间；无效项目跳过，保留之前选中项，最后应用搜索过滤。
- `renameProject()` / `revealProject()` / `copyProjectPath()` / `removeProject()` / `deleteProject()` —
  右键菜单对应的操作。删除最谨慎：先比较 canonical 路径确认不是当前打开的项目，再用把 Yes/No 改写成 Delete/Cancel
  的确认框，删除成功后同步清理最近列表与“上次项目”设置。
- `updateDeleteShortcutState()` — macOS 用 Cmd+Delete、其他平台用 Ctrl+D 删除选中项目；焦点在搜索框时必须禁用，否则会抢走系统删行快捷键。

**工作流程**：从“显示启动器”到“打开最近项目”：

```cpp
// 删除快捷键：macOS 主 Delete 键在 Qt 里报告为 Key_Backspace
QKeySequence projectDeleteShortcut()
{
#ifdef Q_OS_MACOS
    return QKeySequence(Qt::CTRL | Qt::Key_Backspace);
#else
    return QKeySequence(Qt::CTRL | Qt::Key_D);
#endif
}
```

1. `DesignerApplication::start()` 调用 `showLauncher()` → `launcher_->refreshProjects()`、`launcher_->present()`。
2. `refreshProjects()` → `rebuildProjectRows()` 把设置里的最近项目变成 `ProjectRow` 控件，并默认选中第一行。
3. 用户双击某行 → `openProject(path)` → `app_.openProject(path, this)`；成功则应用切到主窗口，启动器隐藏。
4. 用户右键“Delete Project…” → `deleteProject()` 做三重确认（路径保护、对话框、删除结果），然后刷新列表。
5. 用户点“Settings”页 → 直接显示嵌入的 `SettingsPanel`，底部“Apply”把改动写入设置。
6. 用户关闭窗口 → `closeEvent()` 询问退出。

**它和谁协作**：它调用 `DesignerApplication` 处理项目会话，调用 `SettingsPanel`、`HelpCenter` 显示设置与帮助，调用`Project`/
`ProjectFolder` 做摘要、重命名、删除，调用 `PathActions::openInFileManager()` 打开文件管理器。主题变化时它用
`tintedSvgIcon()` 重新给图标上色：`QSvgRenderer` 渲染到 `QPixmap`，再用 `SourceIn` 合成模式填色，一张单色线稿就适配明暗主题。

**初学者提示**：私有辅助类都在匿名命名空间里，先读后半部分的 `LauncherWindow::` 成员函数，再回看 `ProjectRow` 的绘制与事件处理会更轻松。

#### `designer/app/MainWindow.hpp` / `.cpp` — 主窗口（311 + 1989 行）

**它解决什么问题**：编辑项目时，用户需要菜单栏、快捷键、状态栏、项目面板、检查器、时间轴/日志/校验面板，以及中央唯一的 Vulkan
画布。`MainWindow` 是这些部分的“总装图”：创建菜单与动作、布置 `QDockWidget`
、把画布置入中央区域、连接模块与文档路由、管理全屏与窗口布局。它不实现具体编辑器逻辑——那些在模块里，主窗口只负责“展示与路由”。

**关键内容**：

- `createServicesContext()` — 把 `DesignerApplication` 的所有服务指针和三个回调（`status`、`error`、`executeAction`）装进
  `EditorContext`，模块通过这个结构体访问编辑器，不直接依赖主窗口。
- `initialize()` — 固定装配顺序：`createActions()` → `createMenus()` → `createToolbars()` → `createDocks()` →
  `createCanvas()` → `createStatusBar()` → 五组 `connect*Actions()` → `restoreWindowState()`
  ；随后修正旧布局遗留（隐藏传统画布工具栏、把编辑器切换栏放回右侧顶部），并处理 `VSTG_UI_FULLSCREEN_PREVIEW` 环境变量的自动化测试。
- `createActions()` — 通过 `ShortcutManager::ensureAction(id, this)` 批量创建四十余个动作，id 形如 `file.newProject`、
  `edit.undo`、`view.fullscreen`、`playback.playPause`；菜单、工具栏、快捷键共用同一批 `QAction`，快捷键自定义后处处生效。另建只在全屏时启用的
  `Escape` 动作 `view.exitFullscreen`。
- `createDocks()` — 左侧项目面板；右侧检查器与“模块面板”叠成标签页；底部时间轴、构建日志、校验面板依次叠成标签页；并把
  `ProjectPanel` 的六个信号接到文档路由与导入槽（`duplicateDocumentRequested` 目前没有接线）。
- `createCanvas()` — 中央区域是竖向布局：34 px 画布标题栏（编辑器名、文档名、分辨率快捷下拉、全屏按钮）+
  `CanvasManager::widget()` 的 Vulkan 画布 + 32 px 播放控制脚栏。启动时从 `EditorSettings` 恢复网格/安全区/FPS/V-Sync/逻辑分辨率/缩放，并
  `setPaused(true)`。
- `activateModule(id)` — 切换编辑器的核心：旧模块 `onDeactivated()` → `modules().setActiveModule(next)` → 把新模块三个面板
  `addWidget()` 进对应 `QStackedWidget`（模块持有控件，栈只换父对象，因此状态保留）→ 更新停靠标题与菜单勾选 → 画布
  `setPreviewScene()` → `next->onActivated()`。
- `openDocument(type, id)` / `createDocument(type)` / `deleteDocument(type, id)` — 文档路由：找到能编辑该类型的模块 → 模块
  `openDocument()` → 激活模块 → `DocumentManager` 登记（含保存回调）→ 项目面板选中 → 画布刷新；删除前用
  `AssetDatabase::usagesOf()` 提示“还被哪些地方引用”。
- `setFullscreenPreview(enabled)` — F11 全屏预览：进入前保存窗口布局、窗口状态、停靠面板/工具栏/菜单栏/状态栏可见性、是否最大化、当前焦点；隐藏所有装饰并
  `showFullScreen()`；退出时逐项恢复。`changeEvent()` 处理系统强制退出全屏（如 macOS 绿色按钮）。
- 生命周期槽 `onProjectOpened()` / `onProjectClosed()` / `onProjectContentChanged()` —
  项目打开时把项目交给资源数据库、面板、画布和所有模块并自动打开第一个关卡；关闭时反向清理。
- `showManual()` / `showSettings()` / `showResolutionTest()` / `showShortcutEditor()` / `showCheatSheet()` /
  `showAbout()` — 打开各对话框；快速切换是现场用 `QDialog` + `QListWidget` 搭的“按名字跳文档”小窗口。

**工作流程**：以“切换编辑器模块”为例：

```cpp
if (previous != nullptr) { previous->onDeactivated(); /* 取消勾选旧动作 */ }
app_.modules().setActiveModule(next);
QWidget *inspector = next->inspectorWidget();
if (inspector != nullptr)
{
    if (inspectorStack_->indexOf(inspector) < 0) { inspectorStack_->addWidget(inspector); }
    inspectorStack_->setCurrentWidget(inspector);
    inspectorDock_->setWindowTitle(localizedDockTitle(next, next->inspectorTitleKey()));
    inspectorDock_->show();
}
// …（时间轴与附加面板按同样方式换页）
app_.canvas().setPreviewScene(next->previewScene());
next->onActivated();
```

1. 用户点击右侧顶部切换栏的某个图标（或菜单里的编辑器工具），触发 `activateModule(id)`。
2. 旧模块收到 `onDeactivated()`，它的切换按钮取消勾选；`ModuleRegistry` 记录新活动模块。
3. 新模块的检查器、时间轴、附加面板被放进对应 `QStackedWidget` 并设为当前页，停靠面板标题改成模块标题。
4. 画布把预览场景换成新模块的场景，模块收到 `onActivated()` 做自己的刷新。
5. 画布标题栏、窗口标题、状态栏同步更新。

**它和谁协作**：它是所有框架服务的“使用方”：`CanvasManager`（画布）、`DocumentManager`（打开的文档）、`ModuleRegistry`（模块）、
`AssetDatabase`（素材索引）、`ValidationService`（校验）、`BuildRunner`（构建）、`ShortcutManager`（动作与快捷键）、`EditorSettings`
（窗口与画布偏好）。所有对话框从它这里被打开，模块面板从它这里被挂进停靠区。

**初学者提示**：这个文件近 2,000 行，第一遍不要逐行读。先看 `initialize()` 了解装配顺序，再看 `createDocks()` 和
`createCanvas()` 想象界面结构，然后读 `activateModule()` 和 `openDocument()` 理解“路由”，最后再看全屏与窗口状态这两个独立的复杂点。

#### `designer/app/CanvasGlyphs.hpp` — 播放控制图标（36 行）

**它解决什么问题**：画布下方的“回到开头、播放/暂停、单步”按钮需要图标。用图片资源要为明暗两套主题各维护一套素材；这里改成
UTF-8 Unicode 字符常量，交给字体渲染，换色由 QSS 负责。头文件注释明确写着“要换图标只改这里”。

**关键内容**：`kRewindGlyph`（↺ 回到开头）、`kPlayGlyph`（▶ 播放）、`kPauseGlyph`（两个 ❚ 暂停）、`kStepGlyph`（⏭ 单步）四个
`inline constexpr char[]` 常量；`inline constexpr` 让它们在头文件里只定义一次、编译期内联，不需要单独的 `.cpp`。

**工作流程**：`createCanvasFooter()` 用 `QString::fromUtf8(glyphs::kRewindGlyph)` 等把字符设成三个 `QToolButton` 的文字并绑定
`playback.restart`/`playPause`/`step` 动作；`updateCanvasHeader()` 再按勾选状态在 `kPlayGlyph` 与 `kPauseGlyph`
间切换，并同步提示与可用状态。

**它和谁协作**：只被 `MainWindow.cpp` 包含；按钮样式由 `resources/themes/*.qss` 中 `#canvasFooter QToolButton` 与对象名
`canvasRestart`、`canvasPlayPause`、`canvasStep` 控制。

**初学者提示**：这是“数据与代码分离”的最小示例：改一个字符常量就能改整个应用的播放图标，不必动布局或逻辑。

**小结 / Recap**

- `main.cpp` 只做五件事：建 `QApplication`、设置身份、准备 Vulkan 环境、初始化并启动 `DesignerApplication`、退出后清理。
- `DesignerApplication` 独占全部服务，负责“启动器 ⇄ 主窗口”的会话切换、项目生命周期和有序销毁；它决定了下次启动是恢复项目还是显示欢迎页。
- `LauncherWindow` 是进入项目前的柜面：最近项目列表、搜索、右键菜单（含删除项目的多重保护）、内嵌设置与帮助。
- `MainWindow` 是进入项目后的总装图：动作、菜单、停靠面板、中央 Vulkan 画布、模块切换、文档路由、全屏预览与窗口布局持久化。

### 6.16 `app/dialogs` 对话框

本章导读：这一节讲 Designer
里所有“临时任务”窗口：新建项目、设置、分辨率模拟、快捷键、操作手册与关于页。它们共享翻译绑定、几何持久化、配色等基础设施，先读共同骨架，再按“项目 →
设置 → 画布 → 快捷键 → 帮助”的顺序看。

**文件地图**

| 文件                                                | 行数 | 作用                                                       |
|-----------------------------------------------------|------|------------------------------------------------------------|
| `designer/app/dialogs/DialogSupport.hpp`            | 226  | 纯头文件工具集：翻译绑定、对话框几何保存、配色、快捷键文本 |
| `designer/app/dialogs/NewProjectDialog.hpp`         | 131  | 新建项目表单声明与访问器                                   |
| `designer/app/dialogs/NewProjectDialog.cpp`         | 512  | 新建项目表单：名称、ID、位置、模板、引擎打包、分辨率、校验 |
| `designer/app/dialogs/SettingsPanel.hpp`            | 159  | 可复用设置面板声明（五个标签页）                           |
| `designer/app/dialogs/SettingsPanel.cpp`            | 709  | 设置面板实现：即时生效项与暂存项的分离、应用逻辑           |
| `designer/app/dialogs/SettingsDialog.hpp`           | 62   | 独立设置窗口声明                                           |
| `designer/app/dialogs/SettingsDialog.cpp`           | 89   | 用 OK/Cancel/Apply 包住 `SettingsPanel` 的薄壳             |
| `designer/app/dialogs/ResolutionTestDialog.hpp`     | 97   | 分辨率与缩放模拟对话框声明                                 |
| `designer/app/dialogs/ResolutionTestDialog.cpp`     | 481  | 预设分辨率表、缩放模式、DPI 信息、应用与截图               |
| `designer/app/dialogs/ShortcutEditorDialog.hpp`     | 109  | 快捷键编辑器声明                                           |
| `designer/app/dialogs/ShortcutEditorDialog.cpp`     | 553  | 命令表格、`QKeySequenceEdit` 录制、冲突高亮、重置          |
| `designer/app/dialogs/ShortcutCheatSheetDialog.hpp` | 82   | 只读快捷键速查表声明                                       |
| `designer/app/dialogs/ShortcutCheatSheetDialog.cpp` | 360  | 按分类分组的快捷键树、复制文本、导出 PDF                   |
| `designer/app/dialogs/MarkdownDocument.hpp`         | 51   | Markdown 渲染接口：`Heading`、`RenderedDocument`           |
| `designer/app/dialogs/MarkdownDocument.cpp`         | 180  | GitHub 风格标题锚点、分段渲染、占位符替换                  |
| `designer/app/dialogs/HelpCenter.hpp`               | 103  | 内嵌帮助中心声明（手册 + 关于）                            |
| `designer/app/dialogs/HelpCenter.cpp`               | 422  | 帮助中心：搜索侧栏、手册树、页面栈、链接处理               |
| `designer/app/dialogs/ManualDialog.hpp`             | 72   | 独立操作手册窗口声明                                       |
| `designer/app/dialogs/ManualDialog.cpp`             | 270  | 目录树 + 浏览器 + 刷新与锚点跳转                           |
| `designer/app/dialogs/AboutContent.hpp`             | 66   | 关于页内容生成的公共接口                                   |
| `designer/app/dialogs/AboutContent.cpp`             | 182  | 版本/平台/Vulkan 状态取值、内置关于页、占位符替换          |
| `designer/app/dialogs/AboutDialog.hpp`              | 58   | 关于对话框声明                                             |
| `designer/app/dialogs/AboutDialog.cpp`              | 130  | 标题、副标题、`QTextBrowser` 关于页与链接处理              |
| `designer/app/dialogs/I18N_KEYS.md`                 | 225  | 对话框 i18n 键清单（170 个键）与维护约定                   |

#### 对话框的共同骨架：模态窗口、按钮盒与 `DialogSupport.hpp`

**它解决什么问题**：十多个对话框如果用十套写法，翻译、保存位置、错误配色会各写一遍且容易不一致。`DialogSupport.hpp`
把这些重复动作收敛成头文件里的内联函数，对话框只声明自己要什么。

**关键内容**：

- **模态对话框**：`QDialog::exec()` 会阻塞调用处，直到用户关闭窗口；期间主窗口不接收输入。设置、新建项目、分辨率、快捷键编辑器都用模态，按钮统一交给
  `QDialogButtonBox`（Qt 的标准按钮容器，按平台摆放 OK/Cancel/Apply 并发出 `accepted`/`rejected`
  信号）；操作手册是例外（非模态，可以一边看手册一边操作）。
- `TranslationBinder` — 每个对话框持有一个。`bind()` 登记“如何设置文字 + i18n 键 + 英文兜底”，`bindWindowTitle()`/
  `bindLabel()`/`bindButton()`/`bindGroupBox()`/`bindTab()` 是常用快捷方式；`retranslate()`
  把登记的每一项重新翻译并应用，所以语言切换时对话框可以实时变字。
- `restoreDialogGeometry()` / `saveDialogGeometry()` — 把宽、高、x、y 存进 `EditorSettings::moduleState("<模块 id>")` 这个
  JSON 对象；保存时保留其他键（如上次使用的目录、标签页索引），不会互相覆盖。`dialogErrorColor()` / `dialogWarningColor()` /
  `dialogSuccessColor()` 按当前调色板明暗返回可读的红/黄/绿。

**工作流程**：界面上任意一个文本框变化后，典型链路是“改控件 → 校验/暂存 → 用户点按钮 → 写入设置并保存 → 发出完成信号”。翻译链路则是“
`LanguageManager::localeChanged` → 对话框槽 → `binder_->retranslate()` → 每个控件重新 setText”。

**它和谁协作**：被本节所有对话框 `#include`；它依赖 `LanguageManager`（翻译）与 `EditorSettings`（持久化）。

**初学者提示**：先理解 `TranslationBinder` 的“登记—重放”模式，它是整个对话框层 i18n 的关键：界面创建一次，语言切换时只重放文字，不重建控件。

#### `designer/app/dialogs/NewProjectDialog.cpp` — 新建项目表单（512 行）

**它解决什么问题**：创建一个新游戏项目需要一组必须一起给出的信息：显示名称、项目
ID（同时是文件夹名和清单里的标识）、父目录、模板（可玩示例或空白项目）、是否把引擎源码一起打包、初始逻辑分辨率。这个对话框负责收集并
**实时校验**这些信息，但故意不创建任何文件——创建动作留给 `DesignerApplication` 调 `Project::create()`，这样 UI
与文件系统操作解耦，自动化脚本也能绕开对话框直接建项目。

**关键内容**：

- `buildUi()` — 四个分组：项目名称与 ID、模板单选、位置（父目录 + 浏览 + 打开文件夹按钮 +
  路径预览）、选项（打包引擎、分辨率下拉）；底部是错误提示与按钮盒，“创建项目”按钮对象名为 `npCreate`（截图与自动化测试靠对象名找控件）。
- `onNameEdited()` / `onProjectIdEdited()` — ID 默认由名称推导：ASCII 字母数字保留并转小写，空格变下划线，去掉首尾下划线；用户手动改过
  ID（`idEditedManually_`）后名称变化不再覆盖它，`updatingId_` 防止两个输入框互相触发。
- `validate()` — 依次检查名称非空、ID 非空、ID 匹配 `^[a-z0-9_-]+$`、父目录存在、目标文件夹尚不存在；失败就显示错误文字并禁用“创建项目”按钮。
  `updatePreview()` 同时把最终项目路径实时显示出来。

**工作流程**：

1. `DesignerApplication::newProject()` 先处理未保存修改，再 `NewProjectDialog dialog(...); dialog.exec()`。
2. 点“创建项目” → `accept()` 再校验一次 → 保存状态 → `QDialog::accept()`；调用方用访问器组装 `ProjectCreationOptions`。
3. `Project::create()` 真正生成目录与文件；若目标文件夹非空，调用方再问一次“确定在其内部创建吗”。

```cpp
void NewProjectDialog::onNameEdited(const QString &text)
{
    if (idEditedManually_ || updatingId_) { return; }
    updatingId_ = true;
    projectIdEdit_->setText(derivedProjectId(text));
    updatingId_ = false;
    validate();
}
```

**它和谁协作**：由 `DesignerApplication::newProject()`（以及经它转发的 `MainWindow`）使用；校验结果供 `Project::create()`
；几何与最近选择存在 `EditorSettings`；路径行里的 `OpenFolderButton` 来自 `framework/widgets/PathActions.hpp`。

**初学者提示**：这是“表单校验 + 派生字段 + 状态持久化”的范例。留意 `idEditedManually_` 与 `updatingId_`
两个标志：它们解决“自动同步”与“用户意图”的冲突，是表单编程的常见难点。

#### `designer/app/dialogs/SettingsPanel.cpp` — 可复用的设置面板（709 行）

**它解决什么问题**：设置界面有两个宿主：独立的设置窗口（`SettingsDialog`）和启动器的“设置”标签页。逻辑若写死在对话框里，启动器就得复制一份。
`SettingsPanel` 把五个标签页与“哪些设置即时生效、哪些暂存到 Apply”的规则抽成 `QWidget`，宿主只负责提供按钮。

**关键内容**：

- 五个标签页： **外观**（语言、主题）、 **画布**（网格/安全区/FPS/V-Sync、逻辑分辨率、缩放、截图、Vulkan 状态）、 **构建**（CMake
  预设、并行任务数、构建前校验、引擎源码目录）、 **快捷键**（自定义按钮、恢复默认）、 **启动**（恢复上次项目或总是显示启动器）。
- `reload()` — 从 `EditorSettings` 读每个控件，包括从模块状态 `settings` 的 `tab` 键恢复上次停留的标签页；`loading_`
  标志防止“程序设值”被当成“用户操作”而触发即时生效。
- `onLanguageActivated()` / `onThemeActivated()` — **即时生效**：语言立即切、主题立即换并写设置保存；即使随后按 Cancel
  也不会回退（文档中已明确说明）。
- 其余控件是 **暂存**的：只改界面值，只有宿主调用 `apply()` 才写入 `EditorSettings` 并 `save()`。
- `apply()` / `applyCanvasSettingsToManager()` — 批量写设置后把网格/安全区/FPS/V-Sync/缩放推给 `CanvasManager`
  ；所选分辨率等于当前内容尺寸时 `clearSimulatedResolution()`（画布跟随内容自适应），否则 `setSimulatedResolution()`
  （钉住模拟分辨率）；最后发出 `settingsApplied()`。

**工作流程**：以切换语言为例：

```cpp
void SettingsPanel::onLanguageActivated(int index)
{
    if (loading_) { return; }
    const QString code = languageCombo_->itemData(index).toString();
    if (code.isEmpty()) { return; }
    i18n_.setLocale(code);          // 立即切换整个应用的翻译
    settings_.setLanguage(code);
    settings_.save();
    // …（showFeedback 提示，略）
    emit settingsApplied();          // 宿主刷新依赖界面
}
```

1. 宿主（`SettingsDialog` 或 `LauncherWindow`）创建并显示面板。
2. 用户切语言/主题 → 立即生效并保存；改其他项 → 只改控件值。
3. 用户点 Apply/OK → `apply()` 批量写入设置并推给画布，宿主刷新依赖界面。
4. 面板析构时保存当前标签页。

**它和谁协作**：被 `SettingsDialog` 与 `LauncherWindow` 复用；读写 `EditorSettings`，调用 `LanguageManager`、`ThemeManager`、
`CanvasManager`、`ShortcutManager`，并复用 `DialogSupport` 工具。

**初学者提示**：重点区分两类设置——“即时生效”的（语言、主题）与“暂存后 Apply”的。`loading_` 是界面编程的经典技巧：程序自己填值时不触发业务回调。

#### `designer/app/dialogs/SettingsDialog.cpp` — 独立设置窗口（89 行）

**它解决什么问题**：主窗口的“工具 → 设置”需要一个独立窗口，而启动器的设置是标签页。这个对话框因此只做三件事：放一个
`SettingsPanel`、放 OK/Cancel/Apply 按钮盒、把 `settingsApplied()` 信号转发出去。

**关键内容**：构造时 `restoreDialogGeometry(..., "settings")` 恢复尺寸；`QDialogButtonBox::accepted` →
`panel_->apply(); accept()`；Apply 按钮 → 只 `apply()` 不关闭；Cancel 直接 `reject()`；`finished` 信号触发
`saveDialogGeometry()`。窗口标题在语言切换时单独重译。

**它和谁协作**：组合 `SettingsPanel`、`EditorSettings`、`LanguageManager`、`ThemeManager`、`CanvasManager`、`ShortcutManager`
；由 `MainWindow::showSettings()` 打开。

**初学者提示**：这是“薄壳对话框（thin wrapper）”模式：所有内容都在可复用的面板里，对话框只增加按钮和生命周期，代码不到 100 行。

#### `designer/app/dialogs/ResolutionTestDialog.cpp` — 分辨率与缩放模拟（481 行）

**它解决什么问题**：同一个游戏要在不同分辨率下看起来合理。策划需要在不修改项目内容的前提下，把逻辑游戏区（画布上的模拟画面）临时设成常见分辨率或自定义尺寸，并选择
letterbox（保持比例加黑边）、stretch（拉伸填满）、integer（整数倍缩放）三种映射方式，同时看到当前设备像素比下真实的帧缓冲尺寸。

**关键内容**：

- `buildUi()` — 预设表格（5 个预设 + Custom 行，整行选中、不可编辑）；自定义宽高 `QSpinBox`（宽 320–7680、高 240–4320，步长
  16）；三个缩放单选；DPI 信息组；说明文字；反馈标签；Apply、Capture Screenshot、Close 按钮。
- `loadFromSettings()` — 先读画布当前显示设置，再用 `EditorSettings` 的 `canvasLogicalWidth()`/`canvasLogicalHeight()`/
  `canvasScaling()` 覆盖，最后按尺寸选中对应预设行。
- `onApply()` — 检查 Vulkan 可用性 → `canvas_.setSimulatedResolution(w, h)`、`canvas_.setScaling(...)` → 写
  `EditorSettings`（逻辑尺寸、缩放、`canvasResolutionOverride = true`）并保存 → 用成功色提示实际应用的值。

**工作流程**：

1. `MainWindow::showResolutionTest()` 以模态方式 `dialog.exec()`。
2. 对话框打开后从画布与设置加载当前值并选中预设；用户点预设或改自定义尺寸，DPI 信息实时刷新。
3. 点 Apply → 画布立即按新分辨率与缩放方式重绘，设置写入 `EditorSettings`；点 Capture Screenshot 保存 PNG。

**它和谁协作**：依赖 `CanvasManager`（应用模拟、可用性、截图）与 `EditorSettings`（记忆）；由 `MainWindow::showResolutionTest()`
打开；与 6.15 画布标题栏的“分辨率快捷下拉”共用同一组画布 API，只是预设更完整。

**初学者提示**：注意“逻辑分辨率”和“帧缓冲分辨率”是两个概念：前者是游戏设计坐标，后者是实际渲染像素，中间隔着缩放模式与设备像素比。这段
DPI 计算是理解 HiDPI 的最小示例。

#### `designer/app/dialogs/ShortcutEditorDialog.cpp` — 快捷键编辑器（553 行）

**它解决什么问题**：Designer 有五十余个命令，每个都能绑定快捷键，用户还可能想改成自己的习惯。这个对话框把 `ShortcutManager`
的命令规格列成表格，允许逐条录制新快捷键、立即生效、冲突时拒绝并解释，还支持按动作、按分类或全部恢复默认。

**关键内容**：

- 表格五列： **Command**（命令名）、 **Category**（分类）、 **Shortcut**（每行嵌一个 `QKeySequenceEdit` 录制控件）、 **Default**
  （默认快捷键的原生写法）、 **Status**（Default / Custom / Unbound / Conflict）。
- `reloadTable()` — 从 `shortcuts_.specs()` 重建行，用 `rowById_` 记录“命令 id → 行号”；重建后仍选中之前选中的命令。
- `commitShortcut(id, sequence)` — 与旧值相同则忽略；清空则 `clearShortcuts()`；否则先用 `specs()` 预检查重复并给出翻译好的提示，再调用
  `shortcuts_.setShortcuts(id, {portable}, &managerError)` 做权威校验与持久化，成功后发 `shortcutsEdited()`。
- `refreshRows()` — 从 `shortcuts_.conflicts()` 取冲突对，把冲突行的单元格加半透明红底红字、`QKeySequenceEdit`
  加红边框，状态列写“Conflict”；同时刷新 Custom/Default/Unbound。

**工作流程**：

```cpp
const QString portable = dialogs::portableShortcutText(sequence).trimmed();
if (portable.isEmpty()) { shortcuts_.clearShortcuts(id); /* 刷新并通知 */ return; }
for (const ShortcutSpec &other: shortcuts_.specs())
{
    if (other.id == id || !other.current.contains(portable)) { continue; }
    showError(translatedText(i18n_, "dialog.shortcuts.conflictWith",
                             "\"%1\" is already assigned to %2.") /* … */);
    return;
}
if (!shortcuts_.setShortcuts(id, QStringList{portable}, &managerError)) { /* 显示失败原因 */ }
```

1. 用户从工具菜单打开对话框，表格从 `ShortcutManager` 生成。
2. 用户在 `QKeySequenceEdit` 里按下组合键，编辑结束时触发 `commitShortcut()`。
3. 预检查 + 管理器校验；成功则立即生效并保存，冲突则显示原因、恢复原值。

**它和谁协作**：`ShortcutManager` 是唯一数据源（规格、当前值、冲突、持久化）；`EditorSettings` 存几何；`DialogSupport`
提供快捷键文本转换与配色；`SettingsPanel` 的“Customize Shortcuts…”和 `MainWindow` 的工具菜单都会打开它。旁边的
`ShortcutCheatSheetDialog.cpp`（360 行）是只读版本：两列 `QTreeWidget` 按分类列出命令与快捷键，支持搜索、复制为纯文本、通过
`QPdfWriter` + `QTextDocument::print()` 导出 A4 PDF，几何存模块状态 `shortcutCheatSheet`。

**初学者提示**：`QTableWidget::setCellWidget()` 可以把任意控件嵌进单元格，这是做“可编辑表格”的标准做法；`QKeySequenceEdit`
专门负责录制组合键。抓住“表格只是 `ShortcutManager` 的视图”这一点，逻辑就很清晰。

#### `designer/app/dialogs/MarkdownDocument.cpp` — Markdown 渲染引擎（180 行）

**它解决什么问题**：操作手册和关于页都写在 `docs/*.md` 里，用文本编辑器就能改，不必重新编译。但 Qt 自带的 Markdown
转换没有稳定锚点，手写目录链接（如 `[1. 产品](#1-产品)`）跳不过去。这个文件把 Markdown 拆成小节逐段渲染，并在每节前插入与
GitHub slug 规则一致的 `<a name="…">` 锚点。

**关键内容**：

- `slugify()` — GitHub 风格 slug：小写、空格与全角空格转连字符、字母和数字（含中日韩字符）保留、标点丢弃、连续空格合并；例如“8.1
  关卡编辑器 Stage”变成 `81-关卡编辑器-stage`。
- `render(markdown, baseUrl)` — 按行扫描，跳过代码围栏（三个反引号或三个波浪号）里的“假标题”；遇到 `#`–`######` 就开一个新小节；用
  `QTextDocument::setMarkdown(..., MarkdownDialectGitHub)` 逐节渲染，再抽出 `<body>` 内容拼成完整 HTML；重复 slug 按
  GitHub 规则加 `-1`、`-2` 后缀；作者链接目标若 slug 后能对上某标题，也额外注册同名锚点；最后拼上统一
  CSS（标题字号、代码字体、表格边框、图片最大宽度、`palette(text)` 让颜色跟随明暗主题）。

**工作流程**：

```cpp
QTextDocument document;
document.setMarkdown(text, QTextDocument::MarkdownDialectGitHub);
return htmlBody(document.toHtml());
```

1. 调用方（`ManualDialog`、`HelpCenter`、`AboutContent`）把 Markdown 文本与基准 URL（用于解析图片相对路径）传进来。
2. `render()` 先收集全文中的 `](#…)` 链接目标，再按标题切段、生成锚点、逐段渲染。
3. 返回 `RenderedDocument`：`html` 交给 `QTextBrowser::setHtml()`，`headings` 用来构建左侧目录树，`plainTitle` 用作窗口标题。

**它和谁协作**：被 `ManualDialog.cpp`、`HelpCenter.cpp`、`AboutContent.cpp` 调用；它只依赖 Qt 的 `QTextDocument`，是纯函数式模块，
`designer/tests` 里有对它的锚点测试，`designer/CMakeLists.txt` 的测试目标单独编译它。

**初学者提示**：`QTextDocument::setMarkdown()` 一行就能把 Markdown
变富文本，但“锚点”需要手动补。这个文件展示了如何把一件现成工具加工成符合产品需求的版本，也是阅读“字符串处理 + 正则”代码的好素材。

#### `designer/app/dialogs/HelpCenter.cpp` — 内嵌帮助中心（422 行）

**它解决什么问题**：启动器的“关于”页要同时展示操作手册与关于信息，但不能再开一个窗口（启动器是固定尺寸欢迎页）。`HelpCenter`
把两者放进同一个 `QWidget`：左侧是可搜索导航树，右侧用 `QStackedWidget` 在“手册页”和“关于页”间切换，手册页下方还有“刷新”按钮与路径提示。

**关键内容**：

- 目录树生成 `populateManualTree()` — 遍历 `markdown::Heading`，跳过一级标题（它们已由“操作手册”顶层项代表），用“层级栈”把二级及更深的标题按父子关系挂进树；每个条目把锚点存进
  `Qt::UserRole + 1`。
- `renderManual()` — 从 `DesignerApplication::manualPath()` 读取 `docs/OPERATION_MANUAL.md`，渲染成 HTML 塞进
  `manualBrowser_`，设置搜索路径与 base URL 让 `images/…` 图片能找到；文件缺失时显示一段本地化的“找不到手册”提示。
- `retranslate()` — 记住当前选中的是手册还是关于，重建两侧内容后恢复选中，保持用户位置。
- 链接处理 — 页内 `#fragment` 用 `scrollToAnchor()`；`http(s)` 交给系统浏览器；相对文件（如 `../LICENSE`）在存在时用系统查看器打开。

**工作流程**：打开启动器“关于”页 → `HelpCenter` 创建并默认选中“关于”项 → 用户点“操作手册”根节点，右侧换成手册并显示页脚 →
用户点某个二级标题，浏览器滚到锚点 → 用户改文档后点“刷新”，重新读文件、重建目录并尽量停在原锚点。手册是磁盘文件，所以改文档不需要重新编译程序。

**它和谁协作**：被 `LauncherWindow::buildAboutPage()` 嵌入；与 `ManualDialog` 共用 `MarkdownDocument`
渲染与目录构建思路，但布局不同（这里是内嵌页，那边是独立窗口）；调用 `AboutContent` 生成关于内容。

**初学者提示**：想理解“只重放数据、不重建控件”的界面刷新方式，可对比 `retranslate()` 与“重新 `new` 一个窗口”两种做法。

#### `designer/app/dialogs/ManualDialog.cpp` — 独立操作手册窗口（270 行）

**它解决什么问题**：Help 菜单需要打开一个可以随时放在旁边对照的手册窗口。它比 `HelpCenter` 多了 `QSplitter`
（可拖动分隔条）、更大的默认尺寸，并且是 **非模态**的（`setModal(false)`），主窗口打开时它仍可显示。

**关键内容**：

- `buildUi()` — 标题标签、水平 `QSplitter`（左：搜索框 + 目录树；右：`QTextBrowser`）、状态提示、Reload 与 Close
  按钮；浏览器关闭了自动打开链接（`setOpenLinks(false)`），所有链接由 `anchorClicked` 自行处理。
- `reload()` — 重新读文件、渲染、建目录、写状态提示；保留原锚点，若它仍存在就跳回去，否则跳到第一个标题。
- `populateToc()` — 与 `HelpCenter` 相同的“层级栈”算法，但一级标题也是顶层项。
- 构造函数 `resize(1180, 820)`，由 `MainWindow::showManual()` 以 `WA_DeleteOnClose` 属性创建，关闭即释放。

**工作流程**：菜单点击 → 新建 `ManualDialog` 并显示（不阻塞主窗口）→ 左侧目录与右侧正文来自 `docs/OPERATION_MANUAL.md` →
用户搜索、点击标题、点 Reload → 关闭时窗口自动销毁。

**它和谁协作**：由 `MainWindow::showManual()` 以 `WA_DeleteOnClose` 创建；依赖 `LanguageManager`、`MarkdownDocument` 与
`DesignerApplication::manualPath()`；与 `HelpCenter` 共用渲染与目录思路，但这里是独立非模态窗口。

**初学者提示**：对比 `ManualDialog` 与 `HelpCenter` 的目录构建函数，你会发现几乎相同的算法出现了两次——这是合理的重复：一个是独立窗口，一个是内嵌组件，生命周期与尺寸策略不同。

#### `designer/app/dialogs/AboutContent.cpp` / `AboutDialog.cpp` — 关于页（182 + 130 行）

**它解决什么问题**：关于页要展示产品名、三个项目的版本、Qt 版本、平台、Vulkan 是否可用、许可证与致谢。信息一半来自编译期宏、一半来自运行期查询，还允许用
`docs/ABOUT.md` 自定义。`AboutContent` 负责把信息拼成 Markdown 再渲染，`AboutDialog` 只是外壳。

**关键内容**：

- `aboutDesignerVersion()` / `aboutEngineVersion()` / `aboutToolchainVersion()` — 读取 `VSTG_DESIGNER_VERSION`、
  `VSTG_ENGINE_VERSION_STRING`、`VSTG_TOOLCHAIN_VERSION` 宏；空白或未定义时显示“development build”或“embedded”。
- `aboutQtVersion()` — `qVersion()` 加编译时的 `QT_VERSION_STR`；`aboutPlatform()` — `QSysInfo::prettyProductName()` +
  CPU 架构；`aboutVulkanStatus()` — 画布为空、可用、不可用三种情况，不可用时附上 `errorString()`。
- `buildAboutPage()` — 按优先级找 `docs/ABOUT.<locale>.md`、`docs/ABOUT.md`，读完替换占位符再交给 `markdown::render()`
  ；最后用正则给没有显式宽度的图片补上 `width="128"`，避免 256 px 的 logo 在对话框里过大。
- `AboutDialog` — 标题、副标题（大号加粗）、`QTextBrowser`、OK 按钮；默认允许 `i18n` 与 `settings` 为空（为空时自建英文
  `LanguageManager`、不持久化几何），链接处理与 `HelpCenter` 相同；`refreshValues()` 在语言切换时重建页面。

**它和谁协作**：`AboutContent` 被 `AboutDialog` 与 `HelpCenter` 共用；依赖 `DesignerApplication::documentationDirectory()`
定位 `docs/`，依赖 `CanvasManager` 报告 Vulkan 状态。

**初学者提示**：这里能看到“可编辑文档优先、内置文案兜底”的产品思路：只带可执行文件部署也不会出现空白页。
`QHash<QString, QString>` 的占位符替换是最简单的模板机制。

#### `designer/app/dialogs/I18N_KEYS.md` — 对话框 i18n 键清单（225 行）

**它解决什么问题**：对话框层用 `translate(key, 英文兜底)` 取词，170 个键分散在 `app/dialogs`
的十余个源文件里，靠人记很容易漏译或拼错。这份文档由脚本自动生成（见 6.31 的 `scripts/extract_i18n.py`），按 `dialog.common`、
`dialog.about`、`dialog.help`、`dialog.newProject`、`dialog.resolution`、`dialog.settings`、`dialog.shortcuts`
七个前缀分组列出每个键与英文兜底值。

**关键内容**：七个分组中最大的是 `dialog.settings`（52 键），其次是 `dialog.shortcuts`（42 键）、`dialog.newProject`（29 键）、
`dialog.resolution`（25 键）、`dialog.about`（19 键）、`dialog.help`（2 键）与 `dialog.common`（1 键）。文末还记录三条维护约定：Qt
标准按钮由 `qtbase_<locale>` 翻译、快捷键分类键在运行时按 `ShortcutManager` 分类生成、`Debug`/`Release` 等 CMake 预设名刻意不翻译。

**小结 / Recap**

- 对话框层靠 `DialogSupport.hpp` 统一了三件容易写散的事：翻译绑定（`TranslationBinder`）、几何持久化（
  `EditorSettings::moduleState`）、明暗主题下的可读配色。
- `NewProjectDialog` 是表单校验与派生字段的范例，但它只收集参数，创建项目始终由 `Project::create()` 完成。
- `SettingsPanel` 是“即时生效”与“暂存后 Apply”两类设置的分界线；`SettingsDialog` 只是它的薄壳，启动器与主窗口复用同一个面板。
- `ResolutionTestDialog` 演示逻辑分辨率、缩放模式与设备像素比的关系；`ShortcutEditorDialog` 演示以管理器为唯一数据源的表格视图与冲突处理。
- 帮助系统以磁盘上的 Markdown 为内容源：`MarkdownDocument` 负责分段渲染与 GitHub 风格锚点，`ManualDialog` / `HelpCenter`
  分别提供独立窗口与内嵌页面，`AboutContent` 让关于页可被 `docs/ABOUT.md` 覆盖。
- `I18N_KEYS.md` 是 170 个对话框键的自动生成清单，是新增文案时同步五语言目录的依据。

### 6.17 `app/panels` 停靠面板

本章导读：这一节讲主窗口的三个常驻面板：项目/素材浏览器、构建日志、校验报告。它们是模块（6.18
起）与框架服务之间的“显示层”：面板只把数据画出来，再用信号把动作交给 `MainWindow` 路由。

**文件地图**

| 文件                                      | 行数 | 作用                                                  |
|-------------------------------------------|------|-------------------------------------------------------|
| `designer/app/panels/ProjectPanel.hpp`    | 76   | 项目面板声明：刷新、搜索、选中、七个信号              |
| `designer/app/panels/ProjectPanel.cpp`    | 341  | 按类型分组的文档树、二进制素材分类、右键菜单、重命名  |
| `designer/app/panels/LogPanel.hpp`        | 39   | 日志面板声明：追加、清空、文本读取、`logCleared` 信号 |
| `designer/app/panels/LogPanel.cpp`        | 54   | 只读 `QPlainTextEdit` 与控制按钮                      |
| `designer/app/panels/ValidationPanel.hpp` | 45   | 校验面板声明：设置项目、显示结果、清空、请求校验信号  |
| `designer/app/panels/ValidationPanel.cpp` | 100  | 严重级别/文件/消息三列表格与结果摘要                  |

三个面板都通过 `MainWindow::createDocks()` 被包进 `QDockWidget`：项目面板在左侧，日志与校验面板和“时间轴”叠在底部标签页中。

#### `designer/app/panels/ProjectPanel.cpp` — 项目与素材浏览器（341 行）

**它解决什么问题**：打开项目后，用户需要看到项目里到底有哪些内容：关卡、弹幕、剧情、角色、背景、音频、字体、配置……以及导入的图片、声音、字体文件。
`ProjectPanel` 用一棵两列树（名称、ID）按类型分组展示 `AssetDatabase` 的内容，并提供搜索、双击打开、右键新建/编辑/重命名/复制
ID/删除/导入等操作。它不直接改文件，而是发出信号让 `MainWindow` 决定怎么做。

**关键内容**：

- 构造与 `rebuildTree()` — 建搜索框和 `QTreeWidget`（两列：Name、ID）；遍历 `AssetDatabase::documentTypes()`
  ，每个类型建一个分类节点（显示“类型名 (数量)”和类型图标），下面挂 `AssetDatabase::entries(type)` 的每个文档（显示名 +
  id）；再追加三个二进制素材分类：Textures、Audio Files、Font Files。
- 树节点数据 — 用 `Qt::UserRole + 1/2/3` 三个自定义角色分别存“节点种类”“文档类型”“文档 id”，右键菜单靠它们判断当前点的是什么。
- `renameDocument()` — 用 `QInputDialog` 改 id，正则 `^[a-z0-9][a-z0-9_-]{0,63}$` 校验；若 `AssetDatabase::usagesOf()`
  显示被引用，先确认“重命名并更新所有引用”，再调用 `Project::renameContentDocument()`，成功后发出 `documentRenamed` 与
  `documentActivated`。
- 信号 — `documentActivated`、`createDocumentRequested`、`deleteDocumentRequested`、`duplicateDocumentRequested`、
  `importRequested(kind)`、`copyIdRequested`、`documentRenamed`；`MainWindow::createDocks()` 把这些信号接到文档路由与导入槽。

**工作流程**：

1. 项目打开时 `MainWindow::onProjectOpened()` 调 `app_.assets().setProject(&project)`，再 `projectPanel_->refresh()`。
2. `rebuildTree()` 从资源数据库重建整棵树并恢复选中。
3. 用户双击一个关卡 → `documentActivated` → `MainWindow::openDocument(Stage, id)` → 对应模块接管编辑。

**它和谁协作**：数据来自 `AssetDatabase`（文档条目、显示名、类型标题、素材列表、引用查询）；写操作交给 `Project`；最终路由在
`MainWindow`。它是三个面板里唯一“双向”的：既显示数据，也发起命令。

**初学者提示**：这是学习“模型/视图分离”的简单样板：树只负责显示与收集用户意图，真正的数据修改在 `Project`，路由在
`MainWindow`。自定义 `Qt::UserRole` 存元数据也是 Qt 里携带业务信息的常用手法。

#### `designer/app/panels/LogPanel.cpp` — 构建日志（54 行）

**它解决什么问题**：构建工程会输出大量文字（CMake 配置、编译、链接、错误），用户需要看到完整过程并能在失败时复制错误信息。
`LogPanel` 就是一个只读的纯文本区加上“清空”按钮。

**关键内容**：

- `QPlainTextEdit` — 只读、不自动换行（`NoWrap`，长命令行不会被折成多行）、`setMaximumBlockCount(20000)` 限制最多两万行，避免一次构建刷爆内存。
- `append(text)` — 把光标移到末尾、插入纯文本、再移回末尾；`BuildRunner::logAppended` 信号直接连到`MainWindow::appendLog()`
  ，后者调用这里。

**工作流程**：用户点“项目 → 构建” → `MainWindow` 把日志面板标签页提到前面 → `BuildRunner` 边执行边发 `logAppended` →
`MainWindow::appendLog()` → `LogPanel::append()` 追加到末尾；构建结束由 `buildFinished` 信号汇总显示。

**它和谁协作**：由 `MainWindow::createDocks()` 创建并包进 `QDockWidget("Build Log")`；`appendLog()`
是主窗口的公共入口，模块和构建器都通过它写日志。

**初学者提示**：54 行就能说明一个面板的最小职责。注意 `maximumBlockCount` 这种“限制上限”的设置是处理无限增长文本的常用方法。

#### `designer/app/panels/ValidationPanel.cpp` — 校验报告（100 行）

**它解决什么问题**：项目内容可能引用不存在的文件、字段缺失或格式不对。校验服务（6.12 的 `ValidationService`
）会返回一串诊断信息，用户需要按严重级别看到“哪条问题、在哪个文件、具体说了什么”。这个面板把 `ValidationResult` 变成三列表格并给出总览。

**关键内容**：

- `validateRequested` 信号 — 点按钮时发出，由 `MainWindow::onValidateRequested()` 接管：调用 `ValidationService`
  、把结果回填面板、把校验面板标签页提到前面，并在状态栏汇总。
- `showResult(result)` — 清空旧行，遍历 `result.issues`，每条写一行；`severity` 约定
  0=info、1=warning、2=error，错误行文字用红色、警告用黄色；最后按 `result.valid` 写摘要：“Valid · N files · M
  warnings”（绿）或“Invalid · N errors · M warnings”（红）。

**工作流程**：用户点“项目 → 校验”或面板按钮 → `MainWindow` 运行校验 → `showResult()` 填表；校验只读项目，不修改任何文件。

**它和谁协作**：数据来自 `ValidationService::validateProject()` 返回的 `ValidationResult`（字段 `valid`、`filesChecked`、
`errorCount`、`warningCount`、`issues`，每条 `ValidationIssue` 含 `severity`、`file`、`message`）；由 `MainWindow`创建并驱动，项目打开时通过
`setProject()` 关联。

**初学者提示**：表格填充是“先 `setRowCount(0)` 再逐行 `insertRow()`”的常见写法。注意 severity 用整数而不是字符串传递，UI
才决定显示什么颜色——数据与呈现分开，后续加国际化或图标都不会影响校验服务。

**小结 / Recap**

- 三个面板分别对应三类只读数据：项目内容（树）、构建输出（文本）、校验诊断（表格）；它们都只负责显示，把修改动作交回 `MainWindow`
  与框架服务。
- `ProjectPanel` 是唯一带写操作入口的面板：新建、重命名、删除、导入都先发信号，真正写文件由 `Project` 完成，并由主窗口统一刷新资源库与画布。
- `LogPanel` 用 `QPlainTextEdit` 的行数上限防止日志无限增长，`retranslate()` 故意为空，因为日志内容属于数据。
- `ValidationPanel` 把 `ValidationResult` 映射成按严重级别着色的三列表格，摘要行让“能不能发布”一眼可见。
- 这三个面板都通过 `QDockWidget` 停靠，用户可拖动、浮动或叠成标签页；`MainWindow` 用 `QSettings` 记住这套布局，下次启动原样恢复。

### 6.18 功能模块总览：十个编辑器如何插进同一个外壳

本章导读：从这一节起进入 Designer 里真正「做游戏」的部分——功能模块。你先把模块契约、注册方式和公共设施弄清楚，后面四节再逐个拆开
`stage`、`danmaku`、`bullet`、`screens`。

#### 什么是功能模块

Designer 里每个编辑器（关卡、弹幕、子弹设计器、界面……）都是一个 `EditorModule` 子类，放在 `designer/modules/<名字>/`
。外壳只负责窗口、菜单、停靠容器和唯一的 Vulkan 画布；模块负责「这一类内容怎么显示、怎么编辑、怎么预览」。外壳不认识任何具体模块，新增编辑器原则上不改外壳代码。

本节涉及的架构文件：

| 文件                                                                                   | 行数     | 作用                             |
|----------------------------------------------------------------------------------------|----------|----------------------------------|
| `designer/framework/module/EditorModule.hpp`                                           | 141      | 模块抽象基类与 `EditorContext`   |
| `designer/framework/module/ModuleRegistry.cpp` / `.hpp`                                | 118 / 73 | 模块注册、排序、初始化与文档路由 |
| `designer/framework/module/BuiltinModules.hpp` + `designer/modules/BuiltinModules.cpp` | 11 / 35  | 内置模块工厂的注册入口           |
| `designer/framework/canvas/PreviewScene.hpp`                                           | 102      | 预览场景契约                     |
| `designer/MODULE_GUIDE.md`                                                             | 240      | 模块作者指南                     |

内置的十个模块：

| 模块 | `id` / `order`    | 负责的文档                                                                    | 画布预览                            |
|------|-------------------|-------------------------------------------------------------------------------|-------------------------------------|
| 关卡 | `stage` / 10      | `Stage`                                                                       | `StagePreview`（完整模拟）          |
| 弹幕 | `danmaku` / 20    | `DanmakuPattern`                                                              | `BulletPreview`（单 pattern）       |
| 子弹 | `bullet` / 20     | `BulletShape`、`BulletMotion`、`LaserSpec`、`AdvancedBulletSpec`、`SpellCard` | 引擎 `BulletPreview` + 进阶子弹模拟 |
| 界面 | `screens` / 30    | `ScreenSpec`                                                                  | `ScreenPreview`                     |
| 剧情 | `story` / 40      | `Story`                                                                       | `StoryPreview`                      |
| 角色 | `character` / 50  | `Character`                                                                   | 立绘预览                            |
| 背景 | `background` / 55 | `Background`                                                                  | 卷轴背景预览                        |
| 音频 | `audio` / 60      | `AudioAsset`                                                                  | 音频试听                            |
| 字体 | `fonts` / 70      | `Font`                                                                        | 字形预览                            |
| 配置 | `config` / 80     | `GameConfig`                                                                  | 布局预览                            |

`order` 决定编辑器在左侧切换栏的先后；`bullet` 与 `danmaku` 同为 20，`ModuleRegistry::initializeAll()` 会再按 `id`
字母序排，所以界面顺序不依赖注册代码的书写顺序。

#### `EditorModule` 契约

`designer/framework/module/EditorModule.hpp` 是模块与外壳之间唯一的约定，接口按职责分六组：

| 分组     | 函数                                                                                                         | 职责                                          |
|----------|--------------------------------------------------------------------------------------------------------------|-----------------------------------------------|
| 身份     | `id()`、`titleKey()`、`iconText()`、`order()`                                                                | 唯一 id、标题 i18n key、切换栏短字形、排序号  |
| 生命周期 | `initialize(EditorContext&)`、`shutdown()`、`onActivated()`、`onDeactivated()`                               | 初始化一次；激活/停用挂接自己的撤销栈与动作   |
| 项目事件 | `onProjectOpened()`、`onProjectClosed()`、`onProjectSaved()`                                                 | 项目打开/关闭/保存后的重置或重载              |
| 停靠面板 | `inspectorWidget()`、`timelineWidget()`、`extraPanelWidget()` 及标题 key                                     | 模块「拥有」的面板；返回 `nullptr` 表示不需要 |
| 文档     | `documentTypes()`、`openDocument()`、`hasUnsavedChanges()`、`saveCurrentDocument()`、`currentDocumentName()` | 我管哪些文档、如何打开、是否脏、如何保存      |
| 其他     | `moduleActions()`、`previewScene()`、`retranslate()`                                                         | 工具菜单动作、画布场景、语言切换重建文字      |

模块拿到的共享服务是一个结构体，由 `DesignerApplication` 持有、生命周期比所有模块长：

```cpp
struct EditorContext
{
    QMainWindow *window{nullptr};
    Project *project{nullptr};          // 内容数据库、保存
    AssetDatabase *assets{nullptr};     // 纹理/资源索引
    CanvasManager *canvas{nullptr};     // 唯一的 Vulkan 画布
    DocumentManager *documents{nullptr};
    ShortcutManager *shortcuts{nullptr};
    LanguageManager *i18n{nullptr};
    EditorSettings *settings{nullptr};  // 模块偏好（不是游戏内容）
    ThemeManager *theme{nullptr};
    std::function<void(const QString &)> status;                 // 状态栏
    std::function<void(const QString &, const QString &)> error; // 错误框
    std::function<void(const QString &)> executeAction;          // 触发 shell 动作
};
```

模块在 `initialize()` 里保存这个引用，之后一律通过基类 `context()` 取服务，不读全局变量。

#### 注册、排序与切换

模块是静态注册的，启动时全部列在 `designer/modules/BuiltinModules.cpp`：

```cpp
void registerBuiltinModulesImpl(ModuleRegistry &registry)
{
    if (auto module = createStageModule()) registry.addModule(std::move(module));
    if (auto module = createDanmakuModule()) registry.addModule(std::move(module));
    // ……其余模块同理；每行都是各模块头文件的工厂函数
}
```

`ModuleRegistry`（`framework/module/ModuleRegistry.cpp`）做四件事：收集模块；`initializeAll()` 按 `order` 再按 `id`排序后逐个初始化；
`moduleForDocument()`/`openDocument()` 把项目树点击路由到负责该文档类型的模块；`hasUnsavedChanges()`/`saveAll()`/
`retranslateAll()` 批量汇总。

切换编辑器时 `MainWindow::activateModule()` 先对旧模块调 `onDeactivated()`，再取新模块的三个面板控件并塞进对应的
`QStackedWidget`（ **只重设父控件，不删除**，模块状态不会丢），然后 `app_.canvas().setPreviewScene(next->previewScene())`，最后
`onActivated()`。

#### 预览场景与唯一的 Canvas

整个 Designer 只有一块 Vulkan 渲染表面。模块不创建窗口/交换链/渲染器，而是实现 `framework/canvas/PreviewScene.hpp` 的
`PreviewScene`，由画布每帧回调：

| 方法                                                                   | 作用                                                     |
|------------------------------------------------------------------------|----------------------------------------------------------|
| `previewName()`、`logicalSize()`                                       | 画布标题、逻辑分辨率（坐标系的大小）                     |
| `onAttached(PreviewServices&)`、`onDetached()`、`onProjectReloaded()`  | 渲染器就绪后加载内容；项目重载时刷新                     |
| `usesTimeline()`、`timelineLength()`                                   | 是否显示画布时间轴、总长多少 tick                        |
| `seek(tick)`、`advance(tick)`                                          | 固定 60 Hz 预览时钟；跳转必须可确定重放，播放前进一 tick |
| `draw(renderer, services, interpolation)`                              | 帧内绘制；真正的游戏渲染委托引擎预览类                   |
| `statusLine()`、`pointerHint()`、`onPointer*()`、`wantsPointerInput()` | 状态文字、操作提示、画布直接操作（坐标已换算到逻辑空间） |

`PreviewServices` 提供 `Renderer2D`、`AssetManager`、`FontLibrary`、`ContentDatabase`、内容根目录和内容语言；场景不缓存 GPU
对象，纹理由引擎按路径缓存。模块与画布的连接靠 `CanvasManager`：`refreshProject()` 重建预览与资源、`seekToTick()` 定位播放头、
`playbackTick(tick, fraction)` 信号驱动模块自己的时间轴跟随。

#### 面板、文档与路由

- **检查器**通常在右侧，直接继承 `framework/widgets/PropertyGrid.hpp`； **时间轴**在底部，基于 `TimelineWidget` +
  `TimelineModel`（模型是纯数据，视图永不直接改文档）； **附加面板**是第二块右侧停靠区。

内容文档由 `vstg::data::ContentDatabase` 统一持有（内容 JSON）。`DocumentType` 共 17 种：`Manifest`、`Project`、`Character`、
`Pattern`、`Stage`、`Dialogue`、`Background`、`Audio`、`Screen`、`Story`、`Font`、`BulletShape`、`BulletMotion`、`Laser`、
`AdvancedBullet`、`SpellCard`、`GameConfig`。每种文档只归一个模块所有，`moduleForDocument()` 靠 `documentTypes()`
判断归属，因此项目树点击和模块内「打开引用的内容」都会落到同一个编辑器。

模块改文档的套路一致：按 id 重取指针（不跨编辑缓存裸指针）→ `Project::saveContentDocument()` 保存 →
`DocumentManager::markDirty(...)` 让外壳显示 `*`。

#### 动作与多语言

模块命令统一注册到 `ShortcutManager`：`defineAction()` 声明，`ensureAction()` 取回 `QAction`，放进 `moduleActions()`
后外壳挂到「工具 > 编辑器工具 > 模块名」；控件里不写死快捷键。

界面文字一律 `context.i18n->translate(key, fallback)`，key 形如 `<模块>.<区域>.<名字>`；`retranslate()`
在语言切换时重建所有可见文字。注意区分两类翻译：界面语言（`LanguageManager`，五种界面目录）和内容语言（`LocalizedText`
，同一个字段可分语言存内容）。

#### 如何新增一个模块

`designer/MODULE_GUIDE.md` 是官方作者指南，新增模块大致七步：新建目录与 `XxxModule.hpp/.cpp` 并继承 `EditorModule`；声明工厂
`createXxxModule()`；写 `PreviewScene` 子类把渲染委托给引擎预览；写检查器/时间轴控件（优先复用 `PropertyGrid`、
`TimelineWidget`、`Vector2Edit`）；由框架维护者把工厂加进 `BuiltinModules.cpp`；补齐 i18n、快捷键与保存/脏状态；构建是 CMake
glob，新 `.cpp` 自动收集。

**小结 / Recap**

- 每个编辑器 = 一个 `EditorModule` 子类；外壳只认基类，`EditorContext` 集中提供项目、画布、文档、快捷键、i18n、设置等服务。
- 模块静态注册在 `modules/BuiltinModules.cpp`，`ModuleRegistry` 负责排序、初始化、文档路由与批量保存。
- 所有游戏画面画在唯一一块 Vulkan 画布上；模块实现 `PreviewScene`，`seek()` 必须确定性。

### 6.19 `modules/stage`：关卡编辑器

本章导读：`stage` 负责一个关卡从头到尾的编排。这一节先讲「关卡、事件、tick」三个概念，再逐个文件拆开——它是四个模块里最典型的一个，后面的模块都复用同样的骨架。

#### 领域概念：关卡、tick 与关卡事件

射击游戏（STG）的一局分成若干「关卡」（stage）：滚动的背景、背景音乐、一波波杂兵、多阶段 Boss、Boss 前对话、Boss
每阶段放的「符卡」（有名字、限时、弹幕固定的特殊攻击）、通关结算。

引擎用 **逻辑帧 tick** 计时：默认每秒 60 个 tick（清单的 `tickRate`）。`length: 5400` 表示 90 秒，`spawnInterval: 24` 表示每
24 tick 生成一只敌机。用 tick 而不是秒，游戏逻辑与刷新率无关，重放才具有确定性。

关卡文档 `vstg::data::Stage` 分两块。 **关卡头**：`name`（五语言）、`id`、`background`、`music`、`bossMusic`、`bgmStyle`、
`length`、`playerSpawn`、`storyScene`（Boss 前剧情场景）、`endingId`。 **事件列表** `events`：每个 `StageEvent` 只有 `tick`
（绝对时刻）和 `type`，其余字段按类型使用，且 **必须按 tick 升序排列**（运行时顺序扫描，乱序会算错下一个触发点）。

| 类型        | 含义      | 主要载荷                                                                         |
|-------------|-----------|----------------------------------------------------------------------------------|
| `Wave`      | 一波杂兵  | 敌人贴图、弹幕 pattern、数量、生成间隔、HP、路径、起终点点、速度、掉落、音乐/SFX |
| `Boss`      | Boss 登场 | 角色、名字、HP、入场位置、开场对话、音乐、阶段列表                               |
| `Dialogue`  | 播放对话  | 对话文档 id                                                                      |
| `SpellCard` | 播放符卡  | 符卡 id                                                                          |
| `Music`     | 切换音乐  | 音乐资产 id                                                                      |
| `Effect`    | 触发演出  | 效果 id                                                                          |
| `Wait`      | 空等      | `duration`                                                                       |
| `Clear`     | 关卡结束  | 无                                                                               |

本目录 13 个文件：

| 文件                             | 行数      | 作用                                                |
|----------------------------------|-----------|-----------------------------------------------------|
| `StageModule.hpp` / `.cpp`       | 321 / 676 | 模块主类：文档访问、编辑漏斗、命令、画布拖拽        |
| `StageInspector.hpp` / `.cpp`    | 87 / 392  | 检查器：关卡属性段、事件段骨架、阶段索引、警告      |
| `StageEventEditor.cpp`           | 590       | 八种事件类型的检查器行                              |
| `StageTimeline.hpp` / `.cpp`     | 62 / 319  | 八条类型轨道、命令栏、播放头、右键菜单              |
| `StageSupport.hpp`               | 374       | 五语言编辑行、提交式控件、id 下拉、快照撤销、枚举名 |
| `StageValidation.cpp`            | 210       | 引用完整性检查                                      |
| `StageContentQuery.cpp`          | 133       | 内容 id 列表与本地化显示名                          |
| `StageCommands.cpp`              | 357       | 增删复制移动命令 + 画布拖拽事务                     |
| `StagePreviewScene.hpp` / `.cpp` | 118 / 316 | 引擎 `StagePreview` 适配、确定性 seek、指针手势     |

#### `StageModule.cpp` — 关卡编辑器主控（676 行）

**它解决什么问题**：这个文件是模块的「大脑」，持有当前关卡 id、选中事件、撤销栈和三个 UI
部件，并保证「改文档」永远按同一套流程：压快照 → 更新脏标记 → 重算引用问题 → 刷新面板 → 节流刷新预览。所有面板、动作、画布拖拽只能通过它改文档。

**关键内容**：

- `initialize()` — 建 40ms 单次定时器；创建 `StagePreviewScene`；连撤销栈的 `indexChanged/cleanChanged`
  到脏状态更新；加载预览偏好；定义动作；连接语言切换、项目内容变化、画布每帧播放信号。
- `editStage(mutator, structural)` — **唯一写入口**：复制 `before` → 执行 `mutator` → 按 id 重取 `after` → 压快照 →
  `afterEdit()`。
- `afterEdit()` / `updateDirty()` — `structural=true`（事件/阶段数量变了）要重建检查器并 `canvas->refreshProject()`；脏状态由
  `undo_->isClean()` 推导并同步给 `DocumentManager`。
- `schedulePreviewRefresh()` / `refreshPreviewNow()` — 40ms 合并连续编辑；刷新时若画布内容尺寸和场景逻辑尺寸不符才整体重挂，否则只把播放头
  seek 回去。
- `layoutCanvasSize()` / `currentLayout()` — 从 `GameConfig::layout` 算「游戏区 + 侧栏」外框作为画布逻辑分辨率，让编辑器预览和生成游戏一致。

```cpp
void StageModule::editStage(const std::function<void(Stage &)> &mutator, bool structural)
{
    Stage *doc = mutableStage();
    if (doc == nullptr || !mutator) { return; }
    Stage before = *doc;
    mutator(*doc);
    const Stage *after = stage();   // 按 id 重新取，契约不允许跨编辑保存指针
    if (after == nullptr) { return; }
    pushSnapshot(before, *after);
    afterEdit(structural);
}
```

**工作流程**：`initialize()` → `openDocument()` 装载 → 面板调 `editStage()` 压快照并标脏 → 面板与预览节流刷新。

**它和谁协作**：被 `MainWindow`/`ModuleRegistry` 调用，创建并驱动检查器、时间轴、预览场景，并使用 `EditorContext` 的服务。

**初学者提示**：这是理解模块的最佳样本。按 `initialize()` → `openDocument()` → `editStage()` → `afterEdit()` →
`refreshPreviewNow()` 的顺序读。

#### `StageTimeline.cpp` — 事件时间轴（319 行）

**它解决什么问题**：关卡是「时间上的艺术」，需要一个能一眼看到全部事件、能拖动改时刻的面板。它把 `events` 投影成
`TimelineModel` 的八条轨道（每种 `StageEventType` 一条），接上视图信号再转成模块命令。

**关键内容**：

- `blockLength(event)` — 事件块显示长度。`StageEvent` 没有统一时长，所以按类型估算：波次 `max(30, count × spawnInterval)`
  、Boss 各阶段 `duration` 之和（至少 600）、对话 180、音乐 240、效果 60、符卡 300、等待 `duration`、通关 60。这是 **显示值**
  ，不是运行数据。
- `createUi()` — 命令栏（类型下拉 + Add/Duplicate/Delete/Jump to/Play from）与 `TimelineWidget`；信号
  `playheadMoved/Released` → `seekCanvas()`，`eventSelected` → `selectEvent(id-1)`，`eventMoved` → `moveEventToTick()`，
  `deleteRequested` → 选中删除，`contextMenuRequested` → 右键菜单。
- `rebuild()` — 从文档重建：八条轨道、每个事件一个块（`id = 事件下标 + 1`、起始 tick、估算长度、标签、选中态；有引用问题的事件涂警告色），最后恢复选中和播放头。
- `showContextMenu()` — 空白处插入 wave/boss，事件上复制/删除/跳转/从选中播放。

```cpp
[[nodiscard]] int blockLength(const StageEvent &event)
{
    switch (event.type)
    {
        case StageEventType::Wave:
        {
            const int count = std::max(1, event.wave.count);
            return std::max(30, count * std::max(1, event.wave.spawnInterval));
        }
        case StageEventType::Boss:
        {
            int total = 0;
            for (const vstg::data::BossPhaseSpec &phase: event.boss.phases)
            { total += std::max(60, phase.duration); }
            return total > 0 ? total : 600;
        }
        // ……其余类型
    }
}
```

**工作流程**：`rebuild()` 把文档投影成模型 → 用户手势发信号 → 模块命令改文档 → 面板重建。

**它和谁协作**：只与 `StageModule` 和框架时间轴交互，不碰 `ContentDatabase` 和撤销栈，是「面板只发信号」的示范。

**初学者提示**：注意 `event.id = 下标 + 1`：模型用 0 表示「没有事件」，所以真实事件从 1 编号，面板收到 id 后统一 `-1`。先看
`createUi()` 的信号连接表就能掌握全部接口。

#### `StagePreviewScene.cpp` — 画布上的关卡预览（316 行）

**它解决什么问题**：让关卡在唯一画布上「像游戏一样」跑起来，并支持在画面上点选事件、拖动改时刻。它几乎不画东西：背景、敌机、弹幕、Boss、HUD
由引擎 `vstg::preview::StagePreview` 用 `GameSession` 模拟并绘制，本文件是「适配器 + 交互层」。

**关键内容**：

- `logicalSize()` — 返回 `module_->layoutCanvasSize()`，即 `GameScreenLayout` 的外框，保证预览比例和生成游戏一致。
- `rebuild()` — 从当前（可能未保存的）文档重建引擎模拟：`preview_.setLayout(layout)`、
  `preview_.setStage(content, id, playerCharacterId, difficulty)`；失败时记 `lastError_`。
- `seek()` / `advance()` — 转发给引擎；引擎的 `seek()` 会从 tick 0 重放或跳到指定 tick，因此可复现。
- `draw()` — 有效时委托引擎预览；无效时画渐变背景和错误文字，避免闪黑屏。
- `onPointerPress()` — 用 `preview_.pickEventAt(logical)` 命中事件标记；命中则选中并 `beginCanvasEventDrag(index)`
  开始拖拽事务，空白处清空选择。
- `onPointerMove()` — 鼠标位移换算成 tick 增量（`tickDeltaForPixels`），调 `updateCanvasEventDrag()` 实时改时刻（不压撤销）。
- `onPointerRelease()` — `endCanvasEventDrag(dragMoved_)`：拖过就压 **一条**撤销；只是点选则什么都不做。
- `onPointerDoubleClick()` — 选中事件并把焦点移到检查器；`pointerHint()`/`statusLine()` 给画布底部提示。

```cpp
void StagePreviewScene::onPointerMove(const PreviewPointerEvent &event)
{
    if (!dragging_ || module_ == nullptr || !valid_) { return; }
    const int deltaTicks = tickDeltaForPixels(event.logical.x - static_cast<float>(dragStartX_));
    const int newIndex = module_->updateCanvasEventDrag(dragStartTick_ + deltaTicks);
    if (newIndex < 0) { return; }
    dragMoved_ = true;
    dragEventIndex_ = newIndex;
    const int tick = module_->canvasDragTick();
    if (tick >= 0) { dragCurrentTick_ = tick; }
    preview_.setSelectedEvent(newIndex);
}
```

**工作流程**：模块刷新 → `rebuild()` 把文档灌入引擎预览 → 每帧 `seek/advance/draw` → 指针手势转成模块命令。

**它和谁协作**：被 `StageModule` 创建和刷新，调用其选中/拖拽接口和引擎预览，不直接读写文档。

**初学者提示**：这个文件展示了「适配器」的价值：编辑器手势与引擎模拟彻底隔开。先读 `rebuild()`/`draw()` 看文档如何喂给引擎，再读三个
`onPointer*` 看鼠标如何变成模块命令。

#### `StageCommands.cpp` — 事件命令与画布拖拽事务（357 行）

**它解决什么问题**：插入、删除、复制、移动这几个操作同时被工具菜单、时间轴命令栏、画布拖拽三个入口调用。集中在这里，三个入口共享同一套行为：选择跟随、列表保持有序、撤销一致。

**关键内容**：

- `makeEvent(type, tick)` — 新事件默认值：波次 5 只 `enemy_fairy` + 项目第一个 pattern + 路径左到右；Boss 3000 HP + 一个
  1000 HP/1200 tick 阶段；对话/符卡/音乐取第一个候选 id。
- `insertEvent(event)` — 找到第一个 tick 更大的位置插入（保持升序），先设选中再 `editStage(..., structural=true)`。
- `deleteSelectedEvent()`/`duplicateSelectedEvent()` — 删除夹选择；复制后时刻后移半秒。
- `moveEventToTick()` — 夹紧到 `[0, length]`，摘除再按新 tick 插回，保持有序并更新选中。
- `beginCanvasEventDrag()` / `updateCanvasEventDrag()` / `endCanvasEventDrag(commit)` — 拖拽事务：开始保存整份
  `canvasDragBefore_`；更新时就地改时刻并重排（让时间轴与画布同步），只重算问题和预览，不进撤销；结束时没动过当普通点选，动了压一条快照，
  `commit=false` 则整份还原。
- `jumpToSelectedEvent()` / `playFromSelectedEvent()` / `validateReferences()` / `notifyIssues()` — 跳转、从选中播放、手动校验与状态栏报告。

```cpp
void StageModule::endCanvasEventDrag(bool commit)
{
    if (!canvasDragActive_) { return; }
    const bool moved = canvasDragMoved_;
    const int index = canvasDragIndex_;
    canvasDragActive_ = false;
    canvasDragMoved_ = false;
    canvasDragIndex_ = -1;
    Stage *doc = mutableStage();
    if (doc == nullptr) { return; }
    if (!moved) { return; }              // 只是点选：没有改动，没有历史
    if (!commit) { *doc = canvasDragBefore_; /* 还原并刷新 */ return; }
    pushSnapshot(canvasDragBefore_, *doc); // 整个手势 = 一条撤销
    selectedEvent_ = index;
    afterEdit(true);
}
```

**工作流程**：菜单/命令栏直接插删复制移动；画布走 begin/update/end 三段式；两条路径都汇到快照与 `afterEdit()`。

**它和谁协作**：与 `StageModule.cpp` 共用同一个类，被时间轴和画布场景调用，使用 `StageSupport.hpp` 的 `SnapshotCommand`。

**初学者提示**：这里有意把「界面反馈」和「撤销粒度」分开：拖动中实时改（看得见），松手才进历史（不会历史爆炸）。这是编辑器代码的通用模式。

#### `StageValidation.cpp` — 引用校验（210 行）

**它解决什么问题**：关卡里很多字段是别的文档的
id（背景、音乐、pattern、对话、符卡、剧情场景、结局、角色），那些文档可能被改名或删除，引用就断了。本文件把断掉的引用找出来，供时间轴涂警告色、检查器显示、状态栏提示。

**关键内容**：

- `computeIssues()` — 全量重算：关卡头的 `background`、`music`、`bossMusic`；扫描所有 `Story` 文档找 `storyScene` 和
  `endingId`（它们嵌在 scenes/endings 列表里）；再按事件类型检查（波次的 pattern/音乐/SFX、Boss 的角色/对话/音乐/各阶段
  pattern 与符卡、对话、符卡、音乐事件）。
- `StageReferenceIssue` — `{eventIndex, message}`，`eventIndex < 0` 表示问题属于关卡头。
- `eventHasIssue()` / `eventIssueMessages()` — 供时间轴染色和检查器/状态栏取文本。

```cpp
if (!doc->background.empty() && db->findBackground(doc->background) == nullptr)
{
    add(-1, tr("stage.warning.missingBackground", "Missing background: %1")
        .arg(stageditor::qs(doc->background)));
}
```

**工作流程**：编辑后 `computeIssues()` 全量重算 → 生成问题清单 → 时间轴染色、检查器与状态栏提示。

**它和谁协作**：只读 `ContentDatabase` 与当前 `Stage`，由模块在 `afterEdit()`/`refreshDocumentUi()` 调用。

**初学者提示**：校验函数不修数据、不改脏标记，只产出问题清单，是很干净的设计。`findXxx()` 返回 `nullptr` 表示找不到，是本项目统一的风格。

#### `StageSupport.hpp` — 关卡模块的小工具（374 行）

**它解决什么问题**：检查器和事件编辑器里充满重复小控件：五语言文本行、只在回车/失焦提交的输入框、内容 id
下拉框、快照撤销命令。这些与业务无关、被多个文件共用，于是集中成 header-only 头文件。

**关键内容**：

- `qs()`/`toStd()`/`toQColor()`/`toColor()`/`vgstgClamp()`/`tr()` — 字符串、颜色互转与夹紧、翻译助手；`LocaleFields`
  是五行「语言代码 + 单行输入」的五语言编辑器，只在 `editingFinished` 回调。
- `makeSpin()`/`makeLineEdit()`/`makeEditableCombo()`/`makeTextureCombo()` — 提交式控件工厂（`live` 控制是否边输入边回调）。
- `ComboEntry`/`fillIdCombo()`/`makeIdCombo()` — 内容 id 下拉，找不到的 id 保留成「 (missing)」条目；`SnapshotCommand<T>` —
  泛型快照撤销命令（下方代码）；`eventTypeName()`/`enemyPathName()`/`difficultyName()` — 枚举的 i18n 名。

```cpp
template<typename T>
class SnapshotCommand final : public QUndoCommand
{
public:
    SnapshotCommand(T before, T after, std::function<void(const T &)> apply, bool *suppress)
        : before_(std::move(before)), after_(std::move(after)),
          apply_(std::move(apply)), suppress_(suppress) {}
    void undo() override { if (apply_) { apply_(before_); } }
    void redo() override
    {
        // 压栈时 QUndoStack 会立刻调一次 redo()，而改动已经在文档里，跳过。
        if (suppress_ != nullptr && *suppress_) { return; }
        if (apply_) { apply_(after_); }
    }
};
```

**它和谁协作**：检查器、事件编辑器、时间轴、模块、画布场景都 include 它。

**初学者提示**：`suppress` 指针解决一个真实细节：`QUndoStack::push()` 会马上调用新命令的 `redo()`
。理解它，就懂了快照命令为什么需要「知道自己在压栈」。

#### `StageInspector.cpp` 与 `StageEventEditor.cpp` — 检查器与事件编辑行

**检查器**（`StageInspector.cpp`，392 行）负责「选中什么显示什么」：`rebuild()` 先 `clear()`，没有文档就显示提示；否则依次
`buildStageSection()`（五语言名字、只读 id、背景、音乐/Boss 音乐、BGM 风格、长度+秒数、玩家出生点、剧情场景、结局、预览难度/种子、校验按钮）、
`buildStageWarnings()`（头部引用问题）、事件段（有选中就 `buildEventSection()`，否则提示）。`buildEventSection()` 显示类型和
tick 编辑，再按类型分派到另一个文件的 `buildWaveEditor()` 等函数，最后是复制/删除/跳转/播放按钮行。`mutatePhase()`/
`clampPhaseIndex()` 负责 Boss 阶段索引的安全夹紧。检查器只依赖模块的只读访问器和 `editStage()`；`rebuild()`
采用全量重建而不是增量更新，足够快，也避免同步 bug。

**事件编辑行**（`StageEventEditor.cpp`，590 行）是检查器的续篇，只实现各 `buildXxxEditor()`：匿名命名空间里的
`patternEntries()`/`audioEntries()`/`dialogueEntries()`/`spellCardEntries()`/`characterEntries()` 把内容 id
与本地化名字组合成下拉项。`buildWaveEditor()` 编辑贴图、pattern、数量、间隔、HP、路径、起终点、速度、掉落、音乐、SFX；
`buildBossEditor()` 编辑角色、名字、贴图、HP、入场、对话、音乐、BGM 风格并调用 `buildBossPhaseList()`（阶段列表有新增/删除/上移/下移，
**增删阶段是结构变化**，上下移只交换顺序）。其余 `buildDialogueEditor()`/`buildSpellCardEditor()`/`buildMusicEditor()`/
`buildEffectEditor()`/`buildWaitEditor()` 都很薄：一个 id 下拉或一个数值框。每个 `mutate` 闭包都会再检查一次 `eventIndex`
是否越界。

#### `StageContentQuery.cpp` — 内容查询（133 行）

`patternIds()`、`dialogueIds()`、`spellCardIds()`、`audioIds(bool musicOnly)`（按 `AudioCategory::Music` 过滤）、
`characterIds()`、`textureIds()`（转发 `AssetDatabase::textures()`）给检查器提供列表；`localizedPatternName()`、
`localizedDialogueName()`、`localizedSpellCardName()`、`localizedAudioName()`、`localizedCharacterName()`、
`localizedBackgroundName()` 统一走 `localizedOrId()`：解析出本地化文本就用它，否则退回 id。

**小结 / Recap**

- 一个关卡 = 关卡头 + 按 tick 升序的事件列表；默认 60 tick/秒。
- `StageModule` 是主控，`editStage()` 是唯一写入口，负责快照撤销、脏标记、校验与面板/预览刷新（40ms 合并）。
- 时间轴把事件放八条类型轨道，事件 id 统一 `下标 + 1`；预览场景是引擎 `StagePreview` 的适配器，拖拽事务把实时反馈与撤销粒度分开。

### 6.20 `modules/danmaku`：弹幕编辑器

本章导读：关卡管「什么时候发生什么」，弹幕模块管「飞机和 Boss 具体射出什么样的子弹」。这一节解释「发射器」这个核心概念，再看模块如何把参数编辑、时间轴和实时预览串起来。

#### 领域概念：弹幕、发射器与波次

「弹幕」（danmaku）指射击游戏里成片飞来的子弹。逐颗摆子弹不现实，所以数据模型用 **发射器**（emitter）：一条规则描述「从哪、第几
tick 开始、持续多久、每隔几 tick、一次发几颗、以什么角度和速度飞出」，运行时按规则批量生成子弹。

一个 `DanmakuPattern` 文档包含五语言名字 `name`、`loop`（是否循环）和一组 `EmitterSpec`。`EmitterSpec` 字段分五组：

| 分组 | 字段                                                                                                            | 含义                                                           |
|------|-----------------------------------------------------------------------------------------------------------------|----------------------------------------------------------------|
| 时间 | `startTick`、`duration`、`interval`、`count`                                                                    | 开始时刻、持续时长、波间隔、每波颗数                           |
| 运动 | `angle`、`spread`、`speed`、`speedJitter`、`angleJitter`、`accel`、`maxSpeed`、`angularVelocity`、`spinPerWave` | 基础角度、扇形角、初速、抖动、加速度、限速、自旋、每波额外旋转 |
| 瞄准 | `aim`、`aimSpread`、`aimLeadTicks`                                                                              | 瞄准模式、随机散布、预判提前量                                 |
| 位置 | `origin`                                                                                                        | 相对发射点的偏移                                               |
| 外观 | `bullet`（内联 `BulletSpec`），以及 schema v2 引用 `shapeId`/`motionId`/`laserId`/`advancedId`                  | 子弹外观与运动；引用为空时用内联/默认行为                      |

`EmitterType` 七种：`Ring` 环形、`Fan` 扇形、`Aimed` 瞄准、`Random` 随机、`Spiral` 螺旋、`Burst` 齐射、`Laser` 激光。`AimMode`
五种：`None`、`Player`（瞄准玩家）、`PlayerLead`（预判移动）、`Fixed`、`Random`；编辑器用画布上的沙盒目标点代表玩家。模式长度从发射器推算：最晚结束时刻向上取整到整秒。

本目录 12 个文件：

| 文件                               | 行数      | 作用                                              |
|------------------------------------|-----------|---------------------------------------------------|
| `DanmakuModule.hpp` / `.cpp`       | 254 / 696 | 主控：文档访问、编辑漏斗、发射器命令、查询        |
| `DanmakuInspector.hpp` / `.cpp`    | 71 / 220  | 检查器：模式头与发射器列表、发射器头部            |
| `DanmakuEmitterEditor.cpp`         | 337       | 发射器 timing/motion/aim/origin/bullet/引用/警告  |
| `DanmakuSupport.hpp`               | 286       | 五语言编辑行、提交式控件、id 下拉、快照撤销       |
| `DanmakuQuery.cpp`                 | 98        | shape/motion/laser/advanced/纹理 id 与本地化名    |
| `DanmakuValidation.cpp`            | 84        | 失效 v2 引用检查 + 预览错误查询                   |
| `EmitterTimeline.hpp` / `.cpp`     | 59 / 220  | 每个发射器一条轨道、拖动改起始 tick、命令栏       |
| `DanmakuPreviewScene.hpp` / `.cpp` | 99 / 251  | 引擎 `BulletPreview` 适配、沙盒瞄准目标、指针交互 |

#### `DanmakuModule.cpp` — 弹幕编辑器主控（696 行）

**它解决什么问题**：职责与 `StageModule` 同构——持有当前 pattern、撤销栈和三个 UI
部件，所有编辑经过同一个漏斗。区别是命令集换成发射器增/删/克隆/上下移，预览长度自动推算，画布大小取 `GameConfig` 的逻辑分辨率。

**关键内容**：

- `initialize()` — 定时器、场景、撤销栈信号、动作、语言/项目/播放信号，与 Stage 版逐项对应。
- `editPattern(mutator, structural)` — 唯一写入口：复制 before → 改 → 按 id 重取 after → 压
  `SnapshotCommand<DanmakuPattern>` → `afterEdit()`。
- `patternLengthTicks()` — 遍历发射器求 `startTick + duration` 最大值，至少 300，再向上取整到整秒。
- `makeDefaultEmitter()`/`uniqueEmitterId()` — 新发射器默认 Ring、12 颗、360°、8 tick 间隔，id 冲突自动追加后缀。
- `insertEmitter()`/`addEmitter()`/`cloneSelectedEmitter()`/`deleteSelectedEmitter()`/`moveSelectedEmitterUp()`/
  `moveSelectedEmitterDown()` — 发射器命令；克隆换 id、起始 tick 后移 30；上下移后刷新检查器列表。
- `setEmitterStartTick()`/`togglePatternLoop()` — 时间轴拖动与循环开关的写入口。

```cpp
int DanmakuModule::patternLengthTicks() const
{
    const DanmakuPattern *doc = pattern();
    if (doc == nullptr) { return 3600; }
    int longest = 0;
    for (const EmitterSpec &emitter: doc->emitters)
    {
        longest = std::max(longest, std::max(0, emitter.startTick) + std::max(1, emitter.duration));
    }
    if (longest <= 0) { longest = 300; }
    const int rate = std::max(1, tickRate());
    return ((longest + rate - 1) / rate) * rate;  // 向上取整到整秒
}
```

**工作流程**：`openDocument()` 装载 → `editPattern()` 写文档 → 结构变化重建面板，数值变化节流刷新预览。

**它和谁协作**：被 `MainWindow`/`ModuleRegistry` 调用，创建检查器、时间轴和预览场景，框架服务与 Stage 相同。

**初学者提示**：与 `DanmakuModule.cpp` 对照读 `StageModule.cpp`，会发现模块骨架几乎一样——这正是 6.18 节契约的价值；差异只在命令集和查询函数。

#### `EmitterTimeline.cpp` — 发射器时间轴（220 行）

**它解决什么问题**：把每个发射器的「起始时刻 + 持续时长」画成横向条，能拖、能选、能增删，让时间分布一眼可见。

**关键内容**：

- `createUi()` — Add/Clone/Remove/Up/Down 五个按钮 + `TimelineWidget`；信号接到模块：播放头 → `seekCanvas()`，选中 →
  `selectEmitter(id-1)`，拖动 → `setEmitterStartTick(id-1, tick)`，删除 → 选中并删除。
- `rebuild()` — 清空模型、设 tick 率与模式总长；每个发射器一条轨道（名字 = id · 类型）和一个块（`id = 下标 + 1`、
  `lengthTicks = max(6, duration)`、标签「N bullets · M ticks」）；有引用问题的块涂警告色。
- `updateCommandEnabled()`/`showContextMenu()` — 按选中位置启停按钮；右键克隆/删除/上移/下移或新增。

```cpp
for (int index = 0; index < static_cast<int>(doc->emitters.size()); ++index)
{
    const EmitterSpec &emitter = doc->emitters[static_cast<std::size_t>(index)];
    const QString trackName =
            danmakueditor::tr(*i18n, "danmaku.timeline.track", "%1 · %2")
            .arg(danmakueditor::qs(emitter.id),
                 danmakueditor::emitterTypeName(*i18n, emitter.type));
    model_.addTrack(trackName, QColor());
    TimelineEvent timelineEvent;
    timelineEvent.id = index + 1;   // 0 = 没有事件
    timelineEvent.startTick = std::max(0, emitter.startTick);
    timelineEvent.lengthTicks = std::max(6, emitter.duration);
    model_.addEvent(index, timelineEvent);
}
```

**工作流程**：`rebuild()` 每个发射器一条轨道 → 拖动/选中/删除发信号 → 模块命令 → 重建。

**它和谁协作**：只与 `DanmakuModule` 和框架时间轴交互，不碰文档与撤销。

**初学者提示**：块长度用 `duration`，但拖动只改 `startTick`——「何时开始」与「持续多久」是两个操作。

#### `DanmakuPreviewScene.cpp` — 画布上的弹幕预览（251 行）

**它解决什么问题**：把引擎 `vstg::preview::BulletPreview`（单 pattern
沙盒）接到唯一画布，并加一个编辑器专属能力：用鼠标拖动「假玩家」，立刻观察瞄准类发射器的弹道变化。该操作只影响预览，绝不写文档。

**关键内容**：

- `rebuild()` — 长度取 `patternLengthTicks()`；先 `preview_.setPattern(content, id)` 绑定内容库（解析 v2 引用需要），再
  `preview_.setPatternDocument(*doc)` 灌入 **内存中的当前文档**——未保存修改也能立刻看到就靠这一句（下方代码）。
- `onPointerPress()`/`onPointerMove()` — 把点击/拖动位置夹到逻辑范围后设为瞄准目标并启用。
- `onPointerRelease()` — 不提交任何内容；`onPointerDoubleClick()` 切换目标启用/禁用。
- `pointerHint()` / `draw()` — 提示目标状态；有效时委托引擎预览，无效时画渐变背景和居中错误文字。

```cpp
// rebuild()：id 版 setter 绑定内容库，文档版 setter 应用内存中的最新编辑。
if (preview_.content() != content) { ok = preview_.setPattern(*content, doc->id, &error); }
if (ok) { preview_.setPatternDocument(*doc); }
```

**工作流程**：编辑后 40ms 触发 `refresh()` → `rebuild()` 重灌文档 → 每帧绘制；鼠标只改沙盒目标。

**它和谁协作**：被 `DanmakuModule` 创建和刷新，调用引擎 `BulletPreview` 和 `PreviewServices`，不写 `ContentDatabase`。

**初学者提示**：`setPattern` 解决「引用解析需要内容库」，`setPatternDocument` 解决「未保存编辑要立刻可见」，是引擎专为编辑器留的口子。

#### `DanmakuSupport.hpp` — 弹幕模块的小工具（286 行）

**它解决什么问题**：与 `StageSupport.hpp` 定位相同，是弹幕模块自己的 header-only 工具集，命名空间
`vstg::designer::danmakueditor`，与 Stage 的 `stageditor` 平行、互不干扰。

**关键内容**：转换与翻译助手；`LocaleFields` 五语言编辑行；`makeSpin()`/`makeLineEdit()`/`makeIdCombo()`/
`makeTextureCombo()`/`fillIdCombo()` 控件工厂（保留找不到的 id）；`SnapshotCommand<T>` 快照撤销模板；`emitterTypeName()`/
`aimModeName()` 枚举名。

```cpp
inline void fillIdCombo(QComboBox *combo, const QList<ComboEntry> &entries, const QString &current,
                        const QString &noneLabel)
{
    combo->clear();
    if (!noneLabel.isNull()) { combo->addItem(noneLabel, QString()); }
    for (const ComboEntry &entry: entries) { combo->addItem(entry.label, entry.id); }
    int index = current.isEmpty() ? -1 : combo->findData(current);
    if (index < 0 && !current.isEmpty())   // 保留未知 id
    {
        combo->addItem(current, current);
        index = combo->count() - 1;
    }
    if (index < 0) { index = 0; }
    combo->setCurrentIndex(index);
}
```

**工作流程**：纯工具集，检查器、时间轴与模块在构建控件和压快照时调用。

**它和谁协作**：检查器、发射器编辑行、时间轴、模块、预览场景、查询与校验文件都 include 它。

**初学者提示**：对照 `StageSupport.hpp` 读，注意「相同骨架、不同枚举名」——共享模式但不强行共享代码。

#### `DanmakuInspector.cpp` 与 `DanmakuEmitterEditor.cpp` — 检查器（220 + 337 行）

**检查器**（`DanmakuInspector.cpp`）上半部分是模式头：五语言名字、只读 id、循环开关、自动长度、发射器列表 +
五个命令按钮，以及预览错误红字；下半部分按 `selectedEmitter()` 调 `buildEmitterHeader()` + `buildEmitterIssues()` + 六个字段段。

**发射器编辑行**（`DanmakuEmitterEditor.cpp`）用一个 `emitterMutator(module, emitterIndex)` 闭包统一「定位到第 N 个发射器再改字段」：
`buildEmitterTiming()` 编辑开始/持续/间隔/颗数；`buildEmitterMotion()` 编辑角度/扩散/速度/抖动/加速度/限速/自旋；
`buildEmitterAim()` 编辑瞄准模式/散布/提前量；`buildEmitterOrigin()` 编辑起点偏移；`buildBulletSection()`
编辑子弹贴图/颜色/大小/判定/擦弹/寿命/形状引用；`buildReferenceSection()` 编辑四个 v2 引用（带「— none —」项）。

所有修改都走 `editPattern()`，撤销、脏标记、预览刷新因此集中；`makeSpin` 默认实时回调，拖一次数值会产生多条撤销，想合并可传
`live=false`。

#### `DanmakuQuery.cpp` 与 `DanmakuValidation.cpp` — 查询与校验

`DanmakuQuery.cpp` 提供 `shapeIds()`/`motionIds()`/`laserIds()`/`advancedIds()`/`textureIds()` 与对应的
`localizedXxxName()`：按 id 查文档、解析 `LocalizedText`，空则退回 id，和 `StageContentQuery.cpp` 是同一模式的第二份实现。

`DanmakuValidation.cpp` 的 `computeIssues()` 逐个发射器检查五个引用字段（`shapeId`/`motionId`/`laserId`/`advancedId`/
`bullet.shapeId`），`findShape/findMotion/findLaser/findAdvanced` 返回空指针就记一条
`DanmakuReferenceIssue{emitterIndex, message}`；`emitterHasIssue()`/`emitterIssueMessages()` 供时间轴染色与检查器显示；
`previewError()` 把预览场景的加载错误暴露给检查器。整个文件只读内容库，由模块在 `afterEdit()`/`refreshDocumentUi()` 调用。

**小结 / Recap**

- 弹幕模式 = 名字 + 循环开关 + 一组发射器；发射器描述「何时、从哪、怎么发多少子弹」，模式长度自动推算。
- `DanmakuModule` 与 `StageModule` 骨架相同：`editPattern()` 唯一写入口、快照撤销、节流预览、引用校验；时间轴每个发射器一条轨道，拖块只改起始
  tick。
- 画布预览复用引擎 `BulletPreview`：`setPattern` 绑内容库、`setPatternDocument` 让未保存编辑立刻可见，拖动的「假玩家」只是沙盒状态。

### 6.21 `modules/bullet`：子弹设计器

本章导读：`bullet` 模块同时管理五种内容文档（形状、运动、激光、进阶子弹、符卡），用「文档浏览器 + 编辑页 +
画布沙盒」布局工作。这一节先补子弹相关的领域知识（尤其「用数学表达式描述运动」），再逐个拆文件，重点是数学编辑器、预览场景和自带的进阶子弹模拟。

#### 领域概念：形状、运动、激光、进阶子弹与符卡

**基础外观**由 `BulletSpec` 描述：贴图、颜色、大小、判定半径 `hitbox`、擦弹半径 `grazeRadius`、寿命 tick。弹幕发射器可以直接内联使用它。

**子弹形状**（`BulletShape`）把外观升级成可复用资源：七种 `ShapeKind`（`Texture`/`Circle`/`Ellipse`/`Polygon`/`Ring`/`Star`/
`Capsule`），字段有颜色、描边、加色混合、半径、内半径、边数；多边形/星形可用归一化到 `[-1,1]`
的顶点列表（hull）描述轮廓，也可用数学表达式按角度参数化半径自动生成顶点。

**子弹运动**（`BulletMotion`）是最硬核的部分：它不是预设轨迹枚举，而是六个 **表达式槽**——`speedExpression`、
`angleExpression`、`accelExpression`、`xExpression`、`yExpression`、`sizeExpression`。每个槽可写普通表达式（如
`90 + 40 * sin(t * 0.09)`），也可写 LaTeX，由 Designer 的数学引擎识别并降级成同一种表达式；`MotionKind`（`Linear`/
`Accelerate`/`Curve`/`Sinusoidal`/`Homing`/`Parametric`）只是分类标签。可用变量：`t`、`tick`、`speed`、`angle`、`x`、`y`、
`playerX`、`playerY`、`size`、`count`；空表达式 = 不生效。 **这把「写弹幕」变成了「写函数」**，所以编辑器必须提供实时校验、曲线图和生成的
C++ 表达式。

**激光**（`LaserSpec`）有生命周期：预热 warmup → 激活 active → 冷却 cooldown（各以 tick
计）；还有宽度、长度、旋转速度、长度变化速度、判定/擦弹开关、贴图、颜色、预热透明度、可选的 `motionId`。

**进阶子弹**（`AdvancedBulletSpec`）解决「瞄准玩家、扇形散射、飞行中途分裂」：瞄准/散布/提前量、数量、速度与加速度、自旋、寿命、判定，以及分裂参数（
`splitShapeId`、`splitAtTick`、`splitCount`、`splitSpeed`、`splitSpread`）。引擎没有 `setAdvanced()`，由模块自带的确定性模拟预览。

**符卡**（`SpellCard`）是 Boss 的必杀演出：五语言名字与持有者、角色/pattern 引用、持续
tick/HP/奖励分/超时、背景与立绘、七种效果之一、开始音效、宣告语音、BGM 风格；画布沙盒还能设位置、网格与拖尾。

本目录 26 个文件：

| 文件                                                    | 行数      | 作用                                                                     |
|---------------------------------------------------------|-----------|--------------------------------------------------------------------------|
| `BulletModule.hpp` / `.cpp`                             | 192 / 907 | 主控：五种文档、编辑页装配、增删克隆、保存与脏状态、动作                 |
| `BulletEditorSupport.hpp` / `.cpp`                      | 164 / 187 | `BulletUi` 多语言绑定、`BulletEditorHost` 服务、共享小工具               |
| `BulletDocumentPanel.cpp` / `BulletDocumentPanel.hpp`   | 100 / 296 | 左侧文档浏览器：类型下拉 + 文档列表 + New/Clone/Delete                   |
| `MathMotionEditor.hpp` / `.cpp`                         | 154 / 829 | 数学运动编辑器：六槽缓冲、LaTeX 降级、校验、曲线、C++ 输出、Apply/Revert |
| `CurvePlot.hpp` / `.cpp`                                | 61 / 222  | 采样曲线图：折线、网格、零基线、坐标标签                                 |
| `BulletPreviewScene.hpp` / `.cpp`                       | 144 / 589 | 六模式画布场景：引擎预览切换 + 进阶子弹自绘                              |
| `AdvancedBulletSim.hpp` / `.cpp`                        | 101 / 217 | 进阶子弹确定性模拟：瞄准/预判、扇射、积分、分裂、剔除                    |
| `ShapeEditor.cpp` / `ShapeEditor.hpp`                   | 74 / 414  | 形状编辑页：七种形状字段、多边形顶点表、表达式生成 hull                  |
| `LaserEditor.cpp` / `LaserEditor.hpp`                   | 87 / 377  | 激光编辑页 + 生命周期色条                                                |
| `AdvancedBulletEditor.cpp` / `AdvancedBulletEditor.hpp` | 58 / 350  | 进阶子弹编辑页：瞄准/数量/速度/分裂/外观                                 |
| `SpellCardEditor.cpp` / `SpellCardEditor.hpp`           | 58 / 448  | 符卡编辑页：名字/引用/数值/背景/表情/效果/音频/BGM                       |
| `LocalizedTextEdit.cpp` / `LocalizedTextEdit.hpp`       | 63 / 93   | 单行五语言文本编辑器                                                     |
| `TexturePicker.cpp` / `TexturePicker.hpp`               | 67 / 174  | 纹理下拉 + 文件导入按钮                                                  |

#### `BulletModule.cpp` — 子弹设计器主控（907 行）

**它解决什么问题**：与前面模块最大的不同是「一个模块管五种文档」。界面不是单个检查器，而是左半边的文档浏览器 + 右半边
`QStackedWidget` 里叠着的五个专用编辑页 + 一个预览沙盒设置组。模块负责把「浏览器选中了哪个文档」翻译成「显示哪个编辑页、画布进入哪种模式、在
DocumentManager 里登记」。

**关键内容**：

- `initialize()` — 把 `EditorContext` 字段搬进 `host_`（接上 `documentEdited/status/error` 回调），创建 `BulletUi` 与
  `BulletPreviewScene`，定义动作并连接语言切换。
- `buildInspector()` — 首次调用时搭 UI：`QSplitter` 左边 `BulletDocumentPanel`，右边 `QStackedWidget`（5 个编辑页 + 空页）+
  沙盒选项组。每个编辑页构造时拿到 `DocumentAccessor` 闭包（如 `[this]() { return currentShape(); }`），因此永远通过模块取当前文档。
- `activateInternal(type, id, registerWithDocuments)` — 核心切换：记类型/id → 浏览器同步 → `showEditorPage(type)` 切页并
  `loadDocument()` → 场景进入对应模式 → 登记 `DocumentManager` → seek 一帧让预览立刻出现。
- `currentShape()` 等五个访问器每次按 id 重新查，绝不缓存指针。
- `documentEdited()` — 编辑页改字段时调 `markDirty`、`scene_->reload()`、seek 一帧并更新浏览器标签。
- `hasUnsavedChanges()` — 遍历 `DocumentManager` 里 `owner == this` 且 `dirty` 的文档（下方代码），因为本模块可能同时打开多份。
- `createDocument()`/`cloneCurrentDocument()`/`deleteCurrentDocument()` — 新建走 `Project::createContentDocument()`
  ；克隆先建空文档再用模板函数 `replaceDocument()` 复制源文档并保存；删除前用 `AssetDatabase::usagesOf()` 列出引用并确认。
- 当前文档失效时 `selectFirstDocument()` 按 shape→motion→laser→advanced→spell 顺序找第一个。

```cpp
bool BulletModule::hasUnsavedChanges() const
{
    if (ctx_ == nullptr || ctx_->documents == nullptr) return false;
    const QList<OpenDocument> documents = ctx_->documents->documents();
    for (const OpenDocument &document: documents)
    {
        if (document.owner == const_cast<BulletModule *>(this) && document.dirty) return true;
    }
    return false;
}
```

**工作流程**：项目打开 → 建 UI 并选第一个文档 → `activateInternal()` 切编辑页和预览模式 → 编辑触发 `documentEdited()` →
保存。

**它和谁协作**：创建并协调文档浏览器、五个编辑页和预览场景；共享设施来自 `BulletEditorSupport`；使用项目、资源、文档、画布与快捷键服务。

**初学者提示**：这是「一个模块多种文档」的范本。两个关键设计：编辑页拿到 `DocumentAccessor` 闭包而不是裸指针；脏状态查询走
`DocumentManager` 而不是模块自己的 bool。

#### `BulletEditorSupport.cpp` — 共享编辑设施（187 + 164 行）

**它解决什么问题**：五个编辑页和浏览器都需要 i18n 绑定、共享服务、内容 id 下拉框填充。集中成一对 `.hpp`/`.cpp` 避免重复。

**关键内容**：

- `BulletUi` — i18n 绑定器：`bind()` 按控件类型设置 `QLabel` 文本、`QGroupBox` 标题或按钮文字；`bindTip()` 绑 tooltip；
  `bindAction()` 绑动作；`bindCombo()` 绑下拉项；`retranslate()` 一次性重设所有登记项。内部用 `QPointer` 持有控件；`bind()`
  绑定时就设置一次文字，初始显示无需另写 fallback。
- `BulletEditorHost` — 编辑页的服务结构体：`i18n/project/assets/canvas/theme`、`documentEdited` 回调、`status/error` 回调，以及
  `tr()`、`projectOpen()`、`content()`、`notifyEdited()`、`showStatus()`、`showError()`。
- `fillDocumentCombo()`/`fillEnumCombo()`/`comboDocumentId()` 填充与读取下拉框；`toQColor()`/`fromQColor()`/
  `usageSummary()` 颜色互转与被引用摘要。

```cpp
void BulletUi::bind(QWidget *widget, const QString &key, const QString &fallback)
{
    if (widget == nullptr) return;
    widgetTexts_.append(WidgetText{widget, key, fallback, false});
    if (auto *label = qobject_cast<QLabel *>(widget)) { label->setText(tr(key, fallback)); }
    else if (auto *group = qobject_cast<QGroupBox *>(widget)) { group->setTitle(tr(key, fallback)); }
    else if (auto *button = qobject_cast<QAbstractButton *>(widget)) { button->setText(tr(key, fallback)); }
}
```

**工作流程**：纯工具集；语言切换时 `retranslate()` 按绑定表重设所有文字。

**它和谁协作**：`BulletModule.cpp`、浏览器、五个编辑页、`BulletPreviewScene.cpp` 都使用。

**初学者提示**：语言切换需要「重译已存在的控件」，绑定表就是这个待重译清单；`QPointer` 避免控件被删后留悬空指针。

#### `MathMotionEditor.cpp` — 数学/LaTeX 运动编辑器（829 行）

**它解决什么问题**：子弹运动由数学表达式定义，作者需要能写、即时验证、看见曲线、看懂生成结果的编辑器。它给六个槽位各一份「编辑缓冲区」：切槽时保存当前槽、加载目标槽；
**只有按 Apply 才写进文档**，半截表达式不会污染内容。

**关键内容**：

- `SlotBuffer{QString text; bool latex;}` 六槽数组与 `activeSlot_`；`buildUi()` 搭出文档头、下拉、代码编辑器、参考面板、曲线图与按钮。
- `refreshFromDocument()` — 把六个槽载入缓冲区；若文档有 `latexSource`，把与它降级结果相同的槽标记成 LaTeX 模式并设为当前槽。
- `onSlotChanged()`/`onModeChanged()` — 切槽先 `storeActiveSlot()`；从 LaTeX 切回表达式时立即
  `mathexpr::latexToExpression()` 降级。
- `compileBuffer()` — 核心：空文本中性；LaTeX 先降级再 `Expression::compile()`；普通文本直接编译，返回错误、降级表达式与编译结果。
- `updateValidation()` — 每次文本变化都编译：失败红字显示解析错误、曲线图显示无效；成功绿字、把样本点交给 `CurvePlot`，并用
  `expression.toCpp()` 输出 C++。
- `samplePlot()` — 用一组合理飞行上下文（speed=3、angle=90、x=480、y=200、playerX/Y、size、count）从 tick 0 采样到用户设定 tick
  数，非有限值按 0 处理。
- `apply()` — **先编译全部六槽**，任一失败就弹框放弃；全部合法才写入文档，LaTeX 槽把原文存进 `latexSource`。
- `revert()`/`loadPreset()`/`runSelfTest()` — 丢弃缓冲区重载、六种示例预设、运行数学自检。

```cpp
bool compileBuffer(const QString &text, bool latex, QString *error, QString *lowered,
                   Expression *expression)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) { /* 空 = 中性，合法 */ return true; }
    std::string conversionError;
    if (latex)
    {
        const std::string plain = mathexpr::latexToExpression(trimmed.toStdString(), &conversionError);
        if (!conversionError.empty()) { /* 报错 */ return false; }
        Expression compiled = Expression::compile(plain, &compileError);
        // ……校验 compiled.valid()、输出 lowered/expression
        return true;
    }
    Expression compiled = Expression::compile(trimmed.toStdString(), &compileError);
    // ……普通表达式分支
}
```

**工作流程**：`refreshFromDocument()` 填缓冲区 → 输入触发 `updateValidation()` 编译与采样 → Apply 时整体校验后写文档。

**它和谁协作**：使用 `framework/mathexpr/Expression.hpp` 的 `Expression`/`EvalContext`/`latexToExpression`/`selfTest`；用
`CurvePlot` 画图、`LocalizedTextEdit` 编辑名字。

**初学者提示**：先读 `compileBuffer()` → `updateValidation()` 建立数据流，再看 `apply()`（唯一写文档出口），最后看 UI
搭建。「缓冲区/文档」两层状态是编辑器不写坏数据的关键。

#### `BulletPreviewScene.cpp` — 画布场景（589 行）

**它解决什么问题**：一个场景服务五种文档 + 空状态。引擎 `BulletPreview` 支持的（形状/运动/激光/符卡）直接切模式；进阶子弹因引擎没有入口，由本文件用
`AdvancedBulletSim` + 自绘完成。

**关键内容**：

- `Mode` 枚举 `Empty`/`Shape`/`Motion`/`Laser`/`SpellCard`/`Advanced`；`showShape(id)` 等五个方法设置模式与 id 后
  `loadDocumentIntoPreview()`。
- `loadDocumentIntoPreview()` — 没有内容库就清空；普通模式调
  `preview_->setShape/setMotion/setLaser/setSpellCard(content, id, &error)`；进阶模式清空引擎预览、从内容库取
  `AdvancedBulletSpec`、解析 primary/split 两个 `BulletShape` 指针、`advanced_.setSpec(spec, shapes)`；最后`applyOptions()`
  并 seek 回原 tick。
- `draw()` — 进阶模式走 `drawAdvanced()`；空模式画提示；普通模式给 `PreviewOptions` 后委托引擎。
- `drawAdvanced()` — 渐变背景、可选网格、边框、SOURCE/TARGET 标记、拖尾、每颗子弹（`shapeFor()` 选 primary/split，
  `drawBulletShape()` 支持全部七种形状、贴图缺失退回圆形）、底部图例和参数摘要。
- `timelineLength()` — 激光用 warmup+active+cooldown、符卡用 `durationTicks`、进阶用 `max(lifetime, splitAtTick+120)`
  ，其余固定。
- `statusLine()` — 「模式 · tick N · bullets M」；沙盒开关通过 getter/setter 暴露给模块选项面板。

```cpp
void BulletPreviewScene::drawAdvanced(Renderer2D &renderer, const PreviewServices &services)
{
    renderer.drawGradient(Rect{0.0f, 0.0f, kPlayfieldWidth, kPlayfieldHeight},
                          Color{0.02f, 0.02f, 0.05f, 1.0f}, Color{0.06f, 0.03f, 0.11f, 1.0f});
    if (showGrid_) { /* 每 60 逻辑像素一条网格线 */ }
    renderer.drawRectOutline(Rect{0.0f, 0.0f, kPlayfieldWidth, kPlayfieldHeight}, 2.0f,
                             Color{1.0f, 1.0f, 1.0f, 0.14f});
    renderer.drawRing(source_, 16.0f, 2.0f, Color{0.35f, 0.9f, 1.0f, 0.9f});
    renderer.drawText("SOURCE", Vec2f{source_.x + 20.0f, source_.y - 6.0f}, 1.5f,
                      Color{0.45f, 0.85f, 1.0f, 0.85f});
    // ……目标标记、拖尾、子弹、图例
}
```

**工作流程**：`showXxx(id)` → `loadDocumentIntoPreview()` 装载 → 每帧 `seek/advance/draw`；编辑后 `reload()`。

**它和谁协作**：被 `BulletModule` 创建/刷新；调用引擎 `BulletPreview` 和 `AdvancedBulletSim`；通过 `PreviewServices` 取渲染资源。

**初学者提示**：「一个场景多模式」比写六个子类更省：所有模式共享画布与公共状态，只在 `loadDocumentIntoPreview()` 分叉。

#### `AdvancedBulletSim.cpp` — 进阶子弹模拟（217 + 101 行）

**它解决什么问题**：进阶子弹没有引擎预览入口，但作者必须能看见瞄准、预判、分裂效果。这个类实现 **纯模拟**
（不依赖渲染器），由画布场景负责绘制；而且必须 **确定性**——`seek(tick)` 从 tick 0 重放，任意拖动进度条得到同一结果。

**关键内容**：

- `AdvancedSimBullet{position, previous, angleDegrees, speed, age, split}` — `previous` 用于拖尾，`split` 标记分裂弹（决定用哪个形状）。
- `setSpec`/`clear`/`setSourcePosition`/`setTargetPosition`/`setTargetEnabled`/`setMovingTarget` — 任何改变初始条件的设置都
  `restart()`（瞄准在生成时计算）。
- `targetAt(tick)` — 开「移动目标」后按正弦左右摆动（振幅 220、周期 180 tick），让 `PlayerLead` 的预判可见。
- `nextRandom()` — 线性同余伪随机（固定种子），保证重放一致。
- `aimAngleDegrees()` — 默认朝下 90°；`Random` 取随机角；`Player` 用 `atan2(target-source)`；`PlayerLead` 再按「摆动速度 ×
  提前量」平移瞄准点；然后按 `spread` 把 `count` 颗排成扇形，叠加随机 `aimSpread`。
- `spawnInitial()` — 生成 `count` 颗（夹在 1～1024），位置都在源点。
- `step()` — 每个 tick：先积分已有子弹（`previous=position`、`age++`、速度加 `accel` 并夹 `maxSpeed`、角度加`angularVelocity`
  、位置加 `(cos,sin)×speed`），再检查 `age == splitAtTick` 生成 `splitCount` 颗子子弹（角度按`splitSpread` 铺开、速度为
  `splitSpeed` 或父弹 70%），最后删掉 `age >= lifetime` 的子弹并追加分裂弹。
- `seek()` = `restart()` 后循环 `advance(1)`；`advance(n)` = 循环 `step()` 并递增 tick。

```cpp
switch (aim)
{
    case vstg::data::AimMode::Player:
    case vstg::data::AimMode::PlayerLead:
    {
        vstg::Vec2f aimPoint = targetEnabled_ ? targetAt(0) : target_;
        if (aim == vstg::data::AimMode::PlayerLead && targetEnabled_ && movingTarget_)
        {
            // 用正弦摆动的解析速度预测 leadTicks 之后目标在哪。
            const double angularSpeed = 2.0 * kPi / static_cast<double>(oscillationPeriod_);
            const double velocityX = static_cast<double>(oscillationAmplitude_) * angularSpeed;
            aimPoint.x += static_cast<float>(velocityX * std::max(0, spec_->aimLeadTicks));
        }
        base = std::atan2(static_cast<double>(aimPoint.y - source_.y),
                          static_cast<double>(aimPoint.x - source_.x)) * 180.0 / kPi;
        break;
    }
    // ……
}
```

**工作流程**：`setSpec()` → `restart()` 生成子弹 → 每 tick `step()` 积分、分裂、剔除；`seek()` 从 0 重放。

**它和谁协作**：被 `BulletPreviewScene.cpp` 驱动；使用 `AdvancedBulletSpec`/`BulletShape` 和 `vstg/core/Math.hpp`。

**初学者提示**：这是「固定步长模拟」的好教材：状态越小越好、随机数自带种子、`seek` 用重放而不是魔法跳转。读懂 `step()`
就理解了大多数游戏逻辑循环。

#### `CurvePlot.cpp` — 采样曲线图（222 + 61 行）

**它解决什么问题**：数学编辑器需要把「表达式随 tick 变化」画成折线，让作者一眼看出趋势、量级和零交叉。它刻意很小：不依赖引擎/数学引擎，只接收
`QVector<QPointF>`。

**关键内容**：`setTheme()` 从 `ThemeManager` 取色；`setCurve()`/`setTitle()`/`setEmptyText()`/`setInvalidMessage()`；
`paintEvent()` 先算 y 范围（ **强制包含 0**，有符号函数能看到零基线；范围退化时上下各扩 1），上下留 8% 边距，画 5×5 网格与刻度标签（
`formatValue()` 按量级切换）、坐标映射后的折线、末点圆点与数值、右侧 `t = start .. end`。无效消息用错误色居中。

```cpp
const auto mapY = [&](double value)
{
    return plotArea.bottom() - (value - minimum) / range * plotArea.height();
};
const auto mapX = [&](double tick)
{
    const double span = std::max(1, endTick_ - startTick_);
    return plotArea.left() + (tick - startTick_) / span * plotArea.width();
};
```

**工作流程**：数学编辑器采样 → `setCurve()` → `update()` → `paintEvent()` 重画。

**它和谁协作**：`MathMotionEditor.cpp` 创建并驱动；主题来自 `framework/theme/ThemeManager.hpp`。

**初学者提示**：这是自定义绘制的入门样本：`QPainter` + 坐标映射 + `QPainterPath`。会「把数据范围映射到控件矩形」这一招，就能画任何图表。

#### 其余编辑页与辅助控件

| 文件                                | 行数      | 它做什么                                                                                                                                                                                     |
|-------------------------------------|-----------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `BulletDocumentPanel.hpp` / `.cpp`  | 100 / 296 | 左侧浏览器：类型下拉（五种文档）、该类型文档列表、New/Clone/Delete；只发信号，真正增删由模块做；改名后原地更新标签而不抢焦点                                                                 |
| `ShapeEditor.hpp` / `.cpp`          | 74 / 414  | 形状编辑页：七种 `ShapeKind` 字段；多边形/星形顶点表、`resetToRegularPolygon()` 生成规则多边形、`generateHullFromExpression()` 用表达式按角度采样半径生成 hull（编译失败显示错误、不写文档） |
| `LaserEditor.hpp` / `.cpp`          | 87 / 377  | 激光编辑页：类型、宽度/长度、预热/激活/冷却、旋转与长度速度、判定/擦弹、贴图/颜色/预热透明度、`motionId` 引用；`LaserLifecycleStrip` 按三个 tick 数比例画阶段条                              |
| `AdvancedBulletEditor.hpp` / `.cpp` | 58 / 350  | 进阶子弹编辑页：shape/motion 引用、瞄准（`PlayerLead` 时启用提前量行）、数量/散布/速度/加速度/限速/自旋/寿命/判定、分裂参数                                                                  |
| `SpellCardEditor.hpp` / `.cpp`      | 58 / 448  | 符卡编辑页：名字/持有者五语言、角色与 pattern 引用、持续/HP/奖励/超时、背景贴图与色、立绘表情、七种效果及参数（按类型显示/隐藏行）、开始音效/宣告语音/BGM 风格                               |
| `LocalizedTextEdit.hpp` / `.cpp`    | 63 / 93   | 单行五语言文本编辑器：语言下拉 + 行编辑，切换语言保存/载入；`setText()` 静默、用户编辑才发 `edited()`；`nativeLocaleName()` 显示「简体中文」这类语言名                                       |
| `TexturePicker.hpp` / `.cpp`        | 67 / 174  | 纹理下拉 + 「导入纹理…」按钮：列 `AssetDatabase` 纹理；导入走 `Project::importTexture()` 并刷新资源索引；`importTexturesDialog()` 是共享导入例程                                             |

这些编辑页形状统一：构造接收 `BulletEditorHost&` 与 `DocumentAccessor`，建 `PropertyGrid` 并 `rebuild()` 生成行；每行回调
**直接改当前文档**并调 `host_->notifyEdited()`。撤销和保存由模块与 `DocumentManager` 负责。

**小结 / Recap**

- 子弹设计器管理五种文档：形状（外观）、运动（运动函数）、激光（生命周期攻击）、进阶子弹（瞄准分裂）、符卡（Boss 必杀演出）。
- 运动用六个表达式槽描述，可写普通表达式或 LaTeX，由 `framework/mathexpr` 统一解析并降级。
- `BulletModule` 用「浏览器 + `QStackedWidget` 编辑页 + 画布沙盒」组织五种文档；`DocumentManager` 管多文档脏状态。
- `MathMotionEditor` 是核心创作界面：缓冲区/文档两层状态、实时校验、采样曲线、C++ 输出、Apply 前整体校验。

### 6.22 `modules/screens`：界面（Screen）编辑器

本章导读：这一节负责游戏里除了「关卡玩法」之外所有看得见的界面：启动画面、标题、主菜单、HUD、暂停、游戏结束。它的特点是
**大量可拖拽的矩形控件 + 流程字段**，因此你会看到前面没出现的两种东西：画布上的直接拖动（带吸附）和「一个模块管理多份文档」的脏集合。

#### 领域概念：屏幕与 UI 元素

玩家看到的每个「整屏界面」在数据里是一个 `ScreenSpec`，用 `ScreenKind` 区分用途：

| `ScreenKind`  | 含义     | `ScreenKind` | 含义         |
|---------------|----------|--------------|--------------|
| `Splash`      | 启动画面 | `Hud`        | 游戏内 HUD   |
| `Title`       | 标题画面 | `Pause`      | 暂停菜单     |
| `MainMenu`    | 主菜单   | `GameOver`   | 游戏结束     |
| `StageSelect` | 选关界面 | `Story`      | 剧情演出背景 |
| `Ending`      | 结局画面 | `Custom`     | 自定义屏幕   |

一个屏幕文档包含：五语言 `title`、`kind`、`background`、`music`、`ambience`、 **UI 元素列表** `elements`，以及流程字段——
`autoAdvanceTicks`（自动前进等待 tick，0 = 等玩家输入）、`nextScreen`（接下来去哪个屏幕）、`skipAction`（跳过时触发哪个动作）、
`fadeInTicks`/`fadeOutTicks`（淡入淡出）、`drawGameWorld`（是否在 UI 背后画游戏场景，HUD 类屏幕用）。

每个控件是 `UiElement`：`id`、`name`（大纲显示名）、`kind`（`Label`/`Button`/`Image`/`Bar`/`Panel`/`Spacer`）、`text`（五语言）、
`texture`、`rect`（位置+宽高）、`rotation`、`color`/`textColor`、`fontId`/`fontSize`、`zOrder`（绘制与点击层级）、`visible`、
`action`（`UiAction`：`None`/`StartGame`/`Continue`/`Resume`/`Restart`/`Quit`/`GotoScreen`/`ShowStory`/`OpenSettings`/
`Back`）、`actionTarget`（屏幕或剧情 id）、`visibleFlag`（剧情旗标）、`value`/`barColor`（`Bar` 的填充比例与颜色）。HUD
也在这里编辑：它同样是「贴在世界之上的 2D 元素」，只多了 `drawGameWorld` 标记。

本目录 10 个文件：

| 文件                              | 行数      | 作用                                                       |
|-----------------------------------|-----------|------------------------------------------------------------|
| `ScreensModule.hpp` / `.cpp`      | 170 / 650 | 主控：停靠面板、脏集合、画布回调、撤销绑定、动作、设置     |
| `ScreensInspector.hpp` / `.cpp`   | 135 / 611 | 按类型分组的屏幕树 + 屏幕属性表单 + 本地化标签列表         |
| `ScreenElementPanel.hpp` / `.cpp` | 124 / 685 | 元素列表、增删改排序、对齐、元素属性表单                   |
| `ScreenPreviewScene.hpp` / `.cpp` | 151 / 356 | 引擎 `ScreenPreview` 适配、点选、拖动吸附、拖动框          |
| `NarrativeWidgets.hpp` / `.cpp`   | 219 / 537 | 叙事模块共享件：五语言编辑器、引用下拉、布局换算、撤销命令 |

#### `ScreensModule.cpp` — 界面编辑器主控（650 + 170 行）

**它解决什么问题**：把「屏幕列表、屏幕属性、UI 元素」三块面板接到画布预览，并管理 **多份屏幕文档的脏状态**——作者常通过
`nextScreen` 在几个屏幕间来回改，所以不能只记当前屏幕。

**关键内容**：

- `initialize()` — 定义动作；给预览场景装语言管理器与三个画布回调；连接语言切换；加载上次打开的屏幕。
- `ensureWidgets()` — 首次真正建面板：`QSplitter`（上 `ScreenListPanel`、下 `ScreenPropertiesPanel`）+ `ScreenElementPanel`
  ；一个 180ms 定时器合并列表标签刷新。
- `wireWidgets()` — 列表选中 → `openScreen()`；增删 → 重开当前屏幕；属性/元素 `edited` → `markDirty(false)`；`kindChanged`/
  `structureChanged` → `markDirty(true)`（结构变化 `refreshProject()`）；元素选中 → 同步预览高亮。
- `openScreen(id)` — 设当前 id、算画布逻辑尺寸、把 `Project + id` 与当前布局交给预览、通知两个面板、登记 `DocumentManager`、
  `canvas->refreshProject()`。
- `preferredScreenId()` — 优先清单配置的 `splashScreen`，其次 `titleScreen`，最后 id 字典序最小的屏幕，保证打开项目就有内容可看。
- `markDirty(structural)` — 当前 id 加入 `dirtyIds_`、`documents->markDirty(...)`；结构性变化刷新画布；触发列表标签延迟刷新。
- `saveCurrentDocument()` — **遍历 `dirtyIds_` 逐个保存**（外加当前屏幕兜底），成功后移除并清 DocumentManager 脏标记。
- 画布回调 `onCanvasElementPicked/DoubleClicked/DragCommitted` — 选中并同步面板/预览；双击把焦点交给元素面板；拖动提交时对比前后
  `rect`，变化才压一条「Move UI element」快照。
- `bindUndoActions()` — 激活时把 shell 的 `edit.undo`/`edit.redo` 接到模块 `QUndoStack`； **焦点在文本输入框时跳过**（
  `isTextEditingFocus()`），不抢文本框的 Ctrl+Z（下方代码）。
- `applyScreenSnapshot()`/`pushScreenSnapshot()` — 快照撤销实现：`apply` 把整份 `ScreenSpec` 写回内容库、标脏、刷新预览/面板；
  `push` 用 `NarrativeWidgets.hpp` 的闭包版 `SnapshotCommand`。
- 上次打开的屏幕用 `EditorSettings` 的 `lastScreen` 记住。

```cpp
connect(undo, &QAction::triggered, this, [this]()
{
    if (undoStack_ == nullptr || isTextEditingFocus()) { return; }
    undoStack_->undo();
});
```

**工作流程**：项目打开 → 打开首选屏幕 → 面板编辑 `markDirty()` → 保存遍历 `dirtyIds_`；画布回调提交撤销。

**它和谁协作**：创建屏幕列表、屏幕属性、元素面板和预览场景；通过 `NarrativeWidgets` 复用共享件，并使用项目、资源、画布、文档与设置服务。

**初学者提示**：`dirtyIds_` 是关键：屏幕之间互相跳转，保存入口必须遍历集合而不是只存当前文档。另外注意撤销绑定会避开文本输入焦点——这是编辑器与输入框争夺
Ctrl+Z 的经典处理。

#### `ScreenElementPanel.cpp` — UI 元素编辑器（685 + 124 行）

**它解决什么问题**：一屏可能有几十个控件，需要「列表 + 属性」面板：上面按绘制顺序列出元素，下面编辑选中元素的每个字段，并支持增、复制、删除、上移、下移、水平/垂直居中。

**关键内容**：

- 构造：标题 + `QListWidget` + 操作按钮 + `PropertyGrid`；列表选中变化时更新 `selected_`、重建属性并发
  `elementSelected(index)`。
- `setScreen(id)` — 换屏幕清空选择并 `refresh()`，随后自动选中第一个元素（打开即高亮）。
- `selectElement(index)` — 夹紧范围、用 `updating_` 防信号回环、重建网格、更新按钮可用性。
- `mutateElement()` — 唯一写元素入口：改当前元素 → 更新列表行文本 → 发 `edited()`（不重建，保持焦点）。
- `finishStructuralChange()` — 增/删/排序后重建并 **发 `structureChanged()`**（模块据此刷新画布）。
- `addElement()` — 新元素默认 `Button`、id/名字来自 `uniqueElementId()`（`element_01` 起）、尺寸 200×48、放屏幕中心、
  `zOrder = 最大层 + 10`。
- `duplicateSelected()`/`deleteSelected()`/`moveSelectedUp()`/`moveSelectedDown()` — 复制换 id、偏移 (16,16)、层级
  +1；删除夹选择；上下移 **同时交换 `zOrder`**，保证「列表顺序 = 绘制顺序」。
- `rebuildGrid()` — 三段： **Element**（id 只读、名字、类型、五语言文本、贴图可编辑引用下拉、位置/尺寸 `Vector2Edit`、旋转、
  `zOrder`、可见）、 **Style**（染色、文字色、字体引用、字号）、 **Behaviour**（`action` 下拉；`GotoScreen` 显示屏幕引用、
  `ShowStory` 显示剧情引用、否则自由文本；`visibleFlag`；最后 `Bar` 专属的填充值/颜色，非 `Bar` 置灰）。

```cpp
void ScreenElementPanel::addElement()
{
    vstg::data::ScreenSpec *doc = screen();
    if (doc == nullptr) { return; }
    vstg::data::UiElement element;
    element.id = uniqueElementId().toStdString();
    element.kind = vstg::data::UiElementKind::Button;
    element.name = element.id;
    element.rect = vstg::data::Rect{
        static_cast<float>(logical_.width()) * 0.5f - 100.0f,
        static_cast<float>(logical_.height()) * 0.5f - 24.0f, 200.0f, 48.0f
    };
    element.zOrder = maxZ + 10;
    doc->elements.push_back(element);
    selected_ = static_cast<int>(doc->elements.size()) - 1;
    finishStructuralChange();
    emit elementSelected(selected_);
}
```

**工作流程**：`setScreen()`/`refresh()` 重建列表与表单 → 字段编辑发 `edited()`，结构操作发 `structureChanged()`。

**它和谁协作**：被 `ScreensModule` 创建；使用 `PropertyGrid` 和 `NarrativeWidgets`；直接改内存文档，撤销由模块在画布拖动/结构命令层处理。

**初学者提示**：列表顺序与 `zOrder` 是两个概念：列表是编辑顺序，`zOrder` 才是绘制顺序，上下移同时交换两者让它们保持一致。

#### `ScreenPreviewScene.cpp` — 画布上的界面预览（356 + 151 行）

**它解决什么问题**：把引擎 `ScreenPreview`（背景、音乐驱动的动画时间、UI 元素）接到唯一画布，并实现「在画面上直接点选控件、拖动摆放」。

**关键内容**：

- `setSource(project, screenId)` — 记录项目与屏幕；换屏幕清空选中/拖动状态并 `rebuildPreview()`。
- `setSelectedElement()`/`setLogicalSize()`/`setLayout()`/`setContentLocale()`/`setLanguageManager()` —
  同步选中高亮、逻辑分辨率、游戏布局、内容语言、i18n。
- `rebuildPreview()` — 有项目和屏幕时 `preview_.setScreen(*content, id, &error)`，失败记 `error_`。
- `draw()` — 每帧先检查 `services.content` 是否换项目（换了就重建），再 `preview_.draw(...)`，最后画拖拽框；无效时画居中错误文字。
- `onPointerPress()` — `preview_.pickElementAt(logical)` 命中最高层元素：选中、回调模块、记 `dragOriginRect_`、进入拖动。
- `onPointerMove()` → `applyLiveDrag()` — 按位移算新位置：`snapCoordinate(x, coarse)`，按 `Shift` 时 10 像素粗吸附，否则 1
  像素； **直接改内存文档的 `rect`**，引擎预览当帧就能看到元素跟着走（下方代码）。
- `onPointerRelease()` — 拖动过就回调 `elementDragCommitted_(index, originRect)`，由模块对比前后位置压一条撤销；只是点选则不提交。
- `drawDragChrome()` — 拖动时画青色外框和「x N y N」坐标提示；`statusLine()`/`pointerHint()` 显示屏幕信息与操作提示。

```cpp
void ScreenPreviewScene::applyLiveDrag(const PreviewPointerEvent &event)
{
    vstg::data::ScreenSpec *screen = currentScreen();
    if (screen == nullptr || dragIndex_ < 0 || dragIndex_ >= static_cast<int>(screen->elements.size()))
    { return; }
    vstg::data::UiElement *element = &screen->elements[static_cast<std::size_t>(dragIndex_)];
    const bool coarse = event.modifiers.testFlag(Qt::ShiftModifier);
    const float targetX = snapCoordinate(dragOriginRect_.x + event.logical.x - pressLogical_.x, coarse);
    const float targetY = snapCoordinate(dragOriginRect_.y + event.logical.y - pressLogical_.y, coarse);
    if (std::fabs(targetX - element->rect.x) < 0.01f &&
        std::fabs(targetY - element->rect.y) < 0.01f) { return; }
    // 直接改内存文档 → 引擎预览下一帧就显示新位置；撤销由模块在松手时补。
    element->rect.x = targetX;
    element->rect.y = targetY;
    dragMoved_ = true;
}
```

**工作流程**：`setSource()`/`rebuildPreview()` 装载 → 每帧绘制 → press/move/release 手势 → 回调模块提交撤销。

**它和谁协作**：被 `ScreensModule` 创建，调用引擎 `ScreenPreview`，使用 `NarrativeWidgets` 的 `snapCoordinate`，拖动结果回调给模块。

**初学者提示**：与 Stage 的画布拖动对比：Stage 拖「时间」（tick），这里拖「空间」（rect），套路完全相同——press 记录起点、move
实时改内存、release 提交一条撤销；`Shift` 粗吸附是常见小交互。

#### `NarrativeWidgets.cpp` — 叙事模块共享件（537 + 219 行）

**它解决什么问题**：Screens、Story、Character 三个模块都要编辑五语言文本、引用内容、按 `GameConfig` 换算画布尺寸。共享件放在
Screens 目录、由另外两个模块 include；头文件只依赖冻结的框架与引擎头。

**关键内容**：

- 常量与转换：`contentLocales()`/`contentLocaleCodes()`（en、zh-CN、zh-TW、ja、ko）、`localizedText()`（当前语言 → en → 第一条回退）、
  `toQColor()`/`fromQColor()`、`humanizeId()`、`localeDisplayName()`（“简体中文”）、`localeShortName()`（EN/简/繁/日/한）。
- `LocalizedTextEditor` — 三模式五语言编辑器：`Compact`（短标签页单行）、`SingleLine`（原生语言名页单行）、`MultiLine`
  （多行文本框，写剧情用）；`setValue()` 静默、用户编辑才 `edited()`；读取时丢空条目但保留作者额外写的语言。
- 引用下拉：`RefEntry{id,label}`、`makeReferenceCombo()`（首项「 (none)」，item data = id）、`referenceComboId()`、
  `makeTextureCombo()`/`textureComboValue()`（可手输路径）。
- 内容条目列表：`backgroundEntries()`、`audioEntries()`（按类别过滤）、`fontEntries()`、`textureEntries()`、`screenEntries()`、
  `storyEntries()`、`characterEntries()`，统一按 id 排序、显示本地化名。
- 布局换算：`playfieldSize()`、`activeGameConfig()`、`canvasSize()`（布局外框）、`activeScreenLayout()`、
  `playfieldCanvasSize()`——模块据此设置画布逻辑分辨率。
- 交互小件：`snapCoordinate()`（1/10 像素吸附）、`raiseDockFor()`（找到控件所在 `QDockWidget` 并抬起聚焦）、
  `isTextEditingFocus()`（焦点是否在文本/数值输入框）。
- `SnapshotCommand` — 前后闭包版撤销命令（与 Stage/Danmaku 的模板版不同，不持有整份文档，只持有两个 `std::function<void()>`
  ）；画布拖动用它把整个手势合成一条撤销。

```cpp
QComboBox *makeReferenceCombo(QWidget *parent, const QList<RefEntry> &entries,
                              const QString &current, const QString &emptyLabel)
{
    QComboBox *combo = new QComboBox(parent);
    // 首项：id 为空 = 不引用。item data 存 id，界面永远不解析显示文本。
    combo->addItem(emptyLabel, QString());
    for (const RefEntry &entry: entries) { combo->addItem(entry.label, entry.id); }
    if (!current.isEmpty() && !seen.contains(current))
    {
        combo->addItem(current, current);   // 保留未知 id
    }
    // ……设置当前项
    return combo;
}
```

**工作流程**：没有运行时流程；面板构建时取引用条目与布局尺寸，拖动时用 `snapCoordinate()` 与 `SnapshotCommand`。

**它和谁协作**：`ScreensModule`、`ScreenElementPanel`、`ScreenPreviewScene`、`ScreensInspector` 使用；Story 与 Character 模块也
include 它，三者共享同一套五语言编辑流程。

**初学者提示**：这是「共享库放在第一个使用者的目录里」的实际例子。头文件注释特意写明只依赖冻结头，这样引用不会形成模块间循环依赖。

#### `ScreensInspector.cpp` — 屏幕列表与属性（611 + 135 行）

检查器区域分上下两块。 **上面是 `ScreenListPanel`**：`QTreeWidget` 按 `ScreenKind` 分组（组节点显示「类型 (数量)
」），组内是该类型的所有屏幕（「id — 标题」，item data 存 id）；`createScreen()` 用类型下拉 + `AssetDatabase::suggestNewId()`
新建并写默认英文标题；`cloneCurrentScreen()` 复制整份文档并加 " Copy"；`deleteCurrentScreen()`
先查引用再确认、删除后自动选下一个屏幕；右键菜单可克隆/删除。 **下面是 `ScreenPropertiesPanel`**：一个 `PropertyGrid`
表单，编辑五语言标题（`SingleLine` 模式）、`kind`（变化时发 `kindChanged` 让树重建分组）、背景引用、音乐引用（`Music` 类别）、环境音引用（
`Ambience` 类别）、`autoAdvanceTicks`、`nextScreen` 引用、`skipAction`、淡入/淡出、`drawGameWorld`，最后显示被谁引用。文件里还有共享标签函数
`screenKindLabels()`/`uiElementKindLabels()`/`uiActionLabels()` 与 `screenKindEnglishName()`。

**工作流程**：模块把项目与当前屏幕交给面板 → 重建 → 用户操作 → 面板发 `screenActivated`/`edited`/`kindChanged` 等信号 →
模块决定打开哪屏、是否标脏与重建画布。

**初学者提示**：`kindChanged` 与 `edited` 分开有意义：改标题只需预览与脏标记，改类型会让「按类型分组的树」失效、必须整体重建。信号分得越细，避免的无效重建越多。

**小结 / Recap**

- 一个 `ScreenSpec` 就是一整屏游戏界面：类型 + 背景/音乐/环境音 + UI 元素列表 + 流程字段（自动前进、下一屏、跳过、淡入淡出、是否画游戏世界）。
- `UiElement` 用 `rect`、`zOrder`、`kind`、`action` 等字段描述控件；HUD 与标题界面共用同一套模型。
- `ScreensModule` 用「列表+属性」检查器 + 附加元素面板 + 引擎预览编排整屏编辑；多屏幕脏状态用 `dirtyIds_` 收集、保存时逐个写回；
  `NarrativeWidgets` 是 Screens/Story/Character 共用的五语言编辑器与引用下拉库。

### 6.23 `modules/story`：视觉小说（visual novel）的剧情与结局编辑器

本章导读：这一节讲 Designer 里负责「写剧情」的模块。你会先看到剧情文档由哪些数据组成，再看五个部件如何分工——导航面板、节点检查器、流程视图、结局编辑器和画布预览——最后明白一次点击是从哪个信号走到哪个文件的。

剧情模块编辑的是 `vstg::data::Story` 文档。一部剧情由三种东西组成：**场景（StoryScene） **是演出单位；场景里的**
节点（StoryNode）**按顺序执行，是「一句台词」「一个选择」「一次跳转」这类最小步骤； **结局（EndingSpec）**
是整部剧情可以到达的终点。每个用户可见的字符串都保存为五语言（en、zh-CN、zh-TW、ja、ko）的 `LocalizedText`
，所以编辑器里到处是「按语言分栏」的文本编辑器。

九个节点种类（`StoryNodeKind`）决定了节点里哪些字段有意义：

| 节点种类                           | 作用                     | 会用到的字段                                            |
|------------------------------------|--------------------------|---------------------------------------------------------|
| `Line`                             | 一句对话                 | 说话人、表情、左右侧、文本、字体、语音、自动推进        |
| `Choice`                           | 让玩家选择               | 文本（问题）+ `choices` 列表，每个选项有目标场景和 flag |
| `Jump`                             | 无条件跳到另一场         | `targetScene`                                           |
| `End`                              | 本场结束（回到上层流程） | —                                                       |
| `Ending`                           | 触发结局                 | `endingId`，即 `Story::endings` 里的 id                 |
| `MusicChange` / `BackgroundChange` | 中途换音乐 / 背景        | `musicId` / `backgroundId`                              |
| `Effect`                           | 播放演出效果             | `effectId`                                              |
| `Wait`                             | 停顿若干 tick            | `waitTicks`                                             |

| 文件                                             | 行数 | 作用                                                                 |
|--------------------------------------------------|------|----------------------------------------------------------------------|
| `designer/modules/story/StoryModule.hpp`         | 172  | 模块类声明：`EditorModule` 的 story 实现，工厂 `createStoryModule()` |
| `designer/modules/story/StoryModule.cpp`         | 630  | 模块生命周期、动作注册、文档打开/保存、部件接线、预览同步            |
| `designer/modules/story/StoryStructurePanel.hpp` | 127  | 场景 / 节点导航面板声明，以及节点种类标签辅助函数                    |
| `designer/modules/story/StoryStructurePanel.cpp` | 601  | 剧情下拉框、场景列表、节点列表，增删改与重排                         |
| `designer/modules/story/StoryFlowWidget.hpp`     | 56   | 剧情流程视图声明                                                     |
| `designer/modules/story/StoryFlowWidget.cpp`     | 162  | 每个场景一行，汇总节点数、跳转目标与结局                             |
| `designer/modules/story/StoryNodeInspector.hpp`  | 102  | 节点检查器声明                                                       |
| `designer/modules/story/StoryNodeInspector.cpp`  | 588  | 场景属性、节点属性、台词五语编辑、选项编辑                           |
| `designer/modules/story/StoryPreviewScene.hpp`   | 124  | 画布预览场景声明                                                     |
| `designer/modules/story/StoryPreviewScene.cpp`   | 252  | 包装引擎 `vstg::preview::StoryPreview` 的适配层                      |
| `designer/modules/story/StoryEndingsEditor.hpp`  | 90   | 结局编辑器声明                                                       |
| `designer/modules/story/StoryEndingsEditor.cpp`  | 422  | 结局列表与结局属性（标题、条件、场景、结局画面、音乐等）             |

#### `designer/modules/story/StoryModule.cpp` — 模块的总调度（630 行）

**它解决什么问题**：一个功能模块要同时应付很多外部对象——主窗口、项目、文档管理器、快捷键、画布、设置。如果每个部件都各自去找项目、各自刷新预览，状态很快就会不一致。
`StoryModule` 的职责就是当唯一的「总调度」：它持有当前剧情 id、场景 id、节点下标和脏文档集合，把部件之间用信号槽连起来，并决定什么时候刷新画布。

**关键内容**：

- `id()/titleKey()/iconText()/order()` — 身份：id 为 `story`，工具栏短标签 `TXT`，顺序号 40（决定模块切换器里的位置）。
- `documentTypes()` — 只认领 `DocumentType::Story` 一种文档，所以项目树里双击剧情文件会路由到这里。
- `defineActions()` — 用 `ShortcutManager::defineAction()` 注册六个命令：`story.addScene`、`story.addLine`、
  `story.addChoice`、`story.deleteNode`、`story.playStory`、`story.addEnding`，再 `ensureAction()` 取回 `QAction` 并连接处理函数。
- `ensureWidgets()` / `wireWidgets()` — 第一次需要时创建四个部件（导航、节点检查器、结局编辑器、流程视图），把它们放进一个
  `QTabWidget` 作为模块面板，然后接线。
- `openStory(id)` — 切换当前剧情：让四个部件都 `setStory()`，决定初始场景和节点，调用 `syncPreviewToNode()`，登记打开的文档并刷新画布。
- `syncPreviewToNode()` — 预览的「路由」：若当前节点是 `Ending` 种类且填了 `endingId`，预览进入结局卡模式；否则进入场景模式并定位到该节点。
- `markDirty(structural)` — 统一脏标记：记录到 `dirtyIds_`、通知 `DocumentManager`、结构性修改还要
  `context().canvas->refreshProject()`（重新加载纹理和预览）。
- `saveCurrentDocument()` — 可能同时有多个剧情文档是脏的，这里遍历 `dirtyIds_` 逐个保存并清除脏标记。

**工作流程**：

1. 应用启动 → `initialize(context)`：保存项目指针、给预览安装「画布点选节点」的回调、注册动作、读取上次打开的剧情（
   `loadSettings()`）。
2. 打开项目 → `refreshProjectState()`：若上次的剧情还在就继续打开，否则用清单（game.json）里的 `story` 入口，再否则取 id
   最小的剧情。
3. 用户点项目树或别的模块请求打开 → `openDocument(type, id)` → `openStory(id)`。
4. 用户编辑 → 部件发 `edited` / `structureChanged` → `markDirty()`（结构变化还会刷新流程视图与预览）。
5. 保存 → `saveCurrentDocument()` 把所有脏剧情写回 JSON。

下面是预览路由的核心分支——注意结局节点会直接切换成结局卡模式：

```cpp
if (node != nullptr && node->kind == vstg::data::StoryNodeKind::Ending &&
    !node->endingId.empty())
{
    preview_->setEnding(project_, storyId_, QString::fromStdString(node->endingId));
    return;
}
preview_->setSource(project_, storyId_, sceneId_);
preview_->setNodeIndex(nodeIndex_);
```

「从开头播放」不是自己造一个播放器，而是回到第一个节点、取消画布暂停并重启画布时钟：

```cpp
if (structurePanel_ != nullptr) { structurePanel_->selectNode(0); }
activateNode(0);
if (preview_ != nullptr) { preview_->seek(0); }
if (context().canvas != nullptr)
{
    context().canvas->setPaused(false);
    context().canvas->restart();
}
```

**它和谁协作**：向上由 `framework/module/EditorModule.hpp` 定义的接口约束，由 `ModuleRegistry` 创建和激活；向下驱动四个
story 部件；通过 `Project` / `ContentDatabase` 读写文档，通过 `DocumentManager` 维护「已打开 / 脏」状态，通过 `CanvasManager`
刷新画布与预览，通过 `ShortcutManager` 注册命令。

**初学者提示**：这个文件是「Qt 信号槽 + 模块化」的典型样板。建议按
`initialize → ensureWidgets → wireWidgets → openStory → markDirty → saveCurrentDocument` 的顺序读；读懂之后，其余模块的结构会非常眼熟。

#### `designer/modules/story/StoryStructurePanel.cpp` — 场景与节点的导航树（601 行）

**它解决什么问题**：一部剧情可能有多个场景、每个场景几十个节点，创作者需要一个「目录树」来快速跳转和调整顺序。这个面板就是左侧的目录：顶部选剧情，中间选场景，下面选节点。

**关键内容**：

- `storyNodeKindLabels(LanguageManager&)` — 返回九个种类当前语言的标签，检查器和导航共用。
- `storyNodeKindEnglishName(StoryNodeKind)` — 返回稳定的英文种类名，不随界面语言变化（当前未被其它文件调用，是为稳定显示预留的工具）。
- `setStory()/refresh()/retranslate()` — 重建下拉框与两个列表。
- `rebuildSceneList()` / `rebuildNodeList()` — 节点行格式为 `[种类] 说话人: 首句…`，跳转行显示 `→ 目标`，选择行显示选项数量。
- `addScene()/duplicateScene()/removeScene()` — 场景级操作；新 id 从 `scene_01` 开始递增到不重复为止。
- `addNode(kind)/addLine()/addChoice()/deleteNode()/moveNodeUp()/moveNodeDown()` — 节点级操作，插入位置在当前节点之后。
- 四个信号：`storyActivated`、`sceneSelected`、`nodeSelected`、`structureChanged`——面板只报告，不负责脏标记和预览刷新。

`addNode()` 会给不同种类填入合理的默认值，让创作者「先有东西可改」：

```cpp
case vstg::data::StoryNodeKind::Line:
    node.text.set("en", std::string("New line"));
    if (project_ != nullptr && !project_->content().characterIds().empty())
    {
        node.speakerId = project_->content().characterIds().front();
    }
    break;
case vstg::data::StoryNodeKind::Choice:
{
    node.text.set("en", std::string("What will you do?"));
    ...
}
```

**工作流程**：`setStory()` 重建场景列表 → 选中场景 → `selectScene()` 重建节点列表并自动选第一个节点 → 用户点某行 → 发
`nodeSelected(index)` → 模块切换检查器与预览。任何增删改都会先改内存里的文档、再 `rebuildNodeList()`、最后发
`structureChanged()`。

**它和谁协作**：被 `StoryModule` 在检查器（inspector 停靠区）里创建；`StoryFlowWidget` 的点击会反过来调用它的`selectScene()`
保持两处选中一致；节点检查器也使用它导出的 `storyNodeKindLabels()`。

**初学者提示**：注意 `updating_` 标志：在程序自己重建列表时会屏蔽选择信号，避免「重建 → 触发选中 → 又重建」的递归。这是 Qt
列表控件里非常常见的防抖手法。

#### `designer/modules/story/StoryFlowWidget.cpp` — 一张图看懂分支（162 行）

**它解决什么问题**：剧情是一张图，但编辑时往往只看到一条线。这个控件把每个场景压成一行摘要，创作者不必打开每个节点就能看出「哪一场跳到哪一场、哪一场通向结局」。

**关键内容**：

- `refresh()` — 遍历每个场景，统计节点总数、`Line` 节点数、所有 `targetScene`（包括选择项里的目标）与 `endingId`，拼成一行标签。
- `selectScene(id)` — 按 id 高亮对应行，供模块从外部同步选中状态。
- 信号 `sceneActivated(id)` — 点击行时发出，模块收到后 `activateScene(id)` 并让导航面板同步选中。

```cpp
QString label = QStringLiteral("%1  ·  %2 nodes (%3 lines)")
        .arg(name.isEmpty() ? id : name)
        .arg(static_cast<int>(scene.nodes.size()))
        .arg(lineCount);
if (!targetList.isEmpty()) { label += QStringLiteral("  ·  → ") + targetList.join(QStringLiteral(", ")); }
```

**工作流程**：模块在 `structureChanged` 时调用 `refresh()`；点击行时发 `sceneActivated`，由 `StoryModule` 完成真正的场景切换。

**它和谁协作**：被 `StoryModule` 放到画布下方的 timeline 停靠区；只读取 `ContentDatabase` 里的剧情文档，不写任何数据。

**初学者提示**：`findChild<QLabel*>("storyFlowHint")` 这种按 `objectName` 找控件的方式适合「一个控件里再嵌一个小提示」，但它依赖名字字符串，改动时要同步。

#### `designer/modules/story/StoryNodeInspector.cpp` — 台词与选项的写作台（588 行）

**它解决什么问题**：剧情里最常改的是文本。创作者需要在一个面板里同时看到场景属性、当前节点的所有字段、五语言台词和选项列表，并且改一下就立刻反映到画布。

**关键内容**：

- `rebuild()` — 顶部是「场景」区（id、本地化名称、背景、音乐），下面是「节点」区；没有场景或节点时显示引导文案而不是空白。
- `addNodeRows(PropertyGrid&, StoryNode&)` — 按种类生成行：种类下拉框、说话人、表情、左右侧、字体、自动推进
  tick、语音，以及跳转/换音乐/换背景/效果/等待/结局等专属字段。
- `mutateNode()` / `mutateScene()` — 所有编辑都通过这两个函数：先取指针、再修改、再发 `edited`（值变化）或 `structureChanged`
  （种类/选项列表变化）。
- `buildChoiceEditor()` — 每个选项一行：五语言文本、目标场景、设置 flag、需要 flag。
- `focusTextEditor()` / `focusChoice(i)` — 画布点选节点或选项后，把焦点送到对应编辑框。

说话人和表情是联动的：选定说话人后，表情下拉框才启用，候选值来自该角色的 `portraits`：

```cpp
QComboBox *expression = makeReferenceCombo(&grid, expressionEntries(speaker, locale),
                                           QString::fromStdString(nodeRef.expression),
                                           i18n.translate("story.node.expression.none", "(default)"));
expression->setEnabled(speaker != nullptr && !speaker->portraits.empty());
```

**工作流程**：模块 `activateNode()` → `setNode(index)` → `rebuild()` 生成控件 → 用户编辑 → `mutateNode()` 改文档并发
`edited` → 模块 `markDirty(false)` 并把新状态同步给预览。

**它和谁协作**：依赖 `modules/screens/NarrativeWidgets.hpp` 提供的共享部件（`LocalizedTextEditor`、`makeReferenceCombo`、
`referenceComboId` 等，第 6.22 节已介绍）；从 `Character`、`Background`、`Audio`、`Font` 文档里列出可引用项；把结果交给
`StoryModule` 统一处理。

**初学者提示**：注意 `rebuilding_` 保护标志和 `QPointer`：前者防止重建过程中回调再次触发重建，后者防止控件被销毁后仍被访问。这两者在「表单式」面板里几乎是标配。

#### `designer/modules/story/StoryPreviewScene.cpp` — 画布上的剧情演出（252 行）

**它解决什么问题**：Designer 只有一个 Vulkan 画布，模块不能自己开窗口。剧情预览需要「背景 + 立绘 + 对话框 + 打字机效果 +
选项 + 结局卡」，这些渲染逻辑在引擎里已经实现，Designer 只需要把当前文档喂给它、并把画布上的点击翻译成节点/选项选择。

**关键内容**：

- 两种模式：`setSource(project, storyId, sceneId)` 进入场景模式；`setEnding(project, storyId, endingId)` 进入结局卡模式。
- `setNodeIndex()` — 让引擎预览定位到指定节点；`seek(tick)` / `advance(tick)` 驱动画布的固定时钟。
- `draw()` — 若预览无效就画一行错误提示；否则调用 `preview_.draw(renderer, assets, fonts, options_)`。
- `onPointerPress()` — 用引擎的 `pickNodeAt(logical)` 命中节点，再选中它，并把 `choiceAt()` 算出的选项下标一起回调给模块。
- `choiceAt()` — 因为引擎只暴露「点到了哪个节点」，这个函数按引擎同样的对话框几何（44 px 行高、8 px 间隔、行宽为对话框宽度的
  72% 且不超过 620 px）重算选项矩形。
- `rebuildPreview()` — 先取 `ContentDatabase`，再调 `preview_.setStory()` 或 `setEnding()`，失败时保留错误字符串显示在画布中央。

```cpp
void StoryPreviewScene::seek(int tick)
{
    tick_ = std::max(0, tick);
    if (preview_.valid()) { preview_.seek(tick_); }
}

void StoryPreviewScene::advance(int tick)
{
    (void) tick;
    if (preview_.valid())
    {
        preview_.advance(1);
        tick_ += 1;
    }
}
```

**工作流程**：模块切节点 → `setSource`/`setNodeIndex` → 画布每帧调用 `draw()` → 用户点画布 → `onPointerPress` →
回调模块 → 模块选中节点并让检查器聚焦文本。

**它和谁协作**：上游是 `StoryModule`（装配、回调和逻辑尺寸），下游是引擎的 `vstg::preview::StoryPreview` 与 `PreviewServices`
提供的资产/字体服务；绘制严格发生在画布一帧之内。

**初学者提示**：这是「适配器模式（adapter）」：Designer 的 `PreviewScene` 接口和引擎预览类接口不同，这个类就是两者之间的翻译层。注意它从不自己持有
`ContentDatabase` 指针的长期副本，而是每次重建时重新获取。

#### `designer/modules/story/StoryEndingsEditor.cpp` — 结局也是剧情的一部分（422 行）

**它解决什么问题**：很多视觉小说把「结局」分散在剧情脚本里，容易漏写。这个模块把结局做成剧情文档里的独立列表，统一管理标题、描述、出现条件、播放哪一场、显示哪个结局画面、音乐、背景、图片和排序。

**关键内容**：

- `rebuildList()` — 左侧结局列表，按 `sortOrder` 排序显示标题。
- `rebuildGrid()` — 右侧属性网格：id、五语标题、五语描述、条件表达式、剧情场景、结局画面、音乐、背景、图片纹理、真结局标记、排序值。
- `addEnding()` / `removeEnding()` / `moveEndingUp()/Down()` — 结局的增删与排序；新 id 从 `ending_01` 递增，`sortOrder`
  取当前最大值 +1。
- 信号 `endingSelected(id)` — 模块收到后把画布预览切到结局卡模式。

```cpp
endingSpec.title.set("en", (QStringLiteral("Ending %1").arg(number)).toStdString());
int maxOrder = 0;
for (const vstg::data::EndingSpec &candidate: document->endings)
{
    maxOrder = std::max(maxOrder, candidate.sortOrder);
}
endingSpec.sortOrder = maxOrder + 1;
document->endings.push_back(endingSpec);
```

**它和谁协作**：被 `StoryModule` 放进模块面板的「Endings」页；`Ending` 节点通过 `endingId` 引用它，`StoryPreviewScene` 用
`setEnding()` 预览它。

**初学者提示**：结局的 `condition` 是给运行时解释的字符串（flag 表达式），编辑器只负责输入，不在这里求值——这种「编辑器不重复实现运行时逻辑」的边界很重要。

**小结**：

- 剧情文档 = 场景（顺序节点）+ 结局列表；每个字符串都是五语言 `LocalizedText`。
- 九个节点种类决定字段有效性，`Jump`/`Choice`/`Ending` 是流程发生分叉或结束的地方。
- `StoryModule` 是唯一的总调度：打开、选中、脏标记、保存、预览同步都在这里收口。
- 导航面板、检查器、流程视图都只报告信号；结局编辑器把结局当成剧情数据的一部分。
- 预览层是适配器：Designer 只转发 id，渲染与命中测试由引擎 `StoryPreview` 完成。

### 6.24 `modules/character`：角色、立绘与表情动画

本章导读：角色模块编辑的是「游戏里有谁」。它同时管两类图像：关卡里的小人（sprite /
focusSprite）和剧情对话框旁的立绘（portrait）。你会看到它如何把一个角色的所有数据、立绘表情、帧动画和画布拖拽串起来。

**领域概念**：`vstg::data::Character` 里，`role` 决定角色定位（`Player`、`Boss`、`Midboss`、`Enemy`、`Narrator`、`Extra`）；
`sprite` / `focusSprite` 是关卡内用的贴图（普通/低速状态）；`speed`、`focusSpeed`、`hitbox`、`lives`、`bombs` 是玩家角色的手感参数；
`nameColor` 是 HUD 名字颜色；`defaultFont` 指定该角色台词使用的字体。立绘保存在 `portraits` 数组里，每个
`PortraitExpression` 有 id、五语标签、一张基础贴图、可选的帧动画（`frames`：贴图 + 持续 tick 数）、是否循环、缩放、偏移和锚点（
`anchorX/anchorY`，0~1 表示图片内相对位置）。

| 文件                                                   | 行数 | 作用                                                        |
|--------------------------------------------------------|------|-------------------------------------------------------------|
| `designer/modules/character/CharacterModule.hpp`       | 174  | 模块类声明，含私有 undo 栈与画布回调                        |
| `designer/modules/character/CharacterModule.cpp`       | 646  | 生命周期、文档打开、贴图导入、快照撤销、预览同步            |
| `designer/modules/character/CharacterInspector.hpp`    | 61   | 角色文档检查器声明                                          |
| `designer/modules/character/CharacterInspector.cpp`    | 271  | 角色下拉框 + 属性网格（名称、定位、贴图、手感、字体、颜色） |
| `designer/modules/character/PortraitEditor.hpp`        | 134  | 立绘编辑面板声明                                            |
| `designer/modules/character/PortraitEditor.cpp`        | 703  | 立绘列表、表情属性、帧动画编辑器、预览背景选择              |
| `designer/modules/character/CharacterPreviewScene.hpp` | 151  | 画布立绘预览声明                                            |
| `designer/modules/character/CharacterPreviewScene.cpp` | 532  | 自己用 `Renderer2D` 画背景、立绘、引导线与名字标题          |

#### `designer/modules/character/CharacterModule.cpp` — 模块外壳与撤销（646 行）

**它解决什么问题**：角色模块除了常规的「打开文档、保存、刷新预览」，还多两件难事：把画布上的拖拽变成一次可撤销的编辑；以及在没有项目背景时给立绘挑一个合适的预览背景。

**关键内容**：

- `ensureWidgets()` / `wireWidgets()` — 创建 `CharacterInspector` 与 `PortraitEditor`，把 `edited`、`structureChanged`、
  `portraitSelected`、`previewBackdropChanged`、`importTextureRequested` 全部接到模块上。
- `openCharacter(id)` — 记住「是不是同一个角色」：同一角色保留当前表情下标，切换角色则回到 0；然后刷新检查器、立绘面板、预览并登记文档。
- `resolveBackdrop()` — 预览背景优先级：上次选的背景 → 项目剧情第一场的背景 → id 最小的背景。
- `importPortraitTexture()` — 用 `QFileDialog` 选图片，交给 `Project::importTexture()` 拷进内容目录，再把导入后的相对路径写进当前表情。
- `onCanvasExpressionPicked()/DoubleClicked()` — 画布点选立绘 → 选中对应表情；双击额外把焦点送到立绘面板。
- `onCanvasOffsetCommitted()` — 画布拖拽结束后，用「拖拽前的 offset」和「当前 offset」构造两份快照，压入撤销栈。
- `pushCharacterSnapshot()` / `applyCharacterSnapshot()` — 快照式撤销命令：记录 `Character` 值的前后状态，undo/redo 时整体写回。

```cpp
vstg::data::Character after = *doc;
vstg::data::Character before = after;
before.portraits[static_cast<std::size_t>(index)].offset = beforeOffset;
...
pushCharacterSnapshot(undoText, before, after);
```

**工作流程**：打开项目 → `refreshProjectState()` 选默认角色 → `openCharacter()` → 用户改属性（值编辑走 `edited`，增删走
`structureChanged`）→ `markDirty()` → 保存时写 JSON。激活模块时 `bindUndoActions()` 把 `edit.undo` / `edit.redo` 接到自己的
`QUndoStack`，离开时断开。

**它和谁协作**：像所有 `EditorModule` 一样由 `ModuleRegistry` 管理；通过 `Project` 导入贴图、读写文档；通过`DocumentManager`
维护脏状态；通过 `CanvasManager` 刷新画布；撤销栈是 Qt `QUndoStack` 的私有实例。

**初学者提示**：快照撤销（保存整份文档前后状态）比「命令式撤销」简单可靠，适合中小型文档；代价是每次编辑都会复制一份文档。读懂
`onCanvasOffsetCommitted()` 就理解了「连续拖拽只产生一步撤销」这个常见需求。

#### `designer/modules/character/PortraitEditor.cpp` — 立绘与帧动画（703 行）

**它解决什么问题**
：一个角色常有多种表情（normal、smile、angry…），每种表情可以是一张静态图，也可以是一小段帧动画（例如眨眼）。这个面板负责管理这套「表情 →
贴图/帧序列」的数据。

**关键内容**：

- `rebuildPortraitList()` — 立绘列表显示表情 id 与本地化标签。
- `rebuildGrid()` — 表情属性：预览背景、id、五语标签、贴图选择（可手输路径）、导入贴图按钮、是否循环、缩放、偏移、锚点 X/Y。
- `rebuildFrames()` / `updateFrameEditor()` — 帧列表（贴图 + 持续 tick）、增删、上移/下移。
- `addPortrait()` — 新表情从 `expression_01` 递增命名，并复制当前表情的贴图/缩放/偏移/锚点，方便连续制作表情。
- `addFrame()` — 在当前帧之后插入一帧；没有帧时用基础贴图作为第一帧。
- 信号 `edited`（值改了）、`structureChanged`（列表结构变了）、`portraitSelected`、`previewBackdropChanged`、
  `importTextureRequested`。

帧持续时间直接决定预览里动画的快慢，画布每 tick 都会用 `frameAtTick()` 把它换算成当前帧：

```cpp
int total = 0;
for (const vstg::data::PortraitFrame &frame: current->frames) { total += std::max(1, frame.durationTicks); }
if (total <= 0) { return 0; }
int position = 0;
if (current->loop) { position = tick % total; } else { position = std::min(tick, total - 1); }
```

**工作流程**：模块 `openCharacter()` → `setCharacter()` → 重建列表/网格/帧列表 → 用户编辑 → 改内存文档并发信号 →
模块标脏并同步画布 → 预览按 tick 选帧绘制。

**它和谁协作**：被 `CharacterModule` 放到模块面板（extra panel）；贴图候选来自 `AssetDatabase`；它不画画，画面由
`CharacterPreviewScene` 完成。

**初学者提示**：`updating_` 标志和「先改数据、再重建控件」的顺序是这类编辑器的核心套路。注意帧动画的循环语义：`loop == false`
时停在最后一帧，这正是「一次性表情变化」的常见需求。

#### `designer/modules/character/CharacterPreviewScene.cpp` — 手写的立绘预览（532 行）

**它解决什么问题**：引擎里没有「单个角色立绘」的预览类，所以这个场景直接用 `vstg::gfx::Renderer2D`
自己画：背景、立绘、动画帧、锚点十字线、帧计数和名字标题，并且支持在画布上拖拽立绘。

**关键内容**：

- `draw()` — 依次 `drawBackground()`、`drawPortrait()`、`drawGuides()`。
- `drawBackground()` — 用角色预览背景（`Background` 文档）的渐变和纹理层，没有背景时画占位渐变。
- `drawPortrait()` — 按 `anchor` 和 `offset` 计算目标矩形，按 `frameAtTick()` 选帧，加载贴图并 `drawSprite()`
  ；贴图缺失时画占位框和错误文字；最后用项目字体（或内置 ASCII 字体）画名字与表情标题。
- `frameAtTick()` — 帧动画求值：累加每帧 `durationTicks`，`loop` 时取模，不循环时钳制在最后一帧。
- `onPointerPress()/Move()/Release()` — 点击立绘开始拖拽；`Shift` 做粗粒度吸附；拖动时直接改文档 offset（实时预览），松开时通过回调把「拖拽前
  offset」交给模块生成一步撤销。
- `timelineLength()` — 有一条帧动画时时间轴长度=总帧时长（至少 60），没有时 600。

```cpp
const vstg::Vec2f anchorPoint{
    width * ex->anchorX + ex->offset.x,
    height * ex->anchorY + ex->offset.y
};
...
const vstg::Rect destination{
    anchorPoint.x - spriteWidth * ex->anchorX,
    anchorPoint.y - spriteHeight * ex->anchorY, spriteWidth, spriteHeight
};
```

**工作流程**：模块设置角色/表情/背景 → 画布每帧 `draw()` → 用户拖动 → 直接改文档并实时重绘 → 松开后模块压入撤销命令。

**它和谁协作**：上游是 `CharacterModule`（`setSource`、`setExpressionIndex`、`setBackdrop`、三种回调）；下游是`PreviewServices`
的 `AssetManager`、`FontLibrary` 和 `ContentDatabase`。

**初学者提示**：注意「拖动时直接改文档、松开才记撤销」这个设计：它让预览始终准确，又不会为每个鼠标移动生成一步撤销。锚点（anchor）是理解贴图定位的关键：
`anchorX=0.5, anchorY=1` 表示「脚底中心」对准锚点坐标。

#### `designer/modules/character/CharacterInspector.cpp` — 角色文档属性（271 行）

**它解决什么问题**：把角色文档里与立绘无关的属性集中在一处编辑，避免检查器过长。

**关键内容**：顶部角色下拉框（`characterActivated` 信号）加一个 `PropertyGrid`：id、五语名称、定位（`roleLabels`
）、sprite/focusSprite 贴图选择、速度/低速速度/判定点/残机/炸弹、默认字体、HUD 名字颜色。所有编辑都通过指针直接改文档并发
`edited`，模块统一标脏。

**它和谁协作**：与 `PortraitEditor` 互补——检查器管「角色是什么」，立绘面板管「长什么样」；贴图候选与字体候选分别来自
`AssetDatabase` 和 `ContentDatabase`。

**初学者提示**：`makeTextureCombo()` 同时连接了 `currentIndexChanged` 和 `editTextChanged`
，因此下拉选择和手动输入路径都能生效——这是「可编辑组合框」的常见处理方式。

**小结**：

- 角色文档同时包含关卡手感参数与剧情立绘，两者用途不同。
- 立绘按「表情 → 贴图或帧动画」组织，帧时长决定动画节奏，锚点决定贴图如何定位。
- `CharacterModule` 负责打开/保存/脏标记，并为画布拖拽生成快照式撤销。
- `CharacterPreviewScene` 直接手写绘制立绘内容（其余预览多交给引擎），演示了 `Renderer2D` 的基本用法。
- 检查器与立绘面板分工明确，信号都把结果交回模块统一处理。

### 6.25 `modules/background`：视差滚动背景

本章导读：STG 的背景不是一张静态图，而是「天空渐变 + 星空 + 若干层滚动贴图」叠出来的。这一节解释一个背景文档有哪些层、每层如何滚动、预览为什么和游戏里看到的一致。

**领域概念**：`vstg::data::Background` 有三种内容。第一是天空：`topColor`、`bottomColor` 形成垂直渐变。第二是星空：
`starCount`、`starSpeed`、`starColor`，星点由确定性哈希生成，所以每次运行位置一致。第三是滚动层数组 `layers`，每个 `BgLayer`
有贴图（`texture`）、滚动速度（`scroll`，单位是「像素/逻辑帧」，允许小数）、是否平铺（`repeat`）、透明度（`alpha`）、染色（`tint`）、缩放（
`scale`）和偏移（`offset`）。滚动速度不同就形成 **视差（parallax）**：越「远」的层滚动越慢，画面就有纵深感。

| 文件                                                          | 行数 | 作用                                                      |
|---------------------------------------------------------------|------|-----------------------------------------------------------|
| `designer/modules/background/BackgroundModule.hpp`            | 133  | 模块声明，含新建/删除背景动作                             |
| `designer/modules/background/BackgroundModule.cpp`            | 427  | 生命周期、文档选择、新建/删除、预览更新                   |
| `designer/modules/background/BackgroundInspector.hpp`         | 100  | 库面板与属性网格声明                                      |
| `designer/modules/background/BackgroundInspector.cpp`         | 572  | 可搜索背景库、天空/星空属性、图层列表与图层编辑、引用列表 |
| `designer/modules/background/BackgroundPreviewScene.hpp`      | 72   | 预览场景声明                                              |
| `designer/modules/background/BackgroundPreviewScene.cpp`      | 190  | 用引擎 `drawStageBackground()` 复刻游戏画面，带信息浮层   |
| `designer/modules/background/BackgroundSupport.hpp`           | 36   | 共享小工具声明                                            |
| `designer/modules/background/BackgroundSupport.cpp`           | 44   | 显示名回退、`QColor` 与 `vstg::Color` 互转、星点哈希      |
| `designer/modules/background/BackgroundLocalizedTextEdit.hpp` | 41   | 五语名称编辑器声明                                        |
| `designer/modules/background/BackgroundLocalizedTextEdit.cpp` | 61   | 五个语言各一个输入框，安静回填                            |

#### `designer/modules/background/BackgroundModule.cpp` — 模块外壳（427 行）

**它解决什么问题**：背景模块的文档操作比其他模块更「文件系统化」：新建、删除都涉及项目内容和确认对话框，还要处理「删除时仍被哪些文档引用」。

**关键内容**：

- `initialize()` — 创建预览场景、创建动作，监听语言切换、资源库重建（`AssetDatabase::rebuilt`）和快捷键变化。
- `openDocument(type, id)` / `selectFirstDocument()` — 路由与兜底选择。
- `createBackground()` — 用 `AssetDatabase::suggestNewId()` 生成 id，`Project::createContentDocument()` 建文档，刷新库并打开。
- `deleteCurrent()` — 先查 `AssetDatabase::usagesOf()`，在确认框里列出仍引用它的文档；确认后 `deleteContentDocument()`
  并清理选中状态。
- `saveCurrentDocument()` / `hasUnsavedChanges()` — 单文档脏标记，保存后清除。
- `updatePreview()` — 把当前文档的 **值拷贝**交给预览场景（`setBackground(*background)`）。

**它和谁协作**：由 `ModuleRegistry` 注册；与 `BackgroundInspector` 通过信号（`documentSelected`、`documentEdited`、
`createRequested`、`deleteRequested`）通信，控件不直接碰文件系统；预览在画布中由 `CanvasManager` 驱动。

**初学者提示**：注意 `BackgroundPreviewScene::setBackground()` 接收的是文档的拷贝而不是指针——「预览场景不长期持有数据库指针」是这套代码的通用约定，项目重载后重新灌数据即可。

#### `designer/modules/background/BackgroundInspector.cpp` — 库与图层编辑器（572 行）

**它解决什么问题**：背景的核心编辑是「图层列表 +
选中图层的参数」。如果只给一个巨大的属性表，创作者很难建立「层」的概念；所以这里用「图层列表 + 每层独立参数」的结构。

**关键内容**：

- `refreshLibrary()` — 重建可搜索列表，每行显示「显示名 · N 层」，选中项尽量保持。
- `rebuildInspector()` — 四个区：背景（id、五语名称）、天空与星星（上下颜色、星数、星速、星色）、滚动层（列表 + 添加/删除 +
  选中层参数：贴图、滚动、平铺、透明、染色、缩放、偏移）、被谁引用（`usagesOf`）。
- `applyEdit(mutator)` — 统一改文档入口：改完立即 `DocumentManager::markDirty()`、刷新列表标签、发 `documentEdited`。
- `addLayer()` — 新层默认取资源库里的第一张纹理，滚动速度设为 `(0, 0.10)`，即缓慢向上飘。
- `removeLayer()` — 删除并修正选中下标。

```cpp
BgLayer layer;
if (context_.assets != nullptr)
{
    const QStringList textures = context_.assets->textures();
    if (!textures.isEmpty()) { layer.texture = textures.first().toStdString(); }
}
layer.scroll = vstg::Vec2f{0.0f, 0.10f};
```

**它和谁协作**：被 `BackgroundModule` 创建；颜色转换用 `backgroundeditor::toQColor/toColor`（`BackgroundSupport.cpp`
）；修改结果由模块统一保存。

**初学者提示**：属性网格的构建代码很长，但模式单一：`addSection` 分组、`addXxx` 生成控件、回调里调 `applyEdit`。按「背景 →
天空 → 图层 → 引用」的顺序读即可。

#### `designer/modules/background/BackgroundPreviewScene.cpp` — 与游戏一致的预览（190 行）

**它解决什么问题**
：背景的滚动速度和颜色只有在动态画面里才能判断。这个预览场景直接调用引擎渲染函数，而不是自己重写一套绘制逻辑，从而保证「编辑器里看到的 =
游戏里看到的」。

**关键内容**：

- `draw()` — 有背景且资源管理器可用时调用`vstg::render::drawStageBackground(&background_, assets, renderer, tick, rect)`
  ；否则退回「自己画渐变 + 星空」的兜底版本，保证第一帧也能看。
- `seek(tick)` / `advance(tick)` — 时间轴长度 600 tick（10 秒循环），拖动或播放都能看到滚动。
- `drawOverlay()` — 左上角信息卡：名字、id、tick、星数、层数。刻意保持半透明，避免挡住背景本身。
- `statusLine()` — 底部状态栏一行摘要。

```cpp
if (services.assets != nullptr)
{
    vstg::render::drawStageBackground(&background_, *services.assets, renderer,
                                      static_cast<float>(tick_),
                                      Rect{0.0f, 0.0f, width, height});
} else { drawFallbackGradient(renderer, width, height); }
```

**它和谁协作**：上游是 `BackgroundModule::updatePreview()`；下游是引擎的 `vstg::render::drawStageBackground()` 与画布注入的
`PreviewServices.assets`。

**初学者提示**：`drawFallbackGradient()` 里的星点用 `hash01(seed)` 生成——和引擎同一个哈希函数（由 `BackgroundSupport.cpp`
提供），所以兜底画面与正式画面在星点分布上一致。确定性（deterministic）在这里不只是为了好看：回放和截图对比都依赖它。

#### `designer/modules/background/BackgroundSupport.cpp` — 三个小工具（44 行）

**它解决什么问题**：显示名、颜色转换、星点哈希在检查器和预览里都要用，放到一处避免两份实现出现差异。

**关键内容**：`displayName()` 按「当前语言 → 英文 → id」回退；`toQColor()/toColor()` 在引擎的浮点 `Color` 和 Qt 的 `QColor`
之间转换（分量直接拷贝，因为作者值按 sRGB 解释）；`hash01()` 是整数哈希到 `[0,1)`，被星空使用。

**它和谁协作**：被 `BackgroundInspector.cpp` 与 `BackgroundPreviewScene.cpp` 同时引用。

**初学者提示**：`displayName()` 的三级回退是内容编辑器的通用规则：作者没填的翻译不能变成空白，必须回退到英文，再回退到 id。

#### `designer/modules/background/BackgroundLocalizedTextEdit.cpp` — 五语名称（61 行）

**关键内容**：五个 `QLineEdit`（每个语言一行，标签用该语言自己的写法），`setText()` 用 `QSignalBlocker` 静默回填，用户输入时回调
`onValueChanged(locale, value)`，并可选地触发 `onEdited()` 让库列表刷新。 **它和谁协作**：只被 `BackgroundInspector` 使用。
**初学者提示**：`QSignalBlocker` 是「程序改控件时不要触发用户编辑回调」的标准做法，本部分多个 `*LocalizedTextEdit`文件都是同一个模式。

**小结**：

- 背景 = 天空渐变 + 确定性星空 + 有序视差层；层参数决定「远近感」。
- `BackgroundModule` 负责文档生命周期并处理「仍被引用」的删除保护。
- 检查器用「图层列表 + 选中层参数」的结构，编辑统一走 `applyEdit()`。
- 预览直接调用引擎 `drawStageBackground()`，保证编辑器与游戏画面一致。
- `BackgroundSupport` 集中了显示名回退、颜色转换和确定性哈希。

### 6.26 `modules/audio`：音乐、音效、环境音与语音库

本章导读：声音不像贴图那样「看一眼就知道对不对」，所以音频编辑器必须能 **试听**
。这一节解释四类音频资产（音乐、音效、环境音、语音）的字段、模块私有的音频设备如何实现试听、以及画布上的声音卡片如何展示波形和播放状态。

**领域概念**：`vstg::data::AudioAsset` 的关键字段是 `category`（四类）、`path`（内容目录相对路径）、`volume`、`loop`、
`fadeInTicks/fadeOutTicks`（淡入淡出，单位 tick）、`loopStartTick`（循环起点）、`durationTicks`（时长，导入时探测）和 `styleTags`
（风格标签，如 calm / battle / boss / spell）。 **风格标签**是运行时 BGM 切换的依据：游戏进入某个风格时，优先按
`GameConfig::bgmStyles` 的规则切歌，没有规则则回退到「带该标签的第一首音乐」。音量是层级相乘：GameConfig 的
master/music/sfx/voice × 资产自身的 `volume`。

| 文件                                                | 行数 | 作用                                     |
|-----------------------------------------------------|------|------------------------------------------|
| `designer/modules/audio/AudioModule.hpp`            | 153  | 模块声明：库、导入、试听、删除           |
| `designer/modules/audio/AudioModule.cpp`            | 634  | 生命周期、导入建文档、试听控制、删除保护 |
| `designer/modules/audio/AudioInspector.hpp`         | 122  | 单一停靠面板声明                         |
| `designer/modules/audio/AudioInspector.cpp`         | 671  | 分类库树、属性网格、波形小部件、试听按钮 |
| `designer/modules/audio/AudioAuditioner.hpp`        | 92   | 试听器声明（模块私有音频设备）           |
| `designer/modules/audio/AudioAuditioner.cpp`        | 276  | 懒开设备、60 Hz 泵、音乐/一次性音效播放  |
| `designer/modules/audio/AudioPreviewScene.hpp`      | 79   | 画布声音卡片声明                         |
| `designer/modules/audio/AudioPreviewScene.cpp`      | 408  | 背景、信息卡、波形、播放状态徽标         |
| `designer/modules/audio/AudioSupport.hpp`           | 48   | 分类标签、时长、路径等辅助声明           |
| `designer/modules/audio/AudioSupport.cpp`           | 74   | 上述辅助函数实现                         |
| `designer/modules/audio/AudioTagEditor.hpp`         | 66   | 风格标签编辑器声明                       |
| `designer/modules/audio/AudioTagEditor.cpp`         | 123  | 逗号分隔标签 + 建议开关按钮              |
| `designer/modules/audio/AudioLocalizedTextEdit.hpp` | 42   | 五语标题编辑器声明                       |
| `designer/modules/audio/AudioLocalizedTextEdit.cpp` | 60   | 五语标题输入框实现                       |

#### `designer/modules/audio/AudioModule.cpp` — 库管理与导入（634 行）

**它解决什么问题**：音频资产通常是「一批文件导进来，然后逐个调参数」。如果每次都要手动新建文档、填路径，工作量巨大，所以模块提供「导入即建文档」的批量流程，并保证导入的文件和元数据立即落盘。

**关键内容**：

- `createActions()` — 注册导入 / 播放 / 停止 / 删除等动作；`moduleActions()` 返回给外壳显示在 Tools 菜单。
- `createAsset()` / `importAssets()` / `deleteCurrent()` — 新建空资产；批量导入；带引用检查的删除。
- `importAssets()` — `QFileDialog` 多选 → `Project::importAudio()` 把文件拷进 `Content/audio/{bgm,sfx}` → 每份文件创建一个
  `AudioAsset`：id 由文件名清洗得到、标题种子、路径写成内容相对路径、按分类设置默认 loop/淡入淡出/标签，最后 **立刻保存**。
- `playCurrent()` / `pausePlayback()` / `stopPlayback()` — 都委托给 `AudioAuditioner`；停止时如果正在播的就是当前文档，使用文档自己的
  `fadeOutTicks`。
- `updatePlaybackUi()` — 把播放状态同步给检查器按钮和画布卡片。
- `shutdownAudio()` — 关闭试听设备（模块 shutdown 与析构都会调用）。

分类不同，导入后的默认参数不同：

```cpp
case AudioCategory::Music:
    doc->loop = true;
    doc->fadeInTicks = 60.0f;
    doc->fadeOutTicks = 60.0f;
    doc->styleTags = {"calm"};
    break;
case AudioCategory::Sfx:
    doc->loop = false;
    ...
    doc->styleTags.clear();
```

**它和谁协作**：由 `ModuleRegistry` 注册；依赖 `Project::importAudio/importFont/...` 这类项目级文件操作；把试听交给
`AudioAuditioner`，把库界面交给 `AudioInspector`，把画布交给 `AudioPreviewScene`。

**初学者提示**：导入流程是「文件系统 → 项目内容 → 内容数据库文档」的三段式：先拷文件，再建文档，最后立刻保存。原因在源码注释里也写了：只拷文件不建文档，项目重新加载后这份音频就「消失」了。

#### `designer/modules/audio/AudioAuditioner.cpp` — 模块私有的试听设备（276 行）

**它解决什么问题**：试听不能占用游戏运行时或别的模块的音频设备，也不能因为「没有声卡」就让编辑器崩溃。这个类因此持有一个私有的
`vstg::audio::AudioEngine`，懒初始化、失败只报状态。

**关键内容**：

- `ensureDevice()` — 第一次试听时才创建并初始化 `AudioEngine`；成功后启动 60 Hz 的 `QTimer` 泵。
- `applyConfigVolumes()` — 从当前 `GameConfig` 读 master/music/sfx/voice 音量并设置到引擎；配置 id 取清单的 `gameConfig`
  ，找不到就用第一份配置。
- `updateClock()` — 用 `QElapsedTimer` 算真实经过时间，`AudioEngine::update(dt)` 推进交叉淡入淡出（dt 上限 0.25
  秒，防止暂停后跳变）。
- `play(asset, absoluteFile, displayTitle, status)` — 检查路径与设备，然后按分类分流：音乐/环境音走音乐通道（载入、设音量、
  `playMusic(key, fadeIn, loop)`），音效/语音走一次性通道（`loadSfx` + `playSfx`/`playVoice`）。
- `pause()` / `stop(status, fadeOutTicks)` — 暂停或带淡出停止。
- `probeDurationTicks()` — 导入时解码文件得到时长（tick），让资产元数据一开始就完整。
- 设备状态通过返回值和状态字符串报告，不抛异常、不崩溃。

```cpp
double delta = static_cast<double>(clock_.restart()) / 1000.0;
if (delta < 0.0) { delta = 0.0; }
engine_->update(std::min(delta, 0.25));
```

**工作流程**：用户点播放 → `AudioModule::playCurrent()` 算出绝对路径和显示名 → `AudioAuditioner::play()` → 懒开设备 →
按分类播放 → 定时器持续 `update()` 推进淡入淡出 → UI 同步状态。

**它和谁协作**：只被 `AudioModule` 持有；使用引擎的 `vstg::audio::AudioEngine` 与 `vstg::data::GameConfig`；不包含任何界面代码。

**初学者提示**：这是「门面（facade）+ 资源所有权」的例子：模块通过一个简洁接口控制音频，而音频设备的生命周期、错误处理和 tick
泵全部藏在实现里。

#### `designer/modules/audio/AudioInspector.cpp` — 一个停靠面板搞定全部（671 行）

**它解决什么问题**：音频模块只有一块停靠面板（不像剧情模块有多个），所以这个面板要同时承担「库浏览」「属性编辑」「试听控制」三件事。

**关键内容**：

- 顶部动作行：New / Import… / Delete；下面是搜索框。
- `refreshLibrary()` — 用 `QTreeWidget` 按四类分组，每组标题带数量；条目显示本地化标题；空库显示引导项。
- `rebuildInspector()` — 属性网格：五语标题、音频文件（候选来自 `AssetDatabase::audioFiles()`）、文件状态（是否在 `Content/`
  下找到）、分类、播放参数（音量/循环/淡入/淡出/循环起点/时长）、`AudioWaveformView` 波形、风格标签编辑器（`AudioTagEditor`
  ）、「被谁引用」列表。
- 内部小类 `AudioWaveformView` — 一个用 `QPainter` 自绘的波形占位视图（基于资产参数绘制，不是真实解码波形）。
- 信号
  `documentSelected/documentEdited/playRequested/pauseRequested/stopRequested/importRequested/createRequested/deleteRequested` —
  所有「会修改项目」的操作都交回模块。

```cpp
tagEditor->onTagsChanged = [this](const QStringList &tags)
{
    applyEdit([&tags](AudioAsset &doc)
    {
        doc.styleTags.clear();
        for (const QString &tag: tags) { doc.styleTags.push_back(tag.toStdString()); }
    }, false);
};
```

**它和谁协作**：被 `AudioModule` 创建和接线；文件候选与引用信息来自 `AssetDatabase`；它从不直接保存或删除文档。

**初学者提示**：这个文件展示了「自定义 QWidget + paintEvent」的最简形态（`AudioWaveformView`）。注意它只是示意波形，真实音频解码在引擎的
`AudioEngine` 里完成。

#### `designer/modules/audio/AudioPreviewScene.cpp` — 画布上的声音卡片（408 行）

**它解决什么问题**：声音没有形状，但创作者需要一眼确认「选的是哪首、有多长、文件在不在、是否正在播」。这个场景在画布上画一张信息卡，并用项目自己的启动画面背景来营造游戏氛围。

**关键内容**：

- `drawBackground()` — 优先取清单的启动画面（splash）或标题画面（title）的背景，用它的渐变与星空参数画星空；都没有时用默认配色。
- `drawCard()` — 半透明卡片：标题、播放徽标（STOPPED / PLAYING / PAUSED）、id、分类、风格标签、文件、时长、循环与音量、淡入淡出、循环起点、文件是否存在。
- `drawWaveform()` — 参数化波形条（循环区间、淡入淡出示意）。
- `draw()` — 背景 → 卡片 → 波形；无选中时画居中提示。
- `statusLine()` — 底部一行摘要。

**它和谁协作**：上游是 `AudioModule::updatePreview()` 和 `updatePlaybackUi()`；下游是 `PreviewServices.content`
（取启动画面背景）与画布渲染器。

**初学者提示**：卡片全部用内置 ASCII 字体和数字绘制，所以 `id`、时长等值保持原样；本地化标题经 `localizedAscii`
处理，遇到画布字体不支持的字形会降级为 ASCII，而不是显示成方块。这是「预览用嵌入式字体」场景的常见取舍。

#### `designer/modules/audio/AudioTagEditor.cpp` 与 `AudioSupport.cpp`/`AudioLocalizedTextEdit.cpp`

`AudioTagEditor` 把 `styleTags` 编辑成一行逗号分隔文本，并额外提供 calm/battle/boss/spell 四个建议开关；
`parseAudioTags()` / `joinAudioTags()` 是它导出的纯函数，`setTags()` 静默回填、`pushTags()` 才通知。`AudioSupport.cpp`
提供分类标签、标题回退、`1:30` 形式的时长文本、风格标签拼接、从清单读 tick 率、内容相对路径转绝对路径。
`AudioLocalizedTextEdit.cpp` 是五语标题输入框：五个语言各一行，`setText()` 静默，输入时回调。

**小结**：

- 四类音频资产共用一套字段，分类决定导入后的默认参数与播放通道。
- 试听由模块私有的 `AudioAuditioner` 完成：懒开设备、60 Hz 泵、音量跟随 GameConfig。
- 导入是「拷文件 → 建文档 → 立即保存」的三段式，保证项目重载后资产不丢。
- 音频检查器在单一停靠面板里合并了库、属性和试听控制。
- 风格标签是运行时 BGM 切换的钩子，规则表在 GameConfig（下一节之前先记住这一点）。

### 6.27 `modules/fonts`：游戏内字体（TTF/OTF）

本章导读：这一节容易产生一个误解，所以先说清楚： **游戏内字体不是 Designer 自己的界面字体**。Designer
的菜单、按钮字体来自主题（theme）；这个模块编辑的是 **生成的游戏在运行时**显示台词、HUD、标题时用的字体文件。创作者导入一份
TTF/OTF，为它设置像素大小、行高、语言覆盖和用途标签，画布上就会用真实字形渲染一份「样张」。

**领域概念**：`vstg::data::FontSpec` 的字段可以分四组。字体身份：`id`、`name`（五语）、`family`、`file`（`Content/fonts/...`
相对路径）。栅格化参数：`pixelSize`（渲染字号）、`weight`、`italic`、`pixelArt`（点阵风采样，用最近邻而不是平滑）、`lineHeight`
（行高倍数）、`letterSpacing`（字距）。覆盖与用途：`locales`（这份字体声明支持哪些语言）、`usages`（ui / hud / story / ending /
splash）、`fallbackId`（缺字形时的后备字体）。引擎的 `FontLibrary` 按「文件 + 像素大小」缓存字体，所以同一个文件换一个字号会重新栅格化；
`pixelArt` 只在某字号第一次加载时生效——这是引擎公开 API 的已记录限制，预览注释里也写明「切换勾选后新字号立刻可见，已缓存的字号可能保留旧栅格化」。

| 文件                                               | 行数 | 作用                                                 |
|----------------------------------------------------|------|------------------------------------------------------|
| `designer/modules/fonts/FontsModule.hpp`           | 134  | 模块声明：库、导入、设为默认 UI 字体                 |
| `designer/modules/fonts/FontsModule.cpp`           | 569  | 生命周期、导入建文档、默认字体写入 GameConfig 与清单 |
| `designer/modules/fonts/FontsInspector.hpp`        | 109  | 字体库与属性网格声明                                 |
| `designer/modules/fonts/FontsInspector.cpp`        | 600  | 可搜索字体库、字体属性、语言覆盖、用途标签、文件状态 |
| `designer/modules/fonts/FontPreviewScene.hpp`      | 100  | 画布样张场景声明                                     |
| `designer/modules/fonts/FontPreviewScene.cpp`      | 486  | 用引擎 `GameFont` 渲染五语样张、度量线、回退提示     |
| `designer/modules/fonts/FontsSupport.hpp`          | 57   | 语言/用途辅助声明                                    |
| `designer/modules/fonts/FontsSupport.cpp`          | 135  | 语言原生名、用途标签、样张文本、路径与覆盖判断       |
| `designer/modules/fonts/FontLocalizedTextEdit.hpp` | 39   | 五语名称编辑器声明                                   |
| `designer/modules/fonts/FontLocalizedTextEdit.cpp` | 44   | 五个输入框实现                                       |

#### `designer/modules/fonts/FontsModule.cpp` — 导入与「设为默认」（569 行）

**它解决什么问题**：字体模块除了常规的增删改查，还多一个「默认字体」的跨模块职责：游戏配置里有一个 `defaultFont`
指向字体文档，字体模块必须能安全地改写它并保证游戏清单也指向同一份配置。

**关键内容**：

- `importFonts()` — 多选 TTF/OTF/TTC → `Project::importFont()` 拷入 `Content/fonts/` → 每个文件建一份 `FontSpec`
  ：名称/家族取自文件名、`file` 指向 `fonts/<文件名>`、`locales` 默认覆盖全部五语、`usages` 默认 `ui`，并立即保存。
- `createFont()` / `deleteCurrent()` — 新建空字体文档 / 删除（流程与音频模块一致）。
- `setAsDefaultUiFont()` — 找到清单指向的 `GameConfig`（没有就用第一份），把 `defaultFont` 设为当前字体 id，保存配置；若清单的
  `gameConfig` 不是这份配置，还要把清单指过去并保存。
- `updatePreview()` — 计算字体文件的绝对路径、判断文件是否存在，然后 `scene_->setFont(*font, absolute, exists)`
  ；文件缺失时更新检查器状态提示。
- `saveCurrentDocument()` / `hasUnsavedChanges()` — 单文档脏标记。

```cpp
config->defaultFont = font->id;
if (!context().project->saveContentDocument(DocumentType::GameConfig,
                                            QString::fromStdString(configId), &error)) { ... }
vstg::data::GameManifest &manifest = db->manifest();
if (manifest.gameConfig != configId)
{
    manifest.gameConfig = configId;
    context().project->saveContentDocument(DocumentType::Manifest, QString(), &manifestError);
}
```

**它和谁协作**：由 `ModuleRegistry` 注册；写 `GameConfig` 与 `GameManifest` 两份文档；检查器与预览分别负责展示；路径解析统一用
`fontAbsolutePath()`。

**初学者提示**：`GameManifest`（`Content/game.json`）是运行时读的入口清单，`GameConfig`
是配置文档。一个「设置默认字体」的动作要同时改两处，这就是为什么这个函数比看起来长。

#### `designer/modules/fonts/FontsInspector.cpp` — 字体属性面板（600 行）

**它解决什么问题**：字体参数多且互相影响（字号影响度量、字距影响排版），需要一个按组呈现的属性面板，并且把「语言覆盖 /
用途标签」做成可勾选集合而不是自由文本。

**关键内容**：

- `refreshLibrary()` — 列表项显示「显示名 · N px」和像素风标记；工具提示显示 id 与文件路径。
- `rebuildInspector()` — 分区：字体（id、五语名称、家族、文件下拉 +
  文件状态）、度量（像素大小、字重下拉、斜体、点阵风、行高、字距）、覆盖（五个语言复选框）、用途（ui/hud/story/ending/splash
  复选框）、后备字体下拉、引用列表。
- `weightLabel()` — 把 CSS 风格字重数值翻译成 Thin/Light/Regular/Medium/Bold… 等标签。
- `applyEdit()` — 改文档 → 标脏 → 通知模块 `documentEdited`。
- 信号 `documentSelected/documentEdited/createRequested/importRequested/deleteRequested/setDefaultUiRequested`。

**它和谁协作**：被 `FontsModule` 创建；语言 id 与原生名来自 `FontsSupport`；画布样张由 `FontPreviewScene` 渲染。

**初学者提示**：`locales` 是「声明覆盖」，不是「实际字形检测」。预览会如实标出「covered / not in coverage」，但不会扫描 TTF 的
cmap 表——这是编辑器的明确定位：帮助作者声明意图，最终以游戏里实际渲染为准。

#### `designer/modules/fonts/FontPreviewScene.cpp` — 真正的字形样张（486 行）

**它解决什么问题**：判断一份字体能否用于中文/日文/韩文，只看文件名不够，必须真的用这份字体渲染那些文字。这个场景通过引擎
`FontLibrary` 加载 `GameFont`，然后画一份多语言样张与度量线。

**关键内容**：

- `ensureFont(services)` — 按「文件 + 像素大小 + pixelArt」判断是否需要重新加载；失败只记录一次（`loadAttempted_`），避免每帧重试。
- `drawBackground()/drawHeader()/drawSpecimen()/drawMetrics()/drawFooter()` —
  背景与抬头、左侧五语样张（每语两行，按可用高度分配）、右侧度量（ascent/descent/lineHeight/letterSpacing 数值与基线示意）、底部覆盖与用途汇总。
- `drawSpecimen()` — 用 `GameFont::drawText()` 渲染；有字距时逐码点绘制并累加 `letterSpacing`；同时画 ascent 基线与
  descent 线；`fontCoversLocale()` 为假时用警示色并标「not in coverage」。
- 字体加载失败时退回渲染器的嵌入式 5x7 ASCII 字体，保证「预览不会空白」。

```cpp
if (gameFont_ != nullptr && loadedFile_ == file && loadedPixelSize_ == pixelSize &&
    loadedPixelArt_ == font_.pixelArt) { return; }
...
gameFont_ = services.fonts->load(request);
lastFontError_ = gameFont_ != nullptr ? QString()
                                     : QString::fromStdString(services.fonts->lastError());
```

**它和谁协作**：上游是 `FontsModule::updatePreview()`；下游是 `PreviewServices.fonts`（`vstg::gfx::FontLibrary`）、
`vstg::gfx::GameFont` 和 `vstg::core::Utf8Codepoint` 工具函数（逐码点绘制字距）。

**初学者提示**：`mutable` 成员（`gameFont_`、`loadedFile_` 等）是因为 `draw()` 在 `const`
语义下也要懒加载字体——缓存只影响性能，不改变可观察行为。理解这一点就理解了「const 函数里的可变缓存」这一 C++ 技巧。

#### `designer/modules/fonts/FontsSupport.cpp` — 语言与用途的字典（135 行）

**关键内容**：`fontLocaleIds()` 返回引擎的五个语言 id 顺序；`fontLocaleNativeName()` 给出「简体中文」「日本語」等原生名；
`fontUsageIds()` / `fontUsageLabel()` 把 ui/hud/story/ending/splash 翻译成界面标签；`fontDisplayName()` 带 id 回退；
`fontAbsolutePath()` 拼内容根路径；`fontSampleLines()` 为每个语言准备两行样张（英文是「The quick brown
fox…」，中文是「永葆青春的弹幕艺术…」等）；`fontCoversLocale()` 判断语言覆盖；`fontEditorTickRate()` 从清单读 tick 率。

**它和谁协作**：被 `FontsInspector.cpp`、`FontPreviewScene.cpp`、`FontLocalizedTextEdit.cpp` 共用。 **初学者提示**
：把「内容模型里的英文 id」和「界面上的本地化标签」分开，是本项目所有模块的共同原则——JSON 里永远存 id，不存翻译。

#### `designer/modules/fonts/FontLocalizedTextEdit.cpp` — 五语名称（44 行）

**关键内容**：与其它 `*LocalizedTextEdit` 相同的五个输入框模式，标签直接用语言原生名（不翻译语言名），`setText()` 用
`QSignalBlocker` 静默回填。

**小结**：

- 游戏内字体是内容资产，不是 Designer 的界面字体；它决定游戏运行时的文字外观。
- `FontSpec` 分身份、栅格化参数、语言覆盖与用途三组字段；引擎按文件与字号缓存。
- 导入 = 拷文件 + 建 FontSpec + 立即保存；「设为默认」要同时改 GameConfig 和清单。
- 样张用真实 `GameFont` 渲染五语文本并画出度量线，文件缺失时退回内置 ASCII 字体。
- 语言覆盖是作者的声明，不是 cmap 扫描；这是编辑器与运行时之间清晰的职责边界。

### 6.28 `modules/config`：游戏配置、按键、分辨率与画面布局

本章导读：前面所有模块产出的文档，最终都要被一个「游戏配置」串起来：窗口怎么显示、声音多大、BGM 怎么切、按键怎么绑、开局从哪个画面开始、画布是
960×720 还是带侧栏的宽屏。这一节是本部分最大的一节，先讲配置文档的结构，再逐个看配置检查器的六个页签、三个自定义表格、屏幕布局编辑器，以及画布上的「配置摘要板」。

**领域概念**：`vstg::data::GameConfig` 是一份文档，按用途分六组：

- **显示**：`logicalWidth/Height`（逻辑分辨率，即游戏世界坐标的大小）、`resolutionMode`（Letterbox / Stretch / IntegerScale）、
  `resolutionPresets`（窗口分辨率预设列表）、`vsync`、`frameRateLimit`、`integerScaling`。
- **音频**：master/music/sfx/voice 四路音量、`bgmCrossFade`、`bgmFadeTicks`、`bgmStyles`（BGM 风格切换规则表）。
- **输入**：`allowPlayerRebinding`、`arrowKeyMode`、`keyBindings`（每行 = 动作 + 主键 + 副键，键值是与平台无关的整数键码，如
  87=W、90=Z、27=Esc）。
- **玩法**：初始残机/炸弹、默认难度、判定点显示与缩放、续关次数。
- **启动流程**：splash / title 画面、开场剧情、起始关卡、结局画面、默认字体——这些是游戏启动时按顺序读取的入口。
- **屏幕布局**：`layout`（`GameScreenLayout`）决定画布由「游戏区（playfield）+ 可选侧栏」组成，内置 presets 为 `full_canvas`、
  `touhou_classic`、`touhou_wide`、`pc98_classic`，以及 `custom`。`vstg::data::layoutMetrics()`
  把布局换算成画布尺寸和具体矩形，画布尺寸 = 游戏区与可见侧栏的包围盒（最小 320×240）。

这里有个容易混淆的点： **逻辑分辨率是游戏区的大小，画布宽度可能更大**。例如经典东方布局是 960×720 游戏区 + 320 像素右侧栏，画布就是
1280×720。`ConfigPreviewScene` 的 `logicalSize()` 返回的是布局换算后的画布尺寸，所以预览会如实显示侧栏。

| 文件                                                  | 行数 | 作用                                          |
|-------------------------------------------------------|------|-----------------------------------------------|
| `designer/modules/config/ConfigModule.hpp`            | 138  | 模块声明：生成运行配置、重置按键              |
| `designer/modules/config/ConfigModule.cpp`            | 711  | 生命周期、保存并同步清单、生成 runtime 摘要   |
| `designer/modules/config/ConfigInspector.hpp`         | 109  | 六页签配置面板声明                            |
| `designer/modules/config/ConfigInspector.cpp`         | 634  | 屏幕布局/显示/音频/输入/玩法/启动六个页签     |
| `designer/modules/config/ConfigPreviewScene.hpp`      | 71   | 配置摘要板声明                                |
| `designer/modules/config/ConfigPreviewScene.cpp`      | 532  | 按布局画游戏区、侧栏、摘要卡片与 LAYOUT 标注  |
| `designer/modules/config/ConfigSupport.hpp`           | 74   | 枚举标签、动作表、键码映射声明                |
| `designer/modules/config/ConfigSupport.cpp`           | 294  | 上述辅助函数与默认按键实现                    |
| `designer/modules/config/ScreenLayoutEditor.hpp`      | 113  | 屏幕布局编辑器声明                            |
| `designer/modules/config/ScreenLayoutEditor.cpp`      | 617  | 五个布局预设按钮、自定义几何编辑、预设反检测  |
| `designer/modules/config/KeyBindingTable.hpp`         | 65   | 按键绑定表声明                                |
| `designer/modules/config/KeyBindingTable.cpp`         | 223  | 每行一个动作 + 主/副键捕获按钮                |
| `designer/modules/config/KeyCaptureButton.hpp`        | 60   | 单槽键位捕获按钮声明                          |
| `designer/modules/config/KeyCaptureButton.cpp`        | 122  | 点击捕获、右键清空、失焦取消                  |
| `designer/modules/config/ResolutionPresetTable.hpp`   | 64   | 分辨率预设表声明                              |
| `designer/modules/config/ResolutionPresetTable.cpp`   | 260  | 每张预设卡片：标签、宽高、高 DPI、排序        |
| `designer/modules/config/BgmStyleTable.hpp`           | 65   | BGM 风格规则表声明                            |
| `designer/modules/config/BgmStyleTable.cpp`           | 284  | 每条规则：风格、曲目、淡入、优先级、条件 flag |
| `designer/modules/config/ConfigLocalizedTextEdit.hpp` | 38   | 五语文本编辑器声明                            |
| `designer/modules/config/ConfigLocalizedTextEdit.cpp` | 56   | 五语输入框实现                                |

#### `designer/modules/config/ConfigModule.cpp` — 保存、同步清单、生成摘要（711 行）

**它解决什么问题**：配置是「运行时真正读的那份数据」的编辑器，所以保存它不只是写一个 JSON：还要把启动入口同步进游戏清单，并可选地生成一份人类可读的
`runtime_summary.json` 供创作者核对。

**关键内容**：

- `saveCurrentDocument()` — 保存 `GameConfig` 文档后 **总是**调用 `syncGameManifest()`，把 `gameConfig`、`splashScreen`、
  `titleScreen`、`story`、`startupStage` 写进 `Content/game.json`。也就是说：配置的入口字段是唯一真相，清单是它的投影。
- `syncGameManifest()` — 具体的清单同步逻辑，保存失败会返回可读错误。
- `generateRuntimeConfig()` — 动作入口：先保存，再 `writeRuntimeSummary()`，最后把生成路径显示在状态栏和面板底部。
- `writeRuntimeSummary()` — 用 `QJsonObject` 写 `Content/config/runtime_summary.json`，内容包括项目名、配置 id、显示、音频、BGM
  规则（含曲目标题与路径）、输入（含键名）、玩法、启动、布局（含换算后的画布尺寸与矩形）以及说明性备注。
- `createConfiguration()` — 新建配置；因为引擎 `ContentDatabase::makeDefaultGameConfig()` 仍会写旧式「逻辑按钮掩码」，这里用
  `defaultKeyBindings()` 把它规范化为项目生成器使用的平台无关键码。
- `resetKeybindings()` — 把当前配置的绑定重置为默认列表并标脏。
- `onActivated()` / `updatePreview()` — 激活时刷新文档列表并把配置交给预览场景。

```cpp
if (!saveCurrentDocument(&error)) { ... return; }
if (!writeRuntimeSummary(&error)) { ... return; }
const QString summaryPath = QDir(context().project->contentRootPath())
        .filePath(QStringLiteral("config/runtime_summary.json"));
```

**它和谁协作**：由 `ModuleRegistry` 注册；读写 `GameConfig` 与清单；摘要使用 `keyCodeName()`、`gameplayActionLabel()`、
`layoutMetrics()` 等辅助；检查器提供六个编辑页签，预览提供可视化核对。

**初学者提示**：「单一真相 + 派生文件」是理解这个模块的关键：`GameConfig` JSON 是唯一真相，`game.json` 的入口字段和
`runtime_summary.json` 都是从它派生的；绝不引入第二份配置格式。

#### `designer/modules/config/ConfigInspector.cpp` — 六个页签（634 行）

**它解决什么问题**：配置项太多，平铺会难以浏览，所以按「屏幕布局 / 显示 / 音频 / 输入 / 玩法 / 启动」分成六个页签；每次切换文档或属性变化都能按需重建。

**关键内容**：

- `buildUi()` — 顶部文档下拉框 + 新建按钮，中间 `QTabWidget`，底部「生成运行配置」按钮和状态标签。
- `rebuild()` — 先 `clearTabs()`，再按顺序创建六个页；无项目、无文档、无语言服务时显示对应引导页。
- 屏幕布局页：`ScreenLayoutEditor`，`onChanged` 写回 `config->layout`；`onSyncLogicalRequested` 把逻辑分辨率改成游戏区尺寸并重建。
- 显示页：逻辑宽高、分辨率模式下拉、vsync、帧率上限、整数缩放，加 `ResolutionPresetTable`。
- 音频页：四路音量、交叉淡入淡出开关与默认淡入时长，加 `BgmStyleTable`。
- 输入页：允许玩家改键、方向键模式，加 `KeyBindingTable`。
- 玩法页：残机、炸弹、默认难度、续关、判定点显示与缩放。
- 启动页：六个入口下拉框（splash/title 画面、剧情、起始关卡、结局画面、默认字体）和配置显示标题。
- `applyEdit(mutator)` — 统一编辑入口：改文档 → `DocumentManager::markDirty()` → 发 `documentEdited`。

**工作流程**：模块设置当前配置 → `refreshDocuments()` 建下拉框 → `rebuild()` 建页签 → 用户改任一控件 →
对应表格/网格回调 → `applyEdit` 改文档 → `ConfigModule::onDocumentEdited()` 标脏并刷新预览。

**它和谁协作**：被 `ConfigModule` 创建；表格类部件通过 `onChanged` 回调把整份列表交回；预览是 `ConfigPreviewScene`。

**初学者提示**：页签内容是「每次 rebuild 全部重建」而不是「创建一次然后局部更新」。对这种规模的设置界面，重建更简单、更不容易出状态
bug；代价是频繁重建，所以只在文档切换或结构性变化时调用。

#### `designer/modules/config/ScreenLayoutEditor.cpp` — 画面布局与预设（617 行）

**它解决什么问题**：不同 STG 的屏幕构成不同（全屏游戏区、带右侧栏、PC-98 式底部信息栏）。编辑器要让创作者选预设或手调几何，并且始终能看出「当前画布到底多大」。

**关键内容**：

- 五个预设按钮（`LayoutPresetButton`，带缩略图）：全画布、东方经典（右侧栏）、东方宽屏、PC-98 经典（底部信息栏）、自定义。
- `applyPreset(presetId)` — 调 `vstg::data::applyScreenLayoutPreset()` 只改几何，保留颜色/标题/叠层等装饰设置。
- `rebuildGeometryGrid()` — 自定义几何网格：游戏区 x/y/宽高、侧栏可见性与矩形、侧栏颜色/纹理/标题、HUD 叠层画面、是否绘制侧栏
  HUD、是否显示外框。
- `mutate(mutator)` — 改布局 → `normalizePreset()`（重新检测是否恰好等于某个内置预设）→ 刷新按钮/信息/启用状态 →
  `onChanged(layout_)` 交给检查器写回文档。
- `effectivePresetIndex()` — 反检测：逐个把内置预设套到当前布局副本上，几何相同就认为匹配该预设。

```cpp
void ScreenLayoutEditor::normalizePreset()
{
    layout_.preset = "custom";
    for (int index = 0; index < PresetCustom; ++index)
    {
        GameScreenLayout candidate = layout_;
        vstg::data::applyScreenLayoutPreset(candidate, kPresetIds[index]);
        if (sameGeometry(candidate, layout_))
        {
            layout_.preset = kPresetIds[index];
            return;
        }
    }
}
```

**它和谁协作**：被 `ConfigInspector` 的「Screen Layout」页使用；几何计算与预设应用来自引擎数据层（
`vstg::data::applyScreenLayoutPreset`、`layoutMetrics`）；画布侧由 `ConfigPreviewScene` 按同一份布局绘制。

**初学者提示**：注意「编辑几何会自动变成 custom，但如果恰好等于某预设又能被识别回来」——这叫预设反检测。它让用户既能自由拖动，又不会永远丢掉预设名称。

#### `designer/modules/config/KeyBindingTable.cpp` + `KeyCaptureButton.cpp` — 按键编辑（223 + 122 行）

**它解决什么问题**：游戏需要可改键。按键值必须跨平台（不能存 Qt 的键枚举），所以统一用平台无关整数键码；界面上再把它显示成「W」「Esc」「Shift」这样的名字。

**关键内容**：`KeyBindingTable` 为每条绑定画一张卡片：动作下拉框（11
个运行时动作：shoot/bomb/focus/pause/up/down/left/right/skip/confirm/cancel）、主键捕获按钮、副键捕获按钮、删除按钮；
`resetToDefaults()` 恢复引擎默认绑定；`addBinding()` 会优先选一个当前没被占用的动作。`KeyCaptureButton` 是自绘的
`QPushButton`：左键进入捕获状态（文字变成「Press a key…」），按下可表示的键就发 `codeCaptured(code)`；右键清空该槽；失焦取消捕获。按下
Escape 且当前槽为空时才作为取消，否则 Esc 本身可以绑定为暂停键。

```cpp
if (event->key() == Qt::Key_Escape && code_ == 0)
{
    // Esc is a valid binding (pause); only use it to cancel an empty slot.
    endCapture();
    event->accept();
    return;
}
const int code = keyCodeFromQtKey(event->key());
```

**它和谁协作**：被 `ConfigInspector` 的输入页使用；键码与显示名由 `ConfigSupport.cpp` 的 `keyCodeName()` /
`keyCodeFromQtKey()` / `defaultKeyCodeForAction()` 提供；默认绑定列表由 `defaultKeyBindings()` 提供。

**初学者提示**：「捕获键盘输入的按钮」是 Qt 里常见的需求。这个实现的要点是：进入捕获后自己处理 `keyPressEvent` 并 `accept()`
，不把按键继续传给父窗口（否则会触发菜单快捷键）。

#### `designer/modules/config/ResolutionPresetTable.cpp` — 分辨率预设卡片（260 行）

**关键内容**：每张卡片可编辑预设标签（当前语言）、宽、高、「模拟高 DPI」勾选、上移/下移/删除；右上角「…」打开一个五语标签对话框（
`ConfigLocalizedTextEdit`）；`addPreset()` 插入 1280×720 并按面积排序；每次修改都通过 `onChanged` 交回完整列表。

**它和谁协作**：被 `ConfigInspector` 显示页使用；标签保存为 `LocalizedText`；`ConfigLocalizedTextEdit` 负责五语输入。
**初学者提示**：所有表格类部件都采用「内部持有一份副本，改动后发完整列表」的模式，让上层只需要一个 `applyEdit`，不用处理逐项事件。

#### `designer/modules/config/BgmStyleTable.cpp` — BGM 风格切换规则（284 行）

**它解决什么问题**：一场战斗里音乐要随状态变化（平静 → 战斗 → Boss → 符卡）。硬编码会失去灵活性，所以用一张「风格规则表」描述切换。

**关键内容**：每条规则一张卡片：风格 id（可编辑下拉，建议值 calm/battle/boss/spell）、曲目（下拉列出项目里所有音乐资产）、淡化
tick 数、优先级、需要满足的 flag；按优先级决定运行时选哪条规则；`musicTrackIds()` 从 `ContentDatabase` 收集音乐类资产 id。
**它和谁协作**：被音频页使用；与音频模块的 `styleTags` 互补——规则表是显式指定，标签是回退路径；`writeRuntimeSummary()`
会把规则连同曲目标题/路径写进摘要。 **初学者提示**：理解「优先级 + 条件 flag + 风格」三要素，就理解了运行时选曲的逻辑。

#### `designer/modules/config/ConfigPreviewScene.cpp` — 配置摘要板（532 行）

**它解决什么问题**：配置全是数字和 id，很难直观看出「游戏跑起来是什么样」。这个画布场景按真实布局画出游戏区、侧栏和摘要卡片，让创作者在运行游戏前做一次直觉检查。

**关键内容**：

- `logicalSize()` — 返回 `layoutMetrics(config_.layout)` 换算出的画布尺寸（没有配置时退回逻辑分辨率）。
- `draw()` — 先画棋盘格画布背景，再 `drawPlayfield()`（游戏区网格 + 摘要卡片：显示/缩放、音频、BGM 规则、按键、玩法、启动流程），侧栏可见时
  `drawSidebar()`（侧栏标题/纹理、示例 HUD、按键列表），最后 `drawChrome()` 画游戏区描边、PLAYFIELD/LAYOUT 标注和可选外框。
- 摘要文字用内置 ASCII 字体，id 与数字保持原样；本地化标签在画布上降级为英文，避免出现缺字方块。

```cpp
const ScreenLayoutMetrics layout =
        hasConfig_ ? vstg::data::layoutMetrics(config_.layout) : ScreenLayoutMetrics{};
const float width = static_cast<float>(std::max(1, layout.canvasWidth));
const float height = static_cast<float>(std::max(1, layout.canvasHeight));
```

**它和谁协作**：上游是 `ConfigModule::updatePreview()`；布局换算与侧栏信息来自数据层；它是「配置 → 可视化」的最后一环。

**初学者提示**：注意这里的 `draw()` 完全按「布局坐标」画，而画布会把它缩放到窗口；所以任何尺寸都以 `layoutMetrics()`
为准，不要在场景里读窗口尺寸，否则会缩放两次。

#### `designer/modules/config/ConfigSupport.cpp` 与 `ConfigLocalizedTextEdit.cpp`

`ConfigSupport.cpp` 是配置模块的「字典与默认值」：分辨率模式/难度/音频分类的本地化标签、11 个运行时动作 id
与标签、每个动作的默认键码（WASD + Z/X + Shift/Esc/Tab/Enter/Backspace）、键码显示名与 Qt 键码转换、方向键模式标签、
`activeGameConfig()`（清单优先，否则第一份）、`documentIdChoices()/documentIdIndex()`（下拉框加「 (none)」并保持 id 同步）、
`defaultKeyBindings()`（11 条默认绑定，顺序与项目生成器一致）。`ConfigLocalizedTextEdit.cpp` 是五语输入框，供配置标题和分辨率预设标签对话框使用。

**小结**：

- `GameConfig` 一份文档覆盖显示、音频、输入、玩法、启动、布局六组设置；它是唯一真相。
- 保存配置会同步 `Content/game.json` 的启动入口；「生成运行配置」额外写一份人类可读的 `runtime_summary.json`。
- 画布尺寸由屏幕布局决定，逻辑分辨率是游戏区大小，两者不要混淆。
- 键位用平台无关整数键码保存，`KeyCaptureButton` 负责捕获，默认绑定与项目生成器保持一致。
- 三个自定义表格（分辨率、BGM、按键）都采用「内部副本 + 整表回调」模式，布局编辑器用预设反检测保持体验。

### 6.29 模块注册与模块开发指南

本章导读：前面几节分别讲了 story、character、background、audio、fonts、config 六个模块，但你可能会问：这些模块是谁创建、谁排序、谁把项目树的点击路由给它们？答案是框架里的
`EditorModule` 接口 + `ModuleRegistry` 注册表，而 `BuiltinModules.cpp` 是唯一把十个模块「装进去」的地方。本节第二部分则逐条解释仓库里的模块开发指南
`MODULE_GUIDE.md`：如果你要写第十一个模块，需要遵守哪些约定。

| 文件                                           | 行数 | 作用                                                               |
|------------------------------------------------|------|--------------------------------------------------------------------|
| `designer/modules/BuiltinModules.cpp`          | 35   | 十个内置模块的唯一装配点：工厂函数 → `ModuleRegistry::addModule()` |
| `designer/framework/module/BuiltinModules.hpp` | 11   | 声明 `registerBuiltinModulesImpl()`，让框架不依赖具体模块          |
| `designer/framework/module/EditorModule.hpp`   | 141  | 模块接口与 `EditorContext` 服务包                                  |
| `designer/framework/module/ModuleRegistry.hpp` | 73   | 注册、排序、文档路由、全局保存与语言切换的接口                     |
| `designer/framework/module/ModuleRegistry.cpp` | 118  | 上述接口的实现（含 `initializeAll` 的排序）                        |
| `designer/MODULE_GUIDE.md`                     | 240  | 模块作者必须遵守的合同：接口、画布、数据、i18n、快捷键、构建、质量 |

#### `designer/modules/BuiltinModules.cpp` — 十个模块的唯一装配点（35 行）

**它解决什么问题**：如果框架头文件里 `#include` 每个具体模块，那么「加一个编辑器」就得改框架，框架和功能会互相依赖。这个文件把「谁有哪些模块」收进一个普通函数，框架只声明函数、不关心模块类型。

**关键内容**：

- 包含十个模块头文件：stage、danmaku、bullet、screens、story、character、background、audio、fonts、config。
- 定义 `registerBuiltinModulesImpl(ModuleRegistry &registry)`：依次调用各模块的工厂函数 `createStageModule()`、
  `createDanmakuModule()`……把返回的 `std::unique_ptr<EditorModule>` 移交给 `registry.addModule()`。
- 对应声明在 `designer/framework/module/BuiltinModules.hpp`；`ModuleRegistry::registerBuiltinModules()` 内部调用它。
- 注册顺序的注释说明「与工具栏顺序一致」，但真正决定显示顺序的是 `EditorModule::order()`——`ModuleRegistry::initializeAll()`
  会按 `order()` 升序排序，`order()` 相同时按 `id()` 字典序。

```cpp
if (auto module = createStoryModule()) registry.addModule(std::move(module));
if (auto module = createCharacterModule()) registry.addModule(std::move(module));
...
if (auto module = createConfigModule()) registry.addModule(std::move(module));
```

**工作流程**：应用启动 → `ModuleRegistry::registerBuiltinModules()` → `registerBuiltinModulesImpl()` → 各工厂
`make_unique<XxxModule>()` → `addModule()` 存起来并发 `moduleAdded` 信号（主窗口据此构建模块切换器）→
`initializeAll(context)` 按 `order()` 排序并逐个 `initialize(context)`。

**它和谁协作**：上接 `framework/module/ModuleRegistry.hpp` 与 `EditorModule.hpp`，下接每个模块头文件暴露的
`createXxxModule()` 工厂。 **初学者提示**：这是「依赖倒置」在本项目里最直观的体现：框架定义接口，模块实现接口，装配代码放在模块这一侧；所以新模块不需要修改任何框架文件。

#### `designer/framework/module/EditorModule.hpp` 与 `ModuleRegistry` — 模块必须遵守的契约

`EditorModule` 是一个纯虚基类，它规定一个功能编辑器至少要提供：

| 类别      | 接口                                                                                             | 含义                                                                                  |
|-----------|--------------------------------------------------------------------------------------------------|---------------------------------------------------------------------------------------|
| 身份      | `id()`、`titleKey()`、`iconText()`、`order()`                                                    | id 用于路由与设置；`titleKey` 是 i18n 键；`iconText` 是切换器短标签；`order` 决定顺序 |
| 生命周期  | `initialize(EditorContext&)`、`shutdown()`、`retranslate()`                                      | 初始化一次、关闭时释放资源、语言切换时重刷所有可见文本                                |
| 文档路由  | `documentTypes()`、`openDocument(type, id)`                                                      | 声明自己编辑哪些文档类型；接收打开请求                                                |
| 停靠面板  | `inspectorWidget()`、`timelineWidget()`、`extraPanelWidget()` + 三个标题键                       | 返回模块自有的控件，主窗口负责 reparent                                               |
| 动作      | `moduleActions()`                                                                                | 返回 `QAction*` 列表，外壳放到 Tools 菜单                                             |
| 画布      | `previewScene()`                                                                                 | 返回 `PreviewScene*`，由唯一的 Vulkan 画布驱动                                        |
| 激活/项目 | `onActivated()`、`onDeactivated()`、`onProjectOpened()`、`onProjectClosed()`、`onProjectSaved()` | 状态钩子                                                                              |
| 脏状态    | `hasUnsavedChanges()`、`saveCurrentDocument()`、`currentDocumentName()`                          | 支撑 File > Save / Save All / 关闭确认                                                |

`EditorContext` 是一个服务包：`window`、`project`、`assets`、`canvas`、`documents`、`shortcuts`、`i18n`、`settings`、`theme`、
`modules`、`builder`、`validation`，外加 `status`、`error`、`executeAction` 三个回调。模块通过受保护的 `context()`
访问它，不自己去找全局单例。

`ModuleRegistry` 是注册表和调度器：`addModule()` 收集模块；`initializeAll()` 排序并初始化；`shutdownAll()` 逆序关闭；
`moduleForDocument(type)` 找到文档的归属模块；`openDocument(type, id)` 完成「项目树点击 → 正确编辑器」的路由；
`hasUnsavedChanges()/saveAll()` 支撑全局保存；`retranslateAll()` 在语言切换时统一调用各模块；`setActiveModule()` 维护当前激活模块。

**初学者提示**：读完这张表，再回看本部分六个模块的 `.hpp`，你会发现它们都只是在填这张表的空格——`order()`、`documentTypes()`、
`inspectorWidget()`、`saveCurrentDocument()` 这些函数的名字在每个模块里重复出现，正是接口在起作用。

#### `designer/MODULE_GUIDE.md` — 模块开发指南（240 行）

**它解决什么问题**：模块不止一个，如果没有统一约定，十个编辑器会写出十种风格。这份指南就是「模块作者和框架之间的合同」，覆盖接口、画布、数据、国际化、快捷键、构建与质量要求。

**关键内容**（按指南自己的章节）：

1. **模块是什么**：每个功能编辑器是一个 `EditorModule`
   子类；文件开头列出十个模块各自负责的内容（stage、danmaku、screens、story、character、background、audio、fonts、config、bullet）。
2. **必须实现的接口**：给出一段完整的类骨架（`id/titleKey/iconText/order`、`initialize`、`retranslate`、`documentTypes`、
   `openDocument`、三个停靠控件、动作、预览、生命周期、脏状态），并规定：`initialize()` 在主窗口存在后只跑一次；停靠控件是模块自有的，只创建一次、不删除、由主窗口负责
   reparent，创建时以 `context.window` 为父；`retranslate()` 每次语言切换都要重建全部可见文本；`openDocument()`
   必须把文档载入编辑状态、复位预览并返回 true；编辑时要 `markDirty`；工厂函数 `createXxxModule()` 声明在模块头文件里，由
   `BuiltinModules.cpp` 统一接线。
3. **预览场景与唯一画布**：Designer 只有一个 Vulkan 渲染表面；模块不能自建窗口/表面/渲染器，而要实现 `PreviewScene`
   ，把绘制委托给引擎的预览类。`seek(tick)` 必须是确定性的；`logicalSize()` 返回作者设定的逻辑分辨率；文档结构变化后要
   `refreshProject()`；所有绘制只能发生在画布帧内，绝不能在控件的 `paintEvent` 里调用 `Renderer2D`。
4. **数据与持久化**：引擎 `ContentDatabase`（由 `Project` 持有）是唯一真相，从 `<project>/Content/**/*.json` 加载；用
   `findXxx(id)` 取可变文档；编辑后 `markDirty`；保存用 `saveContentDocument()`；新建/删除用 `createContentDocument()` /
   `deleteContentDocument()`；引用信息用 `assets->usagesOf()`；结构变化后 `refreshProject()`；撤销用 `QUndoStack` +
   快照命令模板，连续拖拽要合并成一步。
5. **国际化规则**：所有可见字符串走 `context.i18n->tr("key", "English fallback")`；键名格式 `<module>.<area>.<name>`；不翻译内容
   id、文件名和 JSON 键；`retranslate()` 至少覆盖停靠标题、标签、按钮、下拉项、表头、工具提示、动作文本；支持
   en、zh-CN、zh-TW、ja、ko 五个语言。
6. **快捷键 / 动作**：用 `context.shortcuts->defineAction(id, category, titleKey, 默认键, 描述键)` 定义，用
   `ensureAction(id, this)` 取回 `QAction` 再连接；模块命令用 `tools` 分类；动作通过 `moduleActions()` 返回；不要自己在控件里硬编码快捷键。
7. **可复用控件**：优先用 `framework/widgets/PropertyGrid.hpp`（分节属性表）、`TimelineWidget` + `TimelineModel`（多轨时间轴）、
   `ColorButton`、`Vector2Edit`；如果某控件还没落地，就先用普通 Qt 布局，之后再切换。
8. **构建与验证**：给出 superproject 的 CMake + Ninja 命令、构建产物运行方式，以及 `QT_QPA_PLATFORM=offscreen` 无头冒烟测试提示；构建是
   CMake glob 的，新增 `.cpp` 会被自动拾取（旧版 Ninja 需要重跑 cmake）；并给出「用编译数据库单文件语法检查」的办法。
9. **质量要求**：C++17、Qt 6.12 Widgets、控制流不用异常、不裸 `new`（必须给父对象）、编译器警告要干净；编辑器必须是 **能用的**
   而不是壳子：选文档要填充检查器与画布、编辑要经 ContentDatabase 持久化、项目重载后模块要能存活；要处理「没有项目」「文档不存在」「引用无效」三种状态而不崩溃，并且结构变化后要按
   id 重新取文档，不能留悬空指针；一个文件一个控件类、单文件尽量不超过约 800 行。

**工作流程**（指南建议的模块开发顺序）：

1. 在 `designer/modules/<name>/` 下新建 `XxxModule.hpp/.cpp`，实现 `EditorModule` 并导出 `createXxxModule()`。
2. 写检查器控件（优先 `PropertyGrid`），按「编辑 → 改文档 → `markDirty` → 发信号」的模式接好。
3. 实现 `PreviewScene`：`onAttached` 取服务、`logicalSize` 返回作者分辨率、`draw` 委托引擎、`seek/advance` 确定性地驱动时间。
4. 用 `ShortcutManager` 定义动作并接入 `moduleActions()`。
5. 实现 `openDocument` / `saveCurrentDocument` / `hasUnsavedChanges` / `currentDocumentName`。
6. 在 `BuiltinModules.cpp` 加一行注册（指南里说明该文件由负责人接线，模块作者不直接改）。
7. 用指南给的命令构建并跑无头冒烟测试，最后检查 i18n 回退字符串是否完备。

**它和谁协作**：指南约束的正是本部分六个模块的实现方式——`StoryModule` 的 `defineActions()` 对应第 6 条，
`CharacterPreviewScene` 的自绘对应第 3 条，各检查器的 `applyEdit()` 对应第 4 条，`retranslate()` 对应第 5
条。把指南和本部分任意一个模块对照阅读，能同时理解「规范」和「规范如何落地」。

**初学者提示**：最好的学习路径是反着用这份指南：先读一个模块（比如本节的 `background`
，它最小最完整），再回来逐条对照指南，看每一条规定对应代码里的哪个位置。之后再读指南第 4、5 条，会发现「单一真相」「id
不翻译」这些原则贯穿整个 Designer。

**小结**：

- `BuiltinModules.cpp` 是十个模块的唯一装配点：工厂函数 → `ModuleRegistry::addModule()` → 框架按 `order()` 排序并初始化。
- `EditorModule` 定义模块必须实现的八类接口，`EditorContext` 提供服务包，模块通过 `context()` 访问。
- `ModuleRegistry` 负责注册、排序、文档路由、全局保存、语言切换与激活模块。
- `MODULE_GUIDE.md` 是模块作者的合同：接口、唯一画布、持久化、i18n、快捷键、构建与质量要求。
- 本部分六个模块都按同一套模式实现：模块持有状态、控件发信号、检查器统一 `applyEdit`、预览只读文档值、错误只用状态字符串报告。

### 6.30 `designer/tests`：给框架上保险的单元测试

**本章导读**：这一节回答两个问题：没有第三方测试框架的项目怎样自己写测试，以及这 10 个测试文件各自保护什么行为。读完你应该能给自己的改动补上一个测试。

`designer/tests` 共 10 个文件、66 个 `TEST(...)` 用例，不启动窗口、不访问网络、不依赖计时器。测试目标 `vstg_designer_tests` 由
`designer/CMakeLists.txt` 单独构建，只链接它需要的少数框架源文件，并通过 `add_test()` 注册给 `ctest`。

| 文件                     | 行数 | 作用                                           |
|--------------------------|------|------------------------------------------------|
| `TestHarness.hpp`        | 211  | 零依赖测试框架：`TEST` 宏、断言、注册表声明    |
| `TestMain.cpp`           | 261  | 测试进程入口：隔离环境、运行全部用例、汇总报告 |
| `TestCanvasGeometry.cpp` | 133  | 画布内容缩放与时间轴播放头（5 个用例）         |
| `TestExpression.cpp`     | 754  | 数学表达式解释器（15 个用例）                  |
| `TestI18n.cpp`           | 713  | 语言管理器与 5 个翻译目录（10 个用例）         |
| `TestShortcuts.cpp`      | 495  | 快捷键管理器（11 个用例）                      |
| `TestSettings.cpp`       | 462  | 编辑器设置持久化（10 个用例）                  |
| `TestTheme.cpp`          | 230  | 主题与 QPalette（6 个用例）                    |
| `TestProjectFolder.cpp`  | 151  | 删除项目文件夹的安全契约（6 个用例）           |
| `TestMarkdown.cpp`       | 77   | 帮助手册的 Markdown 锚点（3 个用例）           |

#### `TestHarness.hpp` — 极简测试框架（211 行）

**它解决什么问题**：仓库没有引入 Catch2、GoogleTest，而 Qt 测试又需要注册用例、比较值、输出 `文件:行号`、决定退出码。这个 211
行的头文件做完了这几件事，没有额外依赖。

**关键内容**：

- `TestCase`（名字 + 函数指针）与 `Registrar` — `TEST(name)` 展开后产生一个静态 `Registrar` 对象，`main()` 之前就完成注册；
  `registry()` 返回函数内静态 `std::vector<TestCase>&`，保证跨翻译单元只有一份。
- `EXPECT` 系列（`EXPECT`、`EXPECT_TRUE/FALSE`、`EXPECT_EQ/NE/NEAR`）记录失败后继续执行；`CHECK` 系列记录失败并立即 `return`
  ，用于后续检查依赖此步成立的场合。
- `WARN` — 记录"已知框架缺陷"，普通模式只打印，`VSTG_DESIGNER_TESTS_STRICT=1` 时升级为失败；`NOTE` — 只打印信息，永不算失败。
- `describe()` — 把 `QString`、`QStringList`、`QJsonObject`、`QJsonArray`、布尔、枚举、算术类型渲染成可读文本，其余类型退化为
  `"<value>"`，保证不会因打印而编译失败。
- `checkCondition()`、`checkNear()` 只在头文件声明，实现放在 `TestMain.cpp`，让断言逻辑与运行器状态集中。

**工作流程**：`TEST` 宏同时定义函数和注册对象：

```cpp
#define TEST(name) \
    static void VSTG_TEST_DETAIL_CONCAT(vstgTest_, name)(); \
    [[maybe_unused]] static const ::vstg_test::Registrar \
        VSTG_TEST_DETAIL_CONCAT(vstgTestRegistrar_, name)(#name, &VSTG_TEST_DETAIL_CONCAT(vstgTest_, name)); \
    static void VSTG_TEST_DETAIL_CONCAT(vstgTest_, name)()
```

（`VSTG_TEST_DETAIL_CONCAT` 是两层 `##` 拼接宏，只为把标识符拼成合法函数名。）断言路径是：`EXPECT` →
`checkCondition(__FILE__, __LINE__, ...)` → 失败时 `recordFailure()` → 用例结束时由 `endTest()` 汇总。

**它和谁协作**：每个测试 `.cpp` 都包含它；声明的函数由 `TestMain.cpp` 实现；`tests/*.cpp` 整体被编进测试目标。

**初学者提示**：这是学习 C++ 宏、静态初始化和模板的好样本；`CHECK` 里 `do { ... } while (false)` 的惯用法让宏能安全地放在
`if` 语句中。

#### `TestMain.cpp` — 测试进程入口与运行器（261 行）

**它解决什么问题**：被测类需要真实的 `QApplication`（`QAction`、`QPalette`、`QStyle`
都依赖它），但测试机可能没有显示器；设置测试会读写配置文件，绝不能覆盖开发者本机的真实设置；并行跑两次测试也不能互相干扰。

**关键内容**：

- `main()` — 设置无头环境、创建 `QApplication`、跑用例、汇总、清理、返回退出码。
- `State` — 进程内全局状态：失败列表、警告列表、断言计数、严格模式标记。
- `recordFailure/recordWarning/recordNote` — 三种记录；严格模式下 `recordWarning` 转成带 `[known framework defect]`前缀的失败。
- `checkCondition/checkNear` — 断言实现，`checkNear` 用绝对误差比较浮点。
- `matchesFilters()` — 命令行参数作为子串过滤器，例如 `vstg_designer_tests expression i18n`。

**工作流程**：隔离必须在任何 Qt 平台代码之前完成：

```cpp
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication::setOrganizationName(QStringLiteral("VSTG"));
    QCoreApplication::setApplicationName(
        QStringLiteral("VulkanSTG_Designer_Tests_%1").arg(QCoreApplication::applicationPid()));
    QStandardPaths::setTestModeEnabled(true);
    QApplication application(argc, argv);
```

1. 强制离屏平台；设置组织名和"带进程号"的应用名，开启 `QStandardPaths` 测试模式，配置落到系统临时目录的 `qttest` 子目录。
2. 用 `settingsPath.contains("qttest")` 检查隔离是否生效；没生效就打印警告，写磁盘的测试会拒绝运行。读取
   `VSTG_DESIGNER_TESTS_STRICT`，删除上次异常退出的残留设置文件。
3. 逐用例执行：打印 `[ RUN ]`，用 `try/catch` 包住 `std::exception` 与 `...`，再 `endTest()` 汇总。
4. 打印 `[ SUMMARY ]`/`[ RESULT ]`，删除设置文件与目录，返回 `0`（全过）、`1`（有失败）或 `2`（过滤器没匹配到用例，避免 CI
   空跑被误判为通过）。

**它和谁协作**：`TestSettings.cpp`、`TestShortcuts.cpp` 依赖它的路径隔离与清理；`designer/CMakeLists.txt` 用 `add_test()`
注册这个可执行文件。

**初学者提示**：`setApplicationName()` 和 `setTestModeEnabled()` 必须在 `QApplication` 构造前调用，否则 Qt
已缓存旧值——这是典型的"顺序敏感"Qt 代码。

#### `TestCanvasGeometry.cpp` — 画布缩放与时间轴播放头（133 行，5 个用例）

**它解决什么问题**：预览画布要模拟玩家分辨率：1280×720 布局在 1920×1080 下必须放大 1.5
倍填满画面，不能缩在左上角；时间轴播放头需要"tick 之间"的连续位置，播起来才不卡顿。

**关键内容**：`computeContentTransform()`（`framework/canvas/CanvasGeometry.hpp`）输入内容尺寸、帧尺寸和缩放模式（
`ContentScaling` 的 `Letterbox`/`Stretch`/`IntegerScale`），返回 `scale`/`offset`；`TimelineModel`/`TimelineWidget`
负责轨道、总长度和播放头。

5 个用例锁住：无模拟分辨率时恒等变换；1280×720 → 1920×1080 缩放 1.5 且角点对齐；4:3 帧里 16:9 内容按 0.75 缩放并垂直居中（偏移
90）；`Stretch` 与 `IntegerScale`（向上取整为 1 倍、向下保留 0.75）；播放头的亚 tick 小数、越界钳制和末端精确值。

```cpp
    view.setPlayhead(120, 0.5);
    EXPECT_EQ(120, view.playhead());
    EXPECT_NEAR(120.5, view.playheadPosition(), 1e-9);
```

`playhead()` 是整数 tick，`playheadPosition()` 是带小数的连续位置。

**它和谁协作**：包含 `framework/canvas/CanvasGeometry.hpp` 与 `framework/widgets` 的两个时间轴头文件；测试目标只额外编译
`TimelineWidget.cpp`，不需要 Vulkan。

**初学者提示**：`1e-6`、`1e-9` 这类容差（epsilon）是浮点比较的标准做法，不要用 `==` 比较浮点数。

#### `TestExpression.cpp` — 数学表达式解释器（754 行，15 个用例）

**它解决什么问题**：弹幕轨迹、曲线编辑器、屏幕动画都可以写"数学表达式"，它们要能被解释执行、翻译成 C++、还能从 LaTeX
转换。这个文件是全项目最大的测试，也是解释器行为的活文档。

**关键内容**：`Expression` 提供 `compile(source, &error)`、`compileLatex()`、`valid()/error()`、`at(t)`/`evaluate(ctx)`、
`toCpp()`、`variables()`；`EvalContext` 提供 `t`、`tick`、`speed` 等变量值。文件开头的 `expectValueAt`/`expectInvalidAt`/
`expectLatexLoweringAt`/`expectLatexValueAt` 被包装成 `EXPECT_VALUE`、`EXPECT_INVALID`、`EXPECT_LATEX` 等宏，让 15
个用例几乎每行一条断言。

测试分组：常量与数字格式（含 `^` 右结合、一元负号优先级）、算术优先级、比较与逻辑、三目与 `if()`、函数库（26 个）、变量与上下文、非法输入、LaTeX
转换/编译/不支持的写法、C++ 输出、拷贝/移动语义、自检与反射、非有限值与除零。

已知缺陷被记成 `WARN` 而不是直接失败，这样整套测试还能继续跑：

```cpp
    const Expression modulo = Expression::compile("t % 2");
    CHECK(modulo.valid());
    if (modulo.toCpp().find("fmod") == std::string::npos)
    {
        WARN("toCpp() emits the raw '%' operator for double operands (invalid C++): '" + modulo.toCpp() + "'");
    }
```

除零与非有限值有明确定义，避免 NaN 泄漏进画布预览：

```cpp
    EXPECT_VALUE("1 / 0", 0.0);
    EXPECT_VALUE("0 / 0", 0.0);
    EXPECT_VALUE("exp(1000)", 0.0);
```

`expression_self_test_and_reflection` 还锁住对外接口：`knownVariables()` 恰好 13 个、`knownFunctions()` 恰好 26 个、
`selfTest()` 必须返回空字符串。

**它和谁协作**：包含 `framework/mathexpr/Expression.hpp`，测试目标显式编译 `Expression.cpp`；`WARN` 的升级由 `TestMain.cpp`
的严格模式控制。

**初学者提示**：先读开头的辅助函数和宏，再看用例——后面 700 行几乎是表格化的数据。

#### `TestI18n.cpp` — 语言管理器与翻译目录（713 行，10 个用例）

**它解决什么问题**：界面要支持 5 种语言，翻译数据放在 JSON 目录里。这个文件同时保护两件事：`LanguageManager` 的 API
行为，以及目录文件本身的结构质量（键是否齐全、有没有空翻译、`%1` 占位符有没有被改坏）。

**关键内容**：

- `Catalog`/`loadCatalog()` — 读取一个目录文件，最多重试 3 次、每次间隔 25 毫秒，因为翻译文件可能正被生成脚本重写，一次读坏不能算失败。
- `countTopLevelKeyLines()` — 数"以两个空格加引号开头的行"，用来发现重复键（`QJsonDocument` 会静默保留最后一个同名键）。
- `formatTokens()` — 用正则 `%[0-9]` 找出编号占位符；`identityKeys()`/`catalogOnlyKeys()`
  把英文目录的键分成"值等于键"和"目录专用键"。

10 个用例分两层。API 层：`availableLanguages()` 固定返回 `en, zh-CN, zh-TW, ja, ko`；`setLocale()` 会规范化输入并发出信号；
`translate()` 的查找顺序是活动语言 → 英文 → 已填写的任意值。文件层：5
个目录都存在、每个值都是字符串、没有空值、键集合覆盖英文源文本键、编号占位符序列与英文一致、非英文目录不允许清空翻译值。另有一个约定：模块标题不用手写
`module.stage.title` 键，而用英文标签（`Stage Editor`）作为键反查目录，测试验证这条路径，对手写键缺失只记 `NOTE`。

```cpp
        for (int attempt = 0; attempt < 3; ++attempt)
        {
            catalog = Catalog{};
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly)) { catalog.error = ...; }
            ...
            if (attempt < 2) QThread::msleep(25);
        }
```

**它和谁协作**：包含 `framework/i18n/LanguageManager.hpp`，依赖编译定义 `VSTG_DESIGNER_I18N_DIR` 直接读源码目录下的 5 个
JSON；应用里 `LanguageManager` 读的是 `:/i18n/<code>.json` 资源。

**初学者提示**：这个文件演示了"测试不只测代码，也测数据"；先读开头的辅助函数，再读 API 用例，最后读目录用例。

#### `TestShortcuts.cpp` — 快捷键管理器（495 行，11 个用例）

**它解决什么问题**：快捷键是"命令 id → 默认按键 → 用户自定义 → 冲突检查 → 持久化"的一条链，任何一环坏了都可能让 Ctrl+S
触发别的动作。

**关键内容**：`Fixture` 组合 `EditorSettings` + `LanguageManager` + 已注册标准动作的 `ShortcutManager`；
`SettingsFileGuard` 在构造/析构时删除设置文件；`portable()` 用 `QKeySequence::PortableText` 比较按键，避免 macOS 的 Cmd 与
Windows 的 Ctrl 差异让断言失效。

11 个用例覆盖：54 个标准动作的注册与分类（`file` 8、`edit` 9、`view` 13、`playback` 7、`project` 9、`tools` 5、`help` 3）；
`ensureAction()` 按需创建且幂等；显示文本与主按键；`setShortcut()` 应用并持久化；冲突时拒绝且保留旧绑定；`clearShortcuts()`/
`resetAction()`/`resetAll()`；自定义动作；从设置加载的往返；手改设置后仍能发现冲突；未知动作 id。

```cpp
    EXPECT_EQ(defaultsOf(QStringLiteral("file.save")), QStringList{QStringLiteral("Ctrl+S")});
    EXPECT_EQ(defaultsOf(QStringLiteral("tools.shortcutEditor")),
              QStringList{QStringLiteral("Ctrl+K, Ctrl+S")});
```

第二行是"多段快捷键"约定：先 Ctrl+K 再 Ctrl+S，被存成一个可移植序列字符串。

**它和谁协作**：包含 `ShortcutManager.hpp`、`EditorSettings.hpp`、`LanguageManager.hpp`；测试目标显式编译前两个的 `.cpp`。

**初学者提示**：`portable()` 是理解"同一按键在不同系统上名字不同"的钥匙；`QStringLiteral` 用来避免运行时构造字符串。

#### `TestSettings.cpp` — 设置持久化（462 行，10 个用例）

**它解决什么问题**：语言、主题、画布选项、构建预设、最近项目列表要保存成 JSON
并在下次启动恢复。这个文件验证默认值、内存读写、磁盘往返、向前兼容和"恢复默认值"。

**关键内容**：`SettingsFileGuard`（RAII 删文件）、`writeSettingsFile()`/`readSettingsFile()`（构造半截配置、检查落盘结构）、
`makeRecentPaths()`。10 个用例：无文件时的默认值；setter/getter 全覆盖；最近项目去重且上限 12 条；模块状态与快捷键覆盖；
`changed` 信号（相同值不重复发）；保存/加载往返；加载合并默认值并保留未知字段；非法 JSON 被忽略；"干净"实例不写文件（重新加载后保存不改修改时间）；
`restoreDefaults()`。

```cpp
    EditorSettings settings;
    settings.load();
    EXPECT_EQ(settings.language(), QStringLiteral("ja"));
    EXPECT_TRUE(settings.canvasGrid());
    EXPECT_EQ(settings.theme(), QStringLiteral("dark"));
```

最后一行对应"部分文件只覆盖它提到的键"：语言来自文件，主题回落到默认的 `dark`。保存文件根节点是 `designer` 对象，下面分
`general`、`canvas`、`build` 等组；`restoreDefaults()` 只重置偏好，语言和最近项目属于用户数据会保留。

**它和谁协作**：包含 `EditorSettings.hpp`；路径隔离来自 `TestMain.cpp`；`TestShortcuts.cpp` 复用同样的守卫模式。

**初学者提示**：`SettingsFileGuard` 是 RAII 的典型用法——把清理写进析构函数，中途断言失败也不会漏删文件。

#### `TestTheme.cpp` — 主题与系统调色板（230 行，6 个用例）

**它解决什么问题**：编辑器有深色/浅色两套主题，每套提供 17 个语义颜色角色。自定义绘制控件直接读角色，标准控件通过 `QPalette`
读系统调色板；测试保证两套主题完整、可区分，并正确安装进 `QApplication`。

**关键内容**：`kRoles` 列出 17 个 `ThemeColorRole`，每个用例都确认它们都是合法 `QColor`。6 个用例：默认 `dark`
，窗口亮度落在"既非纯黑也非浅色"的区间，不同角色颜色互不相同；切换主题发出一次 `themeChanged` 且 `QPalette::Window`跟随；未知名字（
`neon`、空串、大小写不符的 `Light`）回落到深色；`QPalette::Window/Base/WindowText/Highlight/Button` 分别对应
`Window/Surface/Text/Accent/SurfaceAlt`；`withAlpha()` 只改透明度不改 RGB；应用主题后样式是 `fusion`，重复应用仍发信号。

```cpp
    EXPECT_EQ(palette.color(QPalette::Window).name(),
              theme.color(ThemeColorRole::Window).name());
    EXPECT_EQ(palette.color(QPalette::Base).name(),
              theme.color(ThemeColorRole::Surface).name());
```

`name()` 返回 `#rrggbb` 字符串，比较它等于比较颜色值。

**它和谁协作**：包含 `ThemeManager.hpp`，测试目标显式编译 `ThemeManager.cpp`；`ThemeManager` 应用主题时加载
`:/themes/<name>.qss`，所以它和 6.31 的主题文件是同一套东西的两面。

**初学者提示**：`QPalette` 是 Qt 的"系统颜色表"；自定义控件应读 `ThemeManager` 的角色，标准控件自动跟随 `QPalette`
，测试同时验证两条路径以避免漂移。

#### `TestMarkdown.cpp` — 帮助手册的 Markdown 渲染（77 行，3 个用例）

**它解决什么问题**：帮助中心要渲染 `docs/OPERATION_MANUAL.md` 并按标题生成可点击目录。目录链接是作者手写的 `](#1-产品简介)`
形式，所以"标题 → 锚点"规则必须和 GitHub 一致，否则点了没反应。

**关键内容**：`slugify()` 把标题变成锚点（`1. 产品简介` → `1-产品简介`，`8.1 关卡编辑器 Stage` → `81-关卡编辑器-stage`，
`Getting Started!` → `getting-started`）；`render()` 返回 `MarkdownDocument`，含 `headings`、`plainTitle`、`html`。3 个用例：四条
slug 规则；重复标题自动加 `-1` 后缀、围栏代码块里的 `#` 不当标题；手册存在时扫描所有 `](#...)` 链接并要求每个目标都有对应
`<a name="...">`（手册不存在只记 `NOTE` 并跳过）。

```cpp
    EXPECT_EQ(QStringLiteral("1-产品简介"), slugify(QStringLiteral("1. 产品简介")));
    EXPECT_EQ(QStringLiteral("81-关卡编辑器-stage"), slugify(QStringLiteral("8.1 关卡编辑器 Stage")));
```

**它和谁协作**：包含 `app/dialogs/MarkdownDocument.hpp`，测试目标显式编译 `MarkdownDocument.cpp`；手册路径由编译定义
`VSTG_DESIGNER_SOURCE_DIR` + `../docs/OPERATION_MANUAL.md` 拼出。

**初学者提示**：这是"测试依赖真实文档"的例子——改完帮助文档记得跑一遍，坏链会被提前发现。

#### `TestProjectFolder.cpp` — 删除项目文件夹的安全契约（151 行，6 个用例）

**它解决什么问题**：启动器的 "Delete Project" 是整个 Designer 里唯一递归删除用户目录的代码路径，删错就是数据灾难，所以测试把它当安全契约验证：能删的删干净，不该删的必须拒绝。

**关键内容**：`writeFile()`/`makeProjectTree()` 在 `QTemporaryDir` 里造一个迷你项目（清单、嵌套内容、`.git/config`、
`.DS_Store`、`vendor/`、空的 `Builds/debug/bin`）。6
个用例：删除成功且父目录还在；传清单路径或带尾部斜杠的路径都能删；已经不存在算成功（清理过期最近项目）；没有清单的普通文件夹绝不删；符号链接根被拒绝（仅非
Windows 编译）；文件系统根、用户主目录、当前工作目录一律拒绝。

```cpp
    QString error;
    EXPECT_FALSE(vstg::designer::deleteProjectFolder(folder, &error));
    EXPECT_FALSE(error.isEmpty());
    // A folder without project.vstg.json is never removed.
    EXPECT_TRUE(QFileInfo::exists(folder + QStringLiteral("/notes.txt")));
```

**它和谁协作**：包含 `framework/project/ProjectFolder.hpp`，测试目标显式编译 `ProjectFolder.cpp`；启动器的删除按钮调用同一个函数。

**初学者提示**：`QTemporaryDir` 是碰文件系统测试的标准工具；`#ifndef Q_OS_WIN` 演示平台相关测试的写法。

#### 测试目标是怎么搭起来的

测试不是 Designer 的默认构建产物，而是由选项 `VSTG_DESIGNER_BUILD_TESTS`（默认 `ON`）控制的独立可执行文件：
`designer/CMakeLists.txt` 用 `file(GLOB ... tests/*.cpp)` 收集测试源并 `qt_add_executable(vstg_designer_tests ...)`
，目标只链接被测的少数 `.cpp` 与 `Qt6::Core/Gui/Widgets`，再通过 `add_test()` 注册给 `ctest`（可
`ctest -R vstg_designer_tests` 单独运行）。两个编译定义把源码路径告诉测试：`VSTG_DESIGNER_SOURCE_DIR` 与
`VSTG_DESIGNER_I18N_DIR`。代价是新增被测文件时要手动加进目标列表。

**小结 / Recap**：

- `TestHarness.hpp` + `TestMain.cpp` 用约 470 行实现零依赖测试框架：静态注册、`EXPECT`/`CHECK` 两种失败语义、`WARN`/`NOTE`
  两种非失败记录。
- 运行环境用离屏平台、`QStandardPaths` 测试模式和带进程号的应用名隔离，不会碰真实用户配置。
- 10 个测试文件共 66 个用例，覆盖画布几何、表达式、翻译目录、快捷键、设置、主题、Markdown 和删除文件夹。
- 测试同时验证"代码"和"数据"：翻译目录结构、帮助手册锚点、默认配置都在范围内。
- 已知缺陷记 `WARN`，可用 `VSTG_DESIGNER_TESTS_STRICT=1` 全部升级为失败；测试目标不是默认应用产物。

### 6.31 `designer/resources`：翻译目录、主题样式与应用图标

**本章导读**：`designer/resources` 不是代码，却决定了应用"长什么样、说什么话"。这一节解释 5 个翻译目录的键值结构、深色/浅色两套
QSS 的分工，以及 Windows 可执行文件图标是怎么嵌进去的。

这个目录里有 8 个非图标文件（1 个 Windows 资源脚本、5 个翻译目录、2 个主题）再加一组图标。其中 5 个目录、2 个 QSS 和 13 个图标由
`designer/CMakeLists.txt` 的 `qt_add_resources()` 编译进可执行文件，运行时通过 `:/` 开头的虚拟路径读取（如`:/i18n/en.json`
）；好处是分发只需一个二进制文件，代价是改完翻译或样式必须重新构建。

| 文件                                  | 行数 / 数量                                    | 作用                                         |
|---------------------------------------|------------------------------------------------|----------------------------------------------|
| `designer/resources/app.rc.in`        | 7                                              | Windows 图标资源脚本模板，配置期填入绝对路径 |
| `designer/resources/i18n/en.json`     | 1289 行（1287 条）                             | 英文源目录，键和值相同（恒等映射）           |
| `designer/resources/i18n/zh-CN.json`  | 1289 行（1287 条）                             | 简体中文翻译                                 |
| `designer/resources/i18n/zh-TW.json`  | 1289 行（1287 条）                             | 繁体中文翻译                                 |
| `designer/resources/i18n/ja.json`     | 1289 行（1287 条）                             | 日语翻译                                     |
| `designer/resources/i18n/ko.json`     | 1289 行（1287 条）                             | 韩语翻译                                     |
| `designer/resources/themes/dark.qss`  | 808 行（131 条规则）                           | 深色主题样式表                               |
| `designer/resources/themes/light.qss` | 802 行（131 条规则）                           | 浅色主题样式表                               |
| `designer/resources/icons/`           | 15 个文件（13 个 SVG + `app.png` + `app.ico`） | 复选框/单选/箭头图标、启动器图标、应用图标   |

#### 翻译目录的格式：以英文原文为键

**它解决什么问题**：界面文案散落在上百个 `.cpp` 里。若每条都手工起 `dialog.about.title` 这样的键，写代码的人要维护两套名字；以英文原文为键则可以直接写
`tr("Save failed")`。本项目选择后者： **目录的键就是英文源文本**，`en.json` 因此是一份"值等于键"的恒等目录。

**关键内容**：

- 键：一段英文源文本，可含空格、标点、`%1`/`%2` 编号占位符、换行转义 `\n`，甚至可以是一整句对话框文案；值：目标语言译文。
- 10 个例外键（`module.short.stage`、`module.short.danmaku` … `module.short.bullet`）：目录专用键，值是编辑器左侧模块栏的短标签（英文
  `STG`/`DAN`/`UI`，中文 `关卡`/`弹幕`/`界面`），由代码动态拼接键名查询，无法从源码抽取，所以由生成脚本写死。
- 文件格式固定：JSON 对象、键按字典序、2 空格缩进、UTF-8（中日韩不转义成 `\uXXXX`）、末尾一个换行——让 diff 稳定，也方便测试逐行检查。

三条真实条目（分别来自 `en.json` 与 `zh-CN.json`）：

```json
  "Create Project": "创建项目",
"%1  ·  %2 layer(s)": "%1  ·  %2 layer(s)",
"module.short.stage": "关卡",
```

第一行是普通文案；第二行演示带编号占位符的键——译文里 `%1`、`%2` 的顺序必须和英文一致，否则拼接出的句子会错位（`TestI18n.cpp`
会逐条比较）；第三行是目录专用键。

**工作流程**：目录由 `scripts/extract_i18n.py` 扫描源码生成（见 6.32），翻译者只改非英文文件；运行时 `LanguageManager` 把
`:/i18n/<code>.json` 读进哈希表，`tr(key, fallback)` 与 `QObject::tr()` 查同一张表，找不到回落到英文；开发期若资源未重编译，
`LanguageManager.cpp` 的 `VSTG_DESIGNER_I18N_DIR` 分支直接读源码目录。

**它和谁协作**：`framework/i18n/LanguageManager` 负责加载与查找；`TestI18n.cpp` 负责结构检查；`extract_i18n.py` 负责生成；
`qt_add_resources` 负责打包。

**初学者提示**：不要把 `en.json` 当"英文翻译"来改——它是源文本清单，改它等于给所有语言换键；要改英文文案，先改源码字符串，再重新生成。

#### `dark.qss` 与 `light.qss`：两套镜像样式表

**它解决什么问题**：Qt 默认外观与设计稿差距很大。QSS（Qt Style Sheets，Qt 样式表）用类似 CSS
的语法统一改写控件外观；两套文件分别对应深色和浅色主题，逐条角色对应，切换时布局不能跳动。

**关键内容**：

- 各 131 条规则，覆盖 `QMainWindow`、`QMenuBar`、`QMenu`、`QToolBar`、`QDockWidget`、`QTabBar`、`QTreeView`、`QTableView`、
  `QSplitter`、`QScrollBar`、`QLineEdit`、`QPushButton`、`QCheckBox`、`QRadioButton`、`QComboBox` 等常用控件。
- 深色文件的注释写明设计规则：不用纯黑背景和纯白文字；表面色从 `#2b2c2f`（窗口）到 `#303134`（面板）再到 `#37393d`（抬起层）逐级升高；边框
  `#3f4146` 是 1 像素低对比线；选中色是柔和石板蓝而非高饱和色。
- 浅色文件逐角色镜像：窗口 `#e9eaec`、正文 `#2c2d30`、选中 `#b9cbdb`，结构规则与深色一一对应。
- QSS 引用的图标：`chevron-down.svg`/`chevron-up.svg`（下拉箭头）、`check.svg`（勾选框）、`dash.svg`（三态框）、`radio-dot.svg`
  （单选）——这就是 `designer/CMakeLists.txt` 必须链接 `Qt6::Svg` 并收录这些 SVG 的原因。

```css
QWidget {
    color: #d9dadd;
    selection-background-color: #3d4d5f;
    selection-color: #e3e6ea;
}
```

上面是 `dark.qss` 的全局规则；浅色文件同一位置把三个值换成 `#2c2d30`、`#b9cbdb`、`#1f2933`。

**工作流程**：`ThemeManager::apply(app, name)` 先校验主题名（未知回落到 `dark`），`app.setStyle("fusion")` 安装基础样式，再用
`QPalette` 设置 17 个颜色角色，最后读 `:/themes/<name>.qss` 并 `app.setStyleSheet(...)`。颜色因此有两个来源：`QPalette`
管标准控件，QSS 管细节外观，值相同但职责不同。

**它和谁协作**：`ThemeManager` 加载并应用；`TestTheme.cpp` 验证加载后 `QPalette` 与颜色角色一致；`qt_add_resources` 把两个
`.qss` 编入二进制，同时作为构建依赖。

**初学者提示**：调整颜色时优先改 QSS 与 `ThemeManager` 的角色值，保持两处一致，否则标准控件和自定义绘制控件会像两个应用。

#### `app.rc.in` 与图标资源

**它解决什么问题**：Windows 上 `.exe` 在资源管理器/任务栏显示的图标必须编译进 PE 资源段，不能像 Qt 窗口图标那样运行时加载。
`app.rc.in` 是资源脚本模板，构建时把 `.ico` 绝对路径填进去再交给资源编译器。

**关键内容**：

- 有效内容只有一行：`IDI_APPICON ICON "@VSTG_DESIGNER_APP_ICON_ICO@"`；`@...@` 是 CMake `configure_file(... @ONLY)` 的占位符。
- `designer/CMakeLists.txt` 只在 `WIN32` 启用这段逻辑：`enable_language(RC)`、设置图标路径、用 `configure_file()` 生成
  `vstg_designer_icon.rc`、加入 `vstg_designer` 源列表。
- MinGW 有特殊分支：`windres` 把预处理命令行交给 shell 且不加引号，路径带空格（例如 CLion 自带 MinGW 装在
  `E:/Software/JetBrains/CLion <version>/...`）会失败，所以单独用 `windres -O coff --use-temp-file` 生成 `.obj`，再用
  `EXTERNAL_OBJECT` 属性链接。
- 图标清单：`app.png` 是 256×256 的 Qt 窗口图标（`designer/app/main.cpp`、`LauncherWindow.cpp` 引用）；`app.ico` 是 Windows
  可执行文件图标；`check/dash/radio-dot/chevron-*` 由 QSS 引用；`folder.svg` 由 `framework/widgets/PathActions.cpp` 引用；6
  个 `launcher-*.svg` 是启动器图标，运行时染色。
- 目录里的 `VulkanSD.svg` 没有列进 `qt_add_resources`，也没有任何代码引用，是遗留素材。

```cmake
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/resources/app.rc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/vstg_designer_icon.rc" @ONLY)
```

**它和谁协作**：`scripts/make_app_icon.py` 生成 `app.png` 与 `app.ico`（见 6.32）；`designer/CMakeLists.txt` 负责资源配置与
Windows 分支；`LauncherWindow.cpp`、`PathActions.cpp` 和两个 QSS 负责运行时引用。

**初学者提示**：`.in` 后缀是 CMake 社区"要经过 `configure_file` 处理的模板"约定；`@ONLY` 表示只替换 `@VAR@` 而不动
`${VAR}`。

**小结 / Recap**：

- 翻译、主题、图标都通过 `qt_add_resources` 编译进二进制，用 `:/` 虚拟路径访问。
- 5 个 JSON 目录各 1287 条键，`en.json` 是"值等于键"的英文源目录，另有 10 个 `module.short.*` 目录专用键。
- 译文必须保留 `%1`/`%2` 的顺序；文件按字典序、2 空格缩进、UTF-8 输出。
- 两套主题各 131 条规则，逐角色镜像；颜色同时由 `QPalette` 和 QSS 提供。
- `app.rc.in` 只在 Windows 使用，配置期填入 `app.ico` 绝对路径；MinGW 下单独调用 `windres` 规避路径空格问题。

### 6.32 `scripts`：构建、运行、测试与两个 Python 生成器

**本章导读**：仓库根目录的 `scripts/` 是开发者的快捷入口：三条 shell 脚本把 CMake 的繁琐参数藏起来，两个 Python
脚本负责"从源码生成翻译目录"和"生成应用图标"这类一次性但需可重复的工作。其中 `extract_i18n.py` 是重点。

这些脚本只服务开发，不会被打包进应用；它们都假设从仓库根运行（脚本内部会先 `cd` 到根目录），并遵循"失败就大声报错"。

| 文件                       | 行数 | 作用                                             |
|----------------------------|------|--------------------------------------------------|
| `scripts/build.sh`         | 39   | 配置并构建 Designer（含引擎与工具链）            |
| `scripts/run.sh`           | 15   | 找到 Vulkan loader 并启动 Designer               |
| `scripts/test.sh`          | 26   | 依次跑引擎测试、工具链测试、翻译目录检查         |
| `scripts/extract_i18n.py`  | 238  | 扫描源码，生成 `en.json` 并同步其他 4 个语言目录 |
| `scripts/make_app_icon.py` | 118  | 用 Pillow 绘制并导出 `app.png` / `app.ico`       |

#### `scripts/build.sh` — 带默认值的构建入口（39 行）

**它解决什么问题**：在 macOS 上用 Homebrew 装 Qt 后，`cmake` 每次都要手写 `-DCMAKE_PREFIX_PATH=$(brew --prefix qt)`
；构建目录、构建类型、是否需要重新配置也容易忘。这个脚本把这些默认值固定下来并支持追加参数。

**关键内容**：

- `set -euo pipefail` 让任何失败立即终止；`cd "$(dirname "$0")/.."` 保证无论从哪里调用都切到仓库根。
- 第一个参数是 `debug` 或 `release`，分别映射 `Debug` 与 `RelWithDebInfo`；其他值打印用法并退出码 2。
- `QT_PREFIX` 环境变量优先，否则依次探测 `/opt/homebrew/opt/qt`、`/usr/local/opt/qt`、`/opt/qt6`，都找不到则报错退出 1。
- 构建目录默认 `build/<preset>`（可用 `BUILD_DIR` 覆盖）；只有还没有 `CMakeCache.txt` 时才重新配置；并行任务数用 `sysctl`/
  `nproc` 或 8 兜底；`"$@"` 把剩余参数原样传给 CMake。

```bash
build_dir="${BUILD_DIR:-build/$preset}"
if [[ ! -f "$build_dir/CMakeCache.txt" ]]; then
    cmake -S . -B "$build_dir" -G Ninja \
          -DCMAKE_PREFIX_PATH="$QT_PREFIX" \
          -DCMAKE_BUILD_TYPE="$build_type" "$@"
fi
```

**它和谁协作**：调用根 `CMakeLists.txt`；`scripts/run.sh` 默认找它产出的 `build/debug/bin/vstg_designer`；`README.md` 与
`docs/` 的快速开始也引用它。

**初学者提示**：`shift || true` 处理"一个参数都没给"的情况，让它不触发 `set -e`。

#### `scripts/run.sh` — 启动前补齐 Vulkan 运行环境（15 行）

**它解决什么问题**：macOS 上 Qt 的 Vulkan 集成需要显式知道 MoltenVK loader 路径（`QT_VULKAN_LIB`），否则启动报"找不到
Vulkan"。脚本在启动前探测常见路径并设置环境变量。

**关键内容**：第一个参数是可执行文件路径（默认 `build/debug/bin/vstg_designer`），不存在就提示先构建并退出 1；`QT_VULKAN_LIB`
未设置时依次探测 `/opt/homebrew/lib/libvulkan.1.dylib`、`/usr/local/lib/libvulkan.1.dylib`；最后 `exec "$binary" "${@:2}"`
用目标程序替换 shell 并转发剩余参数。

**它和谁协作**：与应用里的 `DesignerApplication::prepareVulkanEnvironment()` 配合——应用自己也会找 loader，脚本提前设置好更省事。

**初学者提示**：`exec` 让信号（如 Ctrl+C）直接送达目标进程；`"${@:2}"` 表示从第 2 个参数开始全部转发。

#### `scripts/test.sh` — 一次跑齐所有自动检查（26 行）

**它解决什么问题**：CI 或提交前要验证引擎测试、工具链测试、翻译目录三件事，手动进入两个目录分别配置构建很麻烦。

**关键内容**：引擎构建目录默认 `/tmp/vstg_engine_build`（`ENGINE_BUILD_DIR` 覆盖），用
`-DVSTG_BUILD_GLFW_BACKEND=ON -DVSTG_BUILD_AUDIO=ON -DVSTG_BUILD_TESTS=ON` 配置后 `ctest --output-on-failure`；工具链构建目录默认
`/tmp/vstg_tc_build`（`TOOLCHAIN_BUILD_DIR` 覆盖），同样 `ctest`；最后 `python3 scripts/extract_i18n.py --check`；全部通过打印
`all checks passed`。

```bash
echo "==> i18n catalogs"
python3 scripts/extract_i18n.py --check

echo "all checks passed"
```

注意它跑的是引擎与工具链自己的测试， **没有**构建 Designer 的 `vstg_designer_tests`（那需要 Qt）；Designer 测试要在根构建目录单独
`ctest -R vstg_designer_tests`。

**它和谁协作**：调用 `engine/`、`toolchain/` 两个子项目的 CMake；调用 `extract_i18n.py`；是 CI 与本地验证的统一入口。

**初学者提示**：临时构建目录放在 `/tmp` 是刻意的——不污染仓库、不受 `.gitignore` 影响，代价是新机器首次要重新配置。

#### `scripts/extract_i18n.py` — 从源码抽取待翻译文案（238 行）

**它解决什么问题**：界面文案都写在 C++ 源码里，但翻译者只愿意编辑 JSON。这个脚本把源码里的英文文案扫出来：生成恒等的
`en.json`，再同步 4 个非英文目录——缺的键补英文占位、多余的旧键删掉、已有译文保留。翻译因此可以增量进行，而目录永远完整。

**关键内容**：

- 路径常量：`ROOT`、`DESIGNER`（`designer/`）、`I18N`（`designer/resources/i18n`），语言列表
  `LOCALES = ["en", "zh-CN", "zh-TW", "ja", "ko"]`。
- 一组正则：`TR_TWO`（两参数 `tr("key", "English fallback")`，第二个参数才是英文文案）、`TR_ONE`（单参数 `tr("text")`）、
  `KEY_LIKE`（判断像不像点分键，跳过查表键）、`DOTTED_KEY`（匹配 `"action.stage.insertWave"` 这类 id）、`KEY_FALLBACK_PAIR`
  （对话框绑定器里的相邻字符串对）。
- `join_adjacent_literals()` — C++ 会把相邻字面量拼成一个（`tr("first " "second")`），先合并，否则目录会出现半截键。
- `humanize()` — 把 `action.saveAll` 变成 `Save All`（按驼峰拆词、首字母大写），因为快捷键管理器从 action id 推导英文标题。
- `unescape()` — 处理 `\uXXXX`、`\n`、`\t`、`\"`、`\\`，让目录键与运行时 `tr()` 看到的一致。
- `collect()` 的起始集合：`MODULE_TITLES`（10 个模块标题）与 `ASSET_TYPE_NAMES`（18 个资源类型名），再加 `MODULE_SHORT` 的 10
  个目录专用键。
- `write()` — 排序、`ensure_ascii=False`、`indent=2`、末尾换行。

```python
STRING = r'"((?:[^"\\]|\\.)*)"'
TR_TWO = re.compile(r"\b(?:tr|translate)\(\s*" + STRING + r"\s*,\s*" + STRING + r"\s*\)", re.S)
TR_ONE = re.compile(r"\b(?:tr|translate)\(\s*" + STRING + r"\s*[,)]", re.S)
KEY_LIKE = re.compile(r"^[a-zA-Z0-9_]+(\.[a-zA-Z0-9_]+)+$")
```

这四行定义了脚本的"世界观"：一次 `tr()` 调用要么带英文回退，要么本身就是英文；长得像点分键的字符串不算文案。

`collect()` 遍历 `designer/` 下所有 `.cpp`/`.hpp`（跳过路径里含 `resources` 的文件），把四类来源加进集合。`main()`
的同步逻辑是最重要的部分：

```python
        # Keep existing translations, add English placeholders for new strings so
# the file stays complete and diffable during development.
merged = {key: catalog.get(key, expected[key]) for key in expected}
write(path, merged)
untranslated = sum(1 for text in strings if merged.get(text, text) == text)
```

`expected` 是完整键集，`catalog` 是磁盘上已有的翻译；`merged` 只保留 `expected` 里的键，所以源码里删掉的文案对应的旧键会被清理，缺失的新键拿英文占位。

**工作流程**：扫描源码得到英文串集合 → 写 `en.json`（恒等映射）→ 对每个非英文语言读旧目录、合并、写回、统计缺失/多余/未翻译 →
`--check` 时聚合结果，有缺失退出 1。

**它和谁协作**：输出 `designer/resources/i18n/*.json`（6.31）；被 `scripts/test.sh` 以 `--check` 调用；`TestI18n.cpp`
验证它生成的文件结构。正则抽取意味着注释里恰好出现的 `tr(...)` 也可能被收进去——多收一个键不会让界面出错，少收才会。

**初学者提示**：读的顺序建议：常量与正则 → `humanize`/`unescape` → `collect()` → `write()`/`main()`。特别注意
`join_adjacent_literals` 里 `while previous != source` 的循环：反复替换直到文本不再变化，才是"合并所有相邻字面量"的可靠写法。

#### `scripts/make_app_icon.py` — 用代码画应用图标（118 行）

**它解决什么问题**：仓库希望尽量少存二进制素材，图标又要能随设计调整。这个脚本用 Pillow
把图标"画"出来，再导出两种格式，任何人执行一次都得到相同结果。

**关键内容**：先在 4 倍尺寸（1024×1024）上绘制，最后用 `Image.LANCZOS` 缩小到 256×256 让边缘平滑；`vertical_gradient()`
画深靛蓝到梅紫的竖向渐变圆角背景；`bullet_ring()` 用 `math.cos/sin`
按圆周摆放椭圆，画三圈不同半径、不同相位的"弹幕环"；玩家飞船是白色三角形加一层高斯模糊的淡蓝光晕。输出 `app.png`（256×256
RGBA）与 `app.ico`（Pillow 在给出 `sizes` 时写多尺寸 ICO：16/24/32/48/64/128/256）。

```python
    png = icon.resize((SIZE, SIZE), Image.LANCZOS)
png.save(ICON_DIR / "app.png")
# Pillow writes a multi-size ICO when `sizes` is given.
icon.resize((256, 256), Image.LANCZOS).save(
    ICON_DIR / "app.ico",
    sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)],
)
```

**它和谁协作**：产物被 `app.rc.in`（Windows 图标）和 `LauncherWindow.cpp`/`main.cpp`
（窗口图标）引用；脚本注释说明了替代方式——可以直接换成自己的美术，只要文件名和尺寸一致并跳过本脚本。

**初学者提示**：这个脚本演示"程序化美术"：颜色、环数、飞船大小都是常量，改常量就能改图标。需先 `pip install pillow`。

**小结 / Recap**：

- `build.sh` 负责"找 Qt、配置 Ninja、增量构建"，`run.sh` 补 Vulkan loader 路径，`test.sh` 串起引擎/工具链/翻译三项检查。
- 三条 shell 脚本都用 `set -euo pipefail` 和 `cd "$(dirname "$0")/.."`，失败即停且与调用位置无关。
- `extract_i18n.py` 以英文源文本为键抽取文案，处理相邻字面量、转义和 action id 的人化标题，`--check` 模式可供 CI 使用。
- 生成脚本保留已有译文、为新增键补英文占位、清理已删除源码对应的旧键。
- `make_app_icon.py` 用 Pillow 以 4 倍尺寸绘制再缩放，输出 PNG 与多尺寸 ICO，避免仓库堆积二进制素材。

### 6.33 `examples/StarterProject`：一个"会自己构建"的生成项目

**本章导读**：Designer 的最终产出不是编辑器本身，而是"可以打开、可以构建、可以玩"的游戏项目。`examples/StarterProject` 就是工具链
`vstg init` 生成的项目样例：它有自己的内容、自己的 C++ 入口、自己的 CMake 构建系统，同时又能被 Designer 直接打开编辑。

项目根目录同时是"一个 Designer 项目"和"一个独立 C++ 项目"：前者由 `project.vstg.json` 标识，后者由 `CMakeLists.txt`
标识，两者共享同一个 `Content/` 目录。

| 文件 / 目录                             | 作用                                                                             |
|-----------------------------------------|----------------------------------------------------------------------------------|
| `project.vstg.json`                     | 项目清单（Designer 用它识别项目、记录内容根与引擎路径）                          |
| `Content/`                              | 全部游戏内容：27 个 JSON 文档 + 贴图 + 音频                                      |
| `Source/`                               | 生成的游戏 C++ 代码（`main.cpp`、`GameApp.*`、`GameInfo.hpp`、`HudStrings.hpp`） |
| `CMakeLists.txt`                        | 独立构建入口：寻找引擎、生成 `starter_project` 可执行文件                        |
| `CMakePresets.json`                     | `debug` / `release` 两个预设，输出到 `Builds/<preset>`                           |
| `cmake/ProjectDefaults.cmake`           | 生成时记录的引擎路径（本仓库示例指向 `../../../engine`）                         |
| `scripts/build.sh`、`scripts/build.bat` | 一键构建（POSIX / Windows）                                                      |
| `scripts/run.sh`、`scripts/run.bat`     | 先构建再运行，额外参数传给游戏                                                   |
| `vendor/VulkanSTG_Engine/`              | 可选的引擎副本（本项目未内置）                                                   |
| `Builds/`、`Cache/`                     | 构建输出与可再生成缓存，均被 `.gitignore` 忽略                                   |

#### `project.vstg.json` — Designer 的"项目身份证"

**它解决什么问题**：Designer 打开一个普通文件夹时，需要知道"这是不是一个项目、内容在哪里、用哪个引擎、默认语言是什么"。这个 28
行的 JSON 就承担这个角色，格式版本为 1。

**关键内容**：`projectId`（唯一 id，示例是 UUID）；`name`（5 种语言的本地化项目名）；`engineVersion`（示例 `2.0.0`，对应内容
schema v2）；`contentRoot`/`sourceRoot`/`buildRoot`/`cacheRoot`（示例 `Content`/`Source`/`Builds`/`Cache`）；`enginePath`（示例
`../../engine`，因为项目在 `examples/StarterProject`、引擎在仓库根的 `engine/`）与 `vendoredEngine: false`；`defaultLocale`与
`locales`；`gameManifest`（`Content/game.json`）；`buildPreset`（示例 `release`）。

```json
  "engineVersion": "2.0.0",
"contentRoot": "Content",
"sourceRoot": "Source",
"buildRoot": "Builds",
"cacheRoot": "Cache",
"enginePath": "../../engine",
"vendoredEngine": false,
```

**它和谁协作**：Designer 的启动器/项目系统读取它（`framework/project`）；`Content/game.json` 是它的下一层清单；
`Source/main.cpp` 通过编译期路径间接依赖它所在的位置。

**初学者提示**：它是"元数据"，游戏运行时不读它——运行时读的是 `Content/game.json`。分清"Designer
的项目清单"和"游戏的清单"是理解本项目结构的第一道关。

#### `CMakeLists.txt`、`CMakePresets.json` 与 `cmake/ProjectDefaults.cmake`

**它解决什么问题**：生成的项目必须脱离 Designer 独立构建：找到 VulkanSTG_Engine 源码树（外部目录或复制进 `vendor/`
），把引擎作为子项目加入，再编译 `Source/` 里的两个文件。

**关键内容**：

- `cmake_minimum_required(VERSION 3.20)`、`project(starter_project VERSION 1.0.0 LANGUAGES CXX)`、强制 C++17
  并关闭编译器扩展；单配置生成器未指定构建类型时默认 `Debug`。
- **引擎查找顺序**（头注释与代码一致）：`-DVSTG_ENGINE_DIR=...` → 环境变量 `VSTG_ENGINE_DIR` →`cmake/ProjectDefaults.cmake`
  记录值 → `vendor/VulkanSTG_Engine/`；都不成立时 `message(FATAL_ERROR ...)` 给出可操作提示。
- 强制关闭引擎的测试/示例/安装规则（`VSTG_BUILD_TESTS`、`VSTG_BUILD_EXAMPLES`、`VSTG_INSTALL`），避免游戏构建顺带编译引擎测试。
- `add_subdirectory("${VSTG_ENGINE_DIR}" "${CMAKE_BINARY_DIR}/vstg_engine")` 把引擎编到构建目录的子目录，然后检查
  `TARGET vstg_engine` 是否存在。
- 游戏目标 `starter_project` 只含 `Source/main.cpp` 与 `Source/GameApp.cpp`，链接 `vstg_engine`，并传入编译定义
  `VSTG_GAME_CONTENT_DIR`（`Content` 的绝对路径）与 `VSTG_GAME_PROJECT_FILE`（清单路径，当前生成代码尚未使用，属于预留定义）。
- 输出名固定 `starter_project`，输出目录 `${CMAKE_BINARY_DIR}/bin`，脚本可预测可执行文件位置。

```cmake
if (NOT VSTG_ENGINE_DIR)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ProjectDefaults.cmake" OPTIONAL)
    if (DEFINED VSTG_PROJECT_ENGINE_DIR AND NOT "${VSTG_PROJECT_ENGINE_DIR}" STREQUAL "")
...
set(VSTG_ENGINE_DIR "${VSTG_PROJECT_ENGINE_DIR}")
```

`CMakePresets.json` 把常用参数固定成 `debug` 与 `release` 两个预设：都用 Ninja、分别输出到 `Builds/debug` 与
`Builds/release`，并把 `VSTG_ENGINE_DIR` 映射到同名环境变量（未设置时为空，CMake 继续走后面的查找步骤）。

```json
      "name": "debug",
"generator": "Ninja",
"binaryDir": "${sourceDir}/Builds/debug",
"cacheVariables": {
  "CMAKE_BUILD_TYPE": "Debug",
  "VSTG_ENGINE_DIR": "$env{VSTG_ENGINE_DIR}"
}
```

`cmake/ProjectDefaults.cmake` 是一段 12 行的"记录文件"：把 `VSTG_PROJECT_ENGINE_DIR` 解析成相对于自身位置的绝对路径。本仓库示例特意让它指向
`../../../engine`，这样刚克隆的仓库不加任何参数也能构建。

**它和谁协作**：`scripts/build.sh`/`build.bat` 调用 CMake 预设；Designer 的构建任务（`BuildRunner`）以同样方式调用这个
`CMakeLists.txt`；工具链生成器负责写出这些文件。

**初学者提示**：CMake 的 `CACHE PATH` 变量第一次配置后会保存；读这个文件按"查找引擎 → 加子目录 → 定义目标"三段读即可。

#### `scripts/build.sh`、`build.bat`、`run.sh`、`run.bat`（生成项目的脚本）

**它解决什么问题**：不是每个用户都愿意敲五条 CMake 命令。生成器为每个项目写一套独立脚本：只依赖 `cmake`（可选 `ninja`
），失败返回非零，不静默跳过步骤。

**关键内容**：`build.sh` 用 `set -euo pipefail`，接受 `debug|release` 参数（其他值退出 2），检查 `cmake` 是否存在，设置了
`VSTG_ENGINE_DIR` 就追加 `-DVSTG_ENGINE_DIR=...`；有 `ninja` 时用 `cmake --preset`，没有时退回默认生成器直接配置构建；最后检查
`Builds/<preset>/bin/starter_project` 是否存在，不存在报错退出 1。`build.bat` 是同样的流程用批处理实现。`run.sh` 先调
`build.sh`（预设可用 `VSTG_PRESET` 覆盖），再 `exec` 游戏并转发参数，例如
`scripts/run.sh --locale ja --content "$PWD/Content"`；`run.bat` 用 `call scripts\build.bat` 后运行 `starter_project.exe`
。四个文件都由工具链生成（注释第一行写明），修改后重新生成会被覆盖——正确做法是改生成器模板。

**它和谁协作**：与 6.32 的仓库脚本是两套东西：仓库脚本服务 Designer，它们服务某一个游戏项目；`examples/README.md` 与项目
`README.md` 都以 `./scripts/build.sh` 作为快速开始第一步。

**初学者提示**：`run.sh` 先构建再运行，保证"改了内容直接运行"看到最新结果；没有改动时 CMake 不会重编，所以很快。

#### `Source/main.cpp` — 游戏入口与内容根解析（172 行）

**它解决什么问题**：游戏要找到 `Content/`、设置窗口大小与逻辑画布，再把控制权交给引擎的 `vstg::Application`
。项目可被移动、被脚本启动、从任意工作目录启动，所以内容根解析必须多级兜底。

**关键内容**：命令行解析 `--content <dir>`、`--locale <code>`、`--smoke [ticks]`（默认 240，无人操作跑指定 tick 后退出）、
`--help`；`looksLikeContentRoot()` 判断目录里是否有 `game.json`；`resolveContentRoot()` 依次查命令行 → 环境变量
`VSTG_CONTENT_DIR` → 编译期定义 `VSTG_GAME_CONTENT_DIR` → 可执行文件旁的 `Content/` → 当前工作目录的 `Content/`。随后预加载
`ContentDatabase` 只为读 `GameConfig::layout` 来决定逻辑画布与窗口尺寸（例如 `touhou_classic` 画布是 1280×720，而不是清单里的
960×720）；加载失败退回清单的 `logicalWidth/Height`。最后组装 `vstg::AppConfig`（标题、内容根、逻辑/窗口尺寸、60
tick、垂直同步、内容校验），构造 `vstg::Application` 和 `game::GameApp`，调用 `run()` 并捕获异常返回 1。

```cpp
    std::filesystem::path resolveContentRoot(const std::string &overridePath)
    {
        if (!overridePath.empty()) { return std::filesystem::path(overridePath); }
        if (const char *fromEnvironment = std::getenv("VSTG_CONTENT_DIR"); fromEnvironment != nullptr)
        {
            if (looksLikeContentRoot(fromEnvironment)) { return std::filesystem::path(fromEnvironment); }
        }
        const std::filesystem::path compiled = std::filesystem::path(VSTG_GAME_CONTENT_DIR);
        if (looksLikeContentRoot(compiled)) { return compiled; }
```

**它和谁协作**：包含 `GameApp.hpp`、`GameInfo.hpp` 和引擎公共头文件（`vstg/app/Application.hpp`、
`vstg/data/ContentDatabase.hpp`、`vstg/data/Types.hpp`），调用 `layoutMetrics()`。

**初学者提示**：这是"生成代码"的典型风格——显式、可预测、几乎不省略错误分支；`std::filesystem` 是 C++17 标准文件系统库。

#### `Source/GameInfo.hpp` 与 `Source/HudStrings.hpp`（120 行）

**它解决什么问题**：把生成时确定的信息变成编译期常量（游戏 id、窗口标题、默认分辨率、tick 率），并把侧栏 HUD 的 7 个标签和 4
个难度名翻译成 5 种语言——这些是"游戏自带 UI"，不在 Designer 的翻译目录里。

**关键内容**：`GameInfo.hpp` 在 `namespace game_info` 里定义 7 个 `inline constexpr` 常量：`kGameId`、`kWindowTitle`、
`kExecutableName`、`kDefaultLocale`、`kLogicalWidth=960`、`kLogicalHeight=720`、`kTickRate=60`。`HudStrings.hpp` 定义
`game_hud::Labels`（最高分、得分、残机、炸弹、火力、擦弹、难度）与 `labels(locale)`/`difficulty(locale, value)`；文件头注明 UTF-8
文本用八进制转义写成，让源码在 MSVC/GCC/Clang 的不同源字符集设置下都能正确编译。

```cpp
        if (locale == "zh-CN")
        {
            return Labels{
                "\346\234\200\351\253\230\345\210\206", "\345\276\227\345\210\206", "\346\256\213\346\234\272",
                "\347\254\246\345\215\241", "\347\201\253\345\212\233", "\346\223\246\345\274\271",
                "\351\232\276\345\272\246"
            };
        }
```

每三个八进制转义是一个汉字的首字节序列——牺牲可读性换取可移植性。

**它和谁协作**：`main.cpp` 用 `game_info` 填 `AppConfig`；`GameApp.cpp` 用 `game_hud::labels(locale_)` 画侧栏
HUD。这两个文件是"模板参数"的落地，重新生成项目时值会变。

**初学者提示**：`inline constexpr` 是 C++17 起在头文件里定义常量的推荐写法，链接时不会重复定义。

#### `Source/GameApp.hpp` 与 `Source/GameApp.cpp` — 生成的游戏主循环（212 + 1356 行）

**它解决什么问题**：这是"用引擎 API 写完整弹幕游戏"的参考实现：状态机怎么组织、菜单怎么响应输入、关卡怎么启动、剧情怎么播放、HUD
怎么画、音乐怎么随 Boss 切换。想用这个引擎做游戏的人，基本就是改这个文件。

**关键内容**：

- `GameApp` 实现引擎的 `vstg::Game` 接口：`onStart()`、`onFixedUpdate()`（每个逻辑帧）、`onRender()`（每帧绘制）、
  `onShutdown()`。
- 状态机 `enum class Mode { Splash, Title, Menu, Story, Stage, Paused, Result, Ending }`；
  `StoryPurpose { Prologue, Ending }` 区分开场与结局剧情。
- 流程方法：`enterScreen()`、`gotoTitle()`、`gotoMenu()`、`beginStory()`、`beginStoryScene()`、`finishStory()`、`startStage()`、
  `startEnding()`、`restartStage()`；每模式更新 `updateSplash/Title/Menu/Story/Stage/Paused/Result/Ending`。
- 渲染：`renderScreen()` 画通用屏幕元素，`renderStory()` 画对话，`renderStage()` 把引擎 `GameSession` 画面画进战场，
  `drawSidebarHud()`/`drawHudOverlay()`/`drawFrameBorder()` 画侧栏与 HUD。
- 输入：`buttonForAction("bomb")` 等辅助函数把 `Content/config/default.json` 的 `keyBindings`（物理键码）翻译成引擎的
  `vstg::Button`。
- 音频：`initializeAudio()`、`playMusicAsset()`、`playBgmStyle()`、`playSfxAsset()`、`updateAudio()`；只有引擎以
  `VSTG_ENGINE_WITH_AUDIO` 编译时音频代码才存在，否则调用变成空操作。`--smoke` 模式下 `automatedInput(tick)`
  在关卡里按住射击、左右移动、定时放炸弹，在菜单里周期性按确认键，让 CI 能无人跑完整流程。

```cpp
    void GameApp::onFixedUpdate(vstg::Application &app, const vstg::InputFrame &input, int tick)
    {
        if (smokeTicks_ > 0 && tick >= smokeTicks_) { app.quit(); return; }
        updateAudio(1.0 / 60.0);
        ++modeTicks_;
        const vstg::InputFrame effectiveInput = smokeTicks_ > 0 ? automatedInput(tick) : input;
        switch (mode_)
        {
            case Mode::Splash: updateSplash(app, effectiveInput); break;
            // ... Title / Menu / Story / Stage / Paused / Result / Ending ...
        }
        previousInput_ = effectiveInput;
    }
```

（省略了其余 7 个 `case`，真实代码每行一条。）注意 tick 是整数逻辑帧、音频更新却用 `1.0/60.0`
秒——固定步长游戏通常这样把"帧"换算成"秒"。

关卡启动的核心只有几行：构造 `vstg::stg::SessionConfig`（角色、关卡、难度、非预览模式、随机种子），把 `hiScore` 交给
session，再按关卡配置决定音乐。Boss 出现时 `updateStage()` 调 `playBgmStyle("boss")`，检测到符卡弹幕时调
`playBgmStyle("spell")`——`playBgmStyle()` 从 `GameConfig::bgmStyles` 规则表里选优先级最高且满足 `requireFlag`的曲目，再回落到带对应
`styleTags` 的第一首音乐。

**它和谁协作**：依赖引擎的 `Application`、`Renderer2D`、`stg::GameSession`、`data::ContentDatabase`、`audio::AudioEngine`
，全部通过公共头文件；`HudStrings.hpp` 提供侧栏文案；`Content/` 的所有文档通过 `ContentDatabase` 查询。

**初学者提示**：不要从第 1 行读到最后一行。建议顺序：`onStart` → `onFixedUpdate` 的 switch → `enterScreen` → `updateMenu` →
`updateStage` → `renderScreen` → `drawSidebarHud`。读懂这 7 个函数，整个 1356 行就通了。

#### `Content/` — 27 个 JSON 文档逐个说明

**它解决什么问题**：内容全部数据驱动，代码只负责"解释"它们。一个生成项目的深度主要由内容决定。下面按目录列出每个文档的作用（全部是
schema v2，`formatVersion: 2`，文件名就是文档 id）。

| 文件                                         | 文档类型           | 内容与作用                                                                                                                                                |
|----------------------------------------------|--------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------|
| `Content/game.json`                          | GameManifest       | 游戏清单：id `starter_project`、960×720 逻辑分辨率、60 tick、入口（`splash`/`title`/`main_story`/`stage_01`/`default`）、角色列表                         |
| `Content/config/default.json`                | GameConfig         | 默认配置：分辨率预设、`touhou_classic` 布局（1280×720 画布 = 960×720 战场 + 320 宽侧栏）、音量、`bgmStyles` 规则、11 条 `keyBindings`、初始残机/炸弹/难度 |
| `Content/stages/stage_01.json`               | Stage              | 第一关：3600 tick（60 秒）、背景 `bg_night`、音乐 `bgm_night`/Boss 曲 `bgm_boss`、7 个事件（对话/波次/Boss/音乐/通关）、通关结局 `ending_clear`           |
| `Content/characters/player.json`             | Character          | 玩家"灵梦"：精灵 `player_ship`、低速精灵、速度 4.4/2.2、判定点 3、3 残机 3 炸弹、立绘列表                                                                 |
| `Content/characters/boss.json`               | Character          | Boss"夜之女皇"：精灵 `boss_night`、Boss 角色、2 张立绘                                                                                                    |
| `Content/backgrounds/bg_night.json`          | Background         | 夜空神社：上下渐变色、140 颗星、星星滚动速度、1 个图层                                                                                                    |
| `Content/danmaku/pattern_intro.json`         | DanmakuPattern     | 开场杂兵弹幕：2 个发射器、不循环                                                                                                                          |
| `Content/danmaku/pattern_boss.json`          | DanmakuPattern     | Boss 主力弹幕：3 个发射器、循环                                                                                                                           |
| `Content/dialogue/intro.json`                | Dialogue           | 关卡开场对话（2 行）                                                                                                                                      |
| `Content/dialogue/boss_intro.json`           | Dialogue           | Boss 登场对话（2 行）                                                                                                                                     |
| `Content/bullets/shapes/bullet_orb.json`     | BulletShape        | 圆形弹"夜幕弹"：半径 7、描边 1.5、加色混合                                                                                                                |
| `Content/bullets/motions/drift_a.json`       | BulletMotion       | 表达式驱动的漂移运动：速度/角度/加速度表达式 + `latexSource`                                                                                              |
| `Content/bullets/lasers/boss_laser.json`     | LaserSpec          | Boss 激光：宽度、长度、预警/激活/冷却 tick、旋转与伸长速度                                                                                                |
| `Content/bullets/advanced/bullet_burst.json` | AdvancedBulletSpec | 高级弹：数量/散角/瞄准/分裂数量与时间                                                                                                                     |
| `Content/spellcards/boss_spell.json`         | SpellCard          | 符卡"绯红之月"：持有者 `boss`、弹幕 `pattern_boss`、1200 tick、HP 800、奖励 2,000,000                                                                     |
| `Content/screens/splash.json`                | ScreenSpec         | 启动画面：180 tick 后自动进 `title`                                                                                                                       |
| `Content/screens/title.json`                 | ScreenSpec         | 标题画面：按确认进入 `main_menu`                                                                                                                          |
| `Content/screens/main_menu.json`             | ScreenSpec         | 主菜单：标题、开始、剧情、退出、操作提示 5 个元素                                                                                                         |
| `Content/screens/hud.json`                   | ScreenSpec         | HUD 覆盖层：得分/残机/炸弹/擦弹标签与进度条 7 个元素                                                                                                      |
| `Content/screens/game_over.json`             | ScreenSpec         | 游戏结束画面：返回 `title`                                                                                                                                |
| `Content/screens/ending.json`                | ScreenSpec         | 结局画面：返回 `title`                                                                                                                                    |
| `Content/stories/main_story.json`            | Story              | 剧情：起点 `prologue`、3 个场景（`prologue`/`departure`/`epilogue`）、1 个结局                                                                            |
| `Content/fonts/main_font.json`               | FontSpec           | 主字体：Sans、24px、`file` 为空（用引擎内建字体）、用途 ui/hud/story/ending                                                                               |
| `Content/audio/bgm_night.json`               | AudioAsset         | 夜晚 BGM：`audio/bgm/night_theme.wav`、循环、淡入淡出、`styleTags: calm`                                                                                  |
| `Content/audio/bgm_battle.json`              | AudioAsset         | 战斗 BGM：`audio/bgm/battle_theme.wav`、`styleTags: battle`                                                                                               |
| `Content/audio/bgm_boss.json`                | AudioAsset         | Boss BGM：`audio/bgm/boss_theme.wav`、`styleTags: boss`/`spell`                                                                                           |
| `Content/audio/sfx_shot.json`                | AudioAsset         | 射击音效：`audio/sfx/shot.wav`、`category: sfx`                                                                                                           |

除了 JSON，`Content/` 下还有两类二进制素材：

- `Content/textures/` — 9 张 PNG：`player_ship`、`player_ship_focus`、`portrait_player`、`portrait_boss`、`bullet_orb`、
  `bullet_player`、`enemy_fairy`、`boss_night`、`bg_stars`。 **贴图名就是文件名主干**（`player_ship.png` → `player_ship`
  ），JSON 里的 `sprite`/`texture` 字段引用它。
- `Content/audio/bgm/*.wav` 与 `Content/audio/sfx/*.wav` — 3 首循环 BGM 和 1 个射击音效；音频文档的 `path` 字段用相对路径引用。

内容之间有引用关系：`stage_01` 引用 `bg_night` 与 `pattern_intro`；`boss_spell` 引用 `boss` 与 `pattern_boss`；`main_story`
的结局引用 `bg_night` 与 `bgm_night`；`game.json` 把所有入口串起来。 **删除或改名文档前先看谁引用它**——Designer 的校验器会报告
"missing reference"。

**它和谁协作**：`Source/GameApp.cpp` 通过 `ContentDatabase` 的 `findScreen/findStage/findStory/findGameConfig/...` 查询；
`game.json` 的逻辑尺寸与 `config/default.json` 的 `layout` 决定画布大小，`main.cpp` 启动前预加载一次以读取布局。

**初学者提示**：内容文档的命名规则是"文件名 = id"、`[a-z0-9_-]+`；面向玩家的文本都是 `LocalizedText`（语言 → 字符串对象）；时间单位是
tick（默认 60 tick/秒）；颜色是 0..1 的 `[r,g,b,a]` 数组；角度是度。掌握这四条就能读懂全部 27 个文件。

#### 这个项目是怎么被验证的

工具链带一个"生成项目测试"：用 `vstg init` 生成项目，以 `-DVSTG_ENGINE_DIR=<引擎目录>` 配置、构建，再运行 `--smoke 900`
（无人操作跑 900 tick），验证 `touhou_classic` 与 `full_canvas` 两种布局都能正常退出。项目 `README.md` 记录了这个方式。这也是
`main.cpp`、`GameApp.cpp` 里到处是"加载失败就回退"而不是直接崩溃的原因——生成的代码要在各种环境下都能跑起来。

**小结 / Recap**：

- 生成项目由三层组成：`project.vstg.json`（Designer 视角）、`Content/`（数据驱动内容）、`Source/ + CMakeLists.txt`（独立可执行游戏）。
- 引擎查找有四级兜底（CMake 变量 → 环境变量 → 记录文件 → `vendor/`），保证项目移动或换机器后仍能构建。
- `main.cpp` 负责内容根多级解析与画布尺寸（读 `layout`）；`GameApp` 是 8 个模式的状态机，把菜单、剧情、关卡、结局串成可玩游戏。
- 27 个内容 JSON 各有明确文档类型；贴图名 = 文件名主干，音频文档用相对路径引用 WAV，内容之间靠 id 互引。
- 生成代码用 `VSTG_ENGINE_WITH_AUDIO` 条件编译音频、用 `--smoke` 支持无人验证。

### 6.34 `templates` 与仓库辅助文件

**本章导读**：最后一节看两类"不参与编译但决定项目怎么被使用"的文件：`templates/` 说明生成器能产出哪几种项目，仓库根目录的
README、LICENSE、忽略规则、文档目录等辅助文件则告诉读者"这个仓库是什么、怎么用它"。

| 文件 / 目录                          | 行数    | 作用                                                 |
|--------------------------------------|---------|------------------------------------------------------|
| `templates/README.md`                | 21      | 说明 `starter` 与 `empty` 两种项目模板的差别         |
| `examples/README.md`                 | 26      | 说明 `StarterProject` 的定位与直接打开方式           |
| `examples/StarterProject/README.md`  | 211     | 示例项目自己的说明书（构建、玩法、布局、故障排查）   |
| `examples/StarterProject/.gitignore` | 9       | 忽略 `Builds/`、`Cache/`、IDE 文件等                 |
| `README.md`（仓库根）                | 281     | 套件总览、截图、快速开始                             |
| `LICENSE`                            | 21      | MIT 许可证模板                                       |
| `.gitignore`（仓库根）               | 47      | 构建产物、缓存、Python、macOS 临时文件               |
| `"Todo list"`                        | 6       | 三条长期开发目标（跨平台工具链、引擎改进、字体显示） |
| `docs/`                              | 约 2050 | 6 份正式文档 + 截图目录                              |
| `CMakePresets.json`（仓库根）        | 85      | 根项目的调试/发布预设                                |

#### `templates/README.md` — 生成器能写出哪两种项目

**它解决什么问题**：生成器不只生成一种项目：有人要"能直接玩的样板"，有人要"干净的空白项目"。这份 21
行的文档用一张表说清差别，并指明共同点：都会写出可运行的 `Source/`、`CMakeLists.txt`、CMake 预设、构建/运行脚本和 README，所以
**每个生成出来的文件夹都能自己构建、也能被 Designer 直接打开**。

**关键内容**：`starter`（默认）是可玩的垂直切片：启动画面 → 标题 → 主菜单 → 剧情序章 → 关卡（波次、Boss、符卡）→ 通关 →
结局剧情 → 结局画面，附带示例 PNG 美术与 WAV 音乐/音效。`empty` 是空白内容树：`project.vstg.json`、`Content/game.json`、
`Content/config/default.json`、一个渐变背景 `bg_default`、启动/标题两张屏幕、`fonts/main_font.json`
；没有关卡、角色、剧情、弹幕、音频、额外屏幕，也没有二进制素材，创作者之后在 Designer 里添加内容再把配置入口（`startupStage`、
`story`、`endingScreen`）指过去。Designer 的 **File → New Project…** 提供同样的二选一；`examples/StarterProject` 就是
starter 模板的签入样例。

**它和谁协作**：生成器实现在工具链项目（`vstg init`），模板选择最终体现为"生成多少内容文件"；`examples/README.md` 指向样例；6.33
描述的正是 starter 模板的产物。

**初学者提示**：想学会内容格式，最有效的方法是用 `empty` 模板生成一次，看它如何用最少的几个文件构成一个合法项目。

#### `examples/README.md` 与示例项目自带的 README

`examples/README.md`（26 行）说明 `StarterProject/` 就是 Designer **File → New Project…** 创建的垂直切片：可直接在 Designer
里打开（目录有 `project.vstg.json`），也可 `cd examples/StarterProject && ./scripts/build.sh` 自建；与"勾选 Vendor
engine"生成的项目不同，它不带引擎副本，`cmake/ProjectDefaults.cmake` 指向三层之上的 `engine/`。项目自带的 `README.md`（211
行）是完整说明书（快速开始、玩法、布局表格、故障排查），`.gitignore`（9 行）保证签入的示例只有源码与内容。

#### 仓库辅助文件一览

**它解决什么问题**：多项目仓库需要"入口文档"和"卫生规则"：新人从 README 开始，许可证说明使用条款，忽略规则防止构建产物混进提交，
`docs/` 存放正式文档，根 CMake 预设让构建命令更短。

**关键内容**：

| 文件                                   | 要点                                                                                                                                                                                                                     |
|----------------------------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `README.md`（根）                      | 套件定位（Qt 6 编辑器 + Vulkan 引擎 + 嵌入式工具链 + 自构建项目格式）、组件版本、5 种界面语言、截图与各页面说明                                                                                                          |
| `LICENSE`                              | MIT 许可证模板（版权行仍是占位符 `[year] [fullname]`，正式发布前需填写）                                                                                                                                                 |
| `.gitignore`（根）                     | 分组忽略：构建输出（`build/`、`Builds/`、`cmake-build-*`）、IDE 文件、macOS 临时文件、缓存与打包产物（`Cache/`、`*.vstgpack`、`*.vstgreplay`）、Python（`__pycache__/`）                                                 |
| `"Todo list"`                          | 三条长期方向：跨平台构建工具链、引擎改进、画布字体模糊问题                                                                                                                                                               |
| `docs/ABOUT.md`、`docs/ABOUT.zh-CN.md` | 项目简介中英文版                                                                                                                                                                                                         |
| `docs/ARCHITECTURE.md`（481 行）       | 套件架构：进程、线程、画布、模块、数据流                                                                                                                                                                                 |
| `docs/OPERATION_MANUAL.md`（1023 行）  | 操作手册，也是 `TestMarkdown` 验证导航的真实文档                                                                                                                                                                         |
| `docs/PROJECT_FORMAT.md`（242 行）     | 项目与内容格式 v2 参考（目录结构、`project.vstg.json`、文档类型、公共值类型、校验）                                                                                                                                      |
| `docs/UPGRADE_SPEC.md`（227 行）       | 升级/迁移规格，`Content/config/default.json` 的布局字段出自这里                                                                                                                                                          |
| `docs/images/`                         | README 与手册引用的截图                                                                                                                                                                                                  |
| `CMakePresets.json`（根）              | 隐藏的 `base` 预设（Ninja、`build/<presetName>`、导出 `compile_commands.json`）、`debug`/`release`（`RelWithDebInfo`）、两个显式指定 Homebrew Qt 路径的变体，以及 `buildPresets` 与带 `outputOnFailure` 的 `testPresets` |
| `engine/`、`toolchain/`                | Git 子模块（根 `CMakeLists.txt` 在缺失时提示 `git submodule update --init --recursive`）                                                                                                                                 |

**它和谁协作**：根 README 链接到 `docs/` 与快速开始；`scripts/build.sh` 与根 CMake 预设配合；`docs/OPERATION_MANUAL.md`
被帮助中心与 `TestMarkdown.cpp` 使用；`.gitignore` 保护 6.33 的 `Builds/` 产物不被提交。

**初学者提示**：拿到陌生仓库时按这个顺序读：根 README → `docs/ARCHITECTURE.md` → 本文档 → 具体代码。`Todo list`
里的条目说明哪些方向还在进行中，看到相关 TODO 时不容易误解为"已完成"。

**小结 / Recap**：

- `templates/README.md` 定义两种项目模板：可玩的 `starter` 与最小可扩展的 `empty`，两者产物都能自构建并被 Designer 打开。
- `examples/` 下的两篇 README 说明示例项目的定位、打开与自构建方式；示例项目本身还带一份 211 行完整说明书。
- 仓库根 README 是套件入口，`docs/` 存放 6 份正式文档（架构、操作手册、项目格式、升级规格、中英文简介）。
- `LICENSE` 是 MIT 模板，版权行仍需填写；`.gitignore` 按构建产物、IDE、缓存、Python 分组。
- 根 `CMakePresets.json` 提供 `debug`/`release` 与 Homebrew Qt 变体，并给 `ctest` 配了 `outputOnFailure`。

### 6.35 第六章小结

**本章导读**：第六章从构建系统一路走到测试、资源、脚本和示例项目。这一节把整章知识点串成一张地图，并给出继续深入的方向。

| 小节      | 主题                                                                                                        |
|-----------|-------------------------------------------------------------------------------------------------------------|
| 6.1–6.2   | 构建系统、仓库骨架、`framework/assets`：根 CMake 引入引擎与工具链，`AssetDatabase` 管理资源                 |
| 6.3–6.6   | `framework/canvas`、`documents`、`i18n`、`mathexpr`：画布、文档模型、翻译、表达式解释器                     |
| 6.7–6.14  | `framework/module`、`project`、`settings`、`shortcuts`、`theme`、`validation`、`widgets`、`platform/vulkan` |
| 6.15–6.17 | `app`、`app/dialogs`、`app/panels`：应用对象、启动器、主窗口、对话框与停靠面板                              |
| 6.18–6.29 | `modules/*`：10 个功能模块与写新模块的方法                                                                  |
| 6.30–6.34 | 测试、资源、脚本、示例项目、模板与辅助文件                                                                  |

把这几节连起来看，依赖方向很清晰： **构建系统**产出可执行文件； **框架**提供编辑器能力； **应用层**把框架组合成窗口；
**模块**实现具体编辑功能； **测试/资源/脚本/示例**负责质量、外观、可重复性与可验证性。任何一层出问题都会在相邻层表现出来——翻译目录坏了体现在
`TestI18n`，主题颜色漂移体现在 `TestTheme`，生成项目构建不了体现在工具链的生成项目测试。

**小结 / Recap**：

- 第六章的核心线索是"一个 Qt 6 应用如何被组织成可构建、可测试、可扩展、可生成的系统"。
- 框架层提供基础设施，应用层组装窗口，模块层实现 10 个编辑功能。
- 测试与资源是质量的"护栏"：66 个用例、5 个语言目录、2 套主题、1 套图标资源。
- 脚本与工具链保证"生成的东西一定可重复、可验证"，示例项目是这条链路的活证据。
- 建议的下一站是第七章的端到端流程串讲——它会把本章部件放进一次真实操作的时间顺序里。

## 7. 端到端流程串讲

第 6 章按文件讲代码，这一章反过来按「用户做了什么」串代码：从双击图标到退出程序，七条流程覆盖了几乎全部主要路径。每条流程都标出行号级的函数名和跨层调用，读完这一章，你脑子里的静态结构图应该能「动」起来。

### 7.1 流程一：启动——从双击到首屏

这是程序生命周期最短也最关键的一段，入口文件是 `designer/app/main.cpp`，编排在 `DesignerApplication`。

```text
双击 vstg_designer
  │
  ▼
main()                                    designer/app/main.cpp
  ├─ QApplication app(argc, argv)
  ├─ 设置组织名/应用名/版本/显示名/图标
  ├─ app.setQuitOnLastWindowClosed(false)   ← 双窗口轮流显示，不能"关窗即退出"
  ├─ DesignerApplication::prepareVulkanEnvironment()   ← macOS 定位 MoltenVK loader
  ├─ DesignerApplication designer(app)
  ├─ designer.initialize(&error)          ← 构建全部服务、主窗口、启动器
  ├─ designer.start()                     ← 决定首屏：恢复项目还是启动器
  ├─ app.exec()                           ← 进入 Qt 事件循环
  └─ designer.shutdown()                  ← 有序拆卸（见 7.7）
```

`initialize()` 的内部顺序是固定的：

1. 再次准备 Vulkan 环境（可重复调用，幂等）；
2. `new MainWindow(*this)` 并 `initialize()`——主窗口在这个阶段创建中央画布（`CanvasManager` 初始化 `QVulkanInstance` 与
   `CanvasWindow`）以及所有停靠面板；此时窗口是隐藏的；
3. `ModuleRegistry::initializeAll(context_)`——十个模块依次初始化，创建自己的检查器/时间轴控件（父对象是主窗口，但保持隐藏）；
4. `window_->finalizeModules()`——主窗口完成模块切换栏与动作的接线；
5. `new LauncherWindow(*this)`——创建启动器；
6. 连接语言切换、主题切换、项目打开等全局信号。

然后 `start()` 先解析自动化开关（`--project`、`--new-project`、`--launcher` 等，见 §2.5）。没有开关时执行正常会话逻辑：调用
`shouldRestoreLastProject()` 判断是否直接恢复上次项目。

```text
start()
  │
  ├─ 有 --project / --new-project ─────────► 直接打开/新建 ──► showMainWindow()
  │
  ├─ 有 --launcher ────────────────────────► showLauncher()
  │
  └─ 正常启动：shouldRestoreLastProject()?
       条件 = 启动偏好 openLastProject（默认 true）
              && 会话标志 lastProjectWasOpen
              && <lastProject>/project.vstg.json 仍然可读
       ├─ 是 ──► Project::open(lastProject) ──► showMainWindow()
       └─ 否 ──► showLauncher()
```

注意 `shouldRestoreLastProject()` 只检查清单文件是否存在，不读清单内容——移动或删除的项目会安静地退回启动器，绝不在启动时弹错误框。

启动器显示时，`LauncherWindow::refreshProjects()` 会遍历 `EditorSettings` 里保存的最近项目路径，对每个路径调用静态函数
`Project::summarize()`：它只读 `project.vstg.json`，解析出显示名、项目 id、引擎版本与最后修改时间，不加载内容。所以启动器打开很快，即使最近项目里有损坏的文件夹也不会卡住。

### 7.2 流程二：新建项目——从对话框到可玩工程

这是「生成一个游戏项目」的完整链路，横跨 Designer 和工具链两个项目。

```text
启动器「新建项目」按钮 / File → New Project…
  │
  ▼
DesignerApplication::newProject(dialogParent)
  ├─ window_->confirmDiscardChanges(parent)     ← 有未保存修改先询问
  ├─ NewProjectDialog 打开：项目名、项目 ID/文件夹、模板、打包引擎、分辨率
  ├─ 目录非空时二次确认
  ├─ ProjectCreationOptions{ directory, name, vendorEngine, templateId,
  │                          logicalWidth, logicalHeight }
  └─ project_->create(options, &error)
        │
        ▼
      Project::create()                             designer/framework/project/Project.cpp
        └─ vstg::toolchains::generateProject(options)   ← 工具链的进程内 API（不抛异常）
              │
              ├─ 校验参数（名称、id、模板名、目录可写）
              ├─ 写 project.vstg.json（ProjectManifest）
              ├─ 写 Content/ 模板（starter 或 empty）
              ├─ 写 Source/（main.cpp、GameApp.*、GameInfo.hpp、HudStrings.hpp）
              ├─ 写 CMakeLists.txt、CMakePresets.json、cmake/ProjectDefaults.cmake
              ├─ 写 scripts/build.sh|.bat、run.sh|.bat 与 README、.gitignore
              └─ vendorEngine=true 时复制引擎到 vendor/VulkanSTG_Engine/
        │
        ├─ Project::open(directory)               ← 生成完立即按普通项目打开
        └─ 成功
  ├─ settings_->addRecentProject(root)
  ├─ setLastProject(root) + setLastProjectWasOpen(true)   ← 写会话
  ├─ showMainWindow()（隐藏启动器）
  ├─ launcher_->refreshProjects()
  └─ 状态栏提示「Project created: …」
```

模板的区别：`starter` 写出一整条可玩的示例内容（启动画面 → 标题 → 主菜单 → 剧情序章 → 关卡 → 通关 → 结局），`empty` 只写项目清单、
`game.json`、默认配置、一个渐变背景、启动/标题画面和主字体，其余内容由创作者自己添加。无论哪个模板，生成的项目都带齐构建脚本和
CMake 工程，所以能脱离编辑器独立构建（`scripts/build.sh`）。

项目打开成功后，主窗口的 `onProjectOpened`
钩子会让每个模块有机会填充自己的数据，项目树面板刷新，画布拿到新的内容根目录并刷新预览，第一个模块被激活。此刻用户看到的就已经是一个可以按空格播放预览的完整工程了。

### 7.3 流程三：打开已有项目

打开项目的链路比新建短，但有几个防御性细节值得注意。

```text
启动器双击项目行 / File → Open Project… / 最近项目
  │
  ▼
DesignerApplication::openProject(path, dialogParent)
  ├─ window_->confirmDiscardChanges(parent)      ← 当前项目有未保存修改先询问
  ├─ project_->open(path, &error)
  │     ├─ 目录或 project.vstg.json 文件都可接受，统一解析出根目录
  │     ├─ 读并校验 ProjectManifest（缺字段用默认值）
  │     ├─ 计算 contentRoot / sourceRoot / buildRoot / cacheRoot
  │     ├─ ContentDatabase::load(contentRoot)    ← 一次性加载全部 JSON 文档
  │     │     └─ 失败时返回带 file:line 的错误（不崩溃）
  │     └─ 发 opened() 信号
  ├─ 更新最近项目、lastProject、lastProjectWasOpen=true，保存设置
  ├─ showMainWindow()
  └─ launcher_->refreshProjects()
```

如果打开失败（目录里没有清单、JSON 语法错误、必填字段缺失），`Project::open()` 返回 false 和错误文本，外壳弹出「Could not open
project」对话框。 **不会**出现「界面打开了一半、数据只加载一半」的状态——加载失败就整体回退，原项目保持不变。

`opened()` 信号由主窗口的 `MainWindow::onProjectOpened()` 接收：资产数据库重新扫描分类资产与二进制资源，项目树面板按
`DocumentType` 分组列出全部文档，画布设置内容根目录并刷新当前场景，各模块收到 `onProjectOpened()`，最后主窗口调用
`hideInactiveModulePanels()` 确保未激活模块的控件不会出现在窗口原点（见 §5.6）。

### 7.4 流程四：切换编辑器并编辑文档

这是用户使用频率最高的流程：双击项目树里的一条记录，进入对应编辑器，改参数，再切到另一个编辑器。

```text
用户双击项目树中的文档
  │
  ▼
ProjectPanel::documentActivated(type, id)                designer/app/panels/ProjectPanel.cpp
  │
  ▼
MainWindow::openDocument(type, id)                       designer/app/MainWindow.cpp
  ├─ ModuleRegistry::moduleForDocument(type)   ← 找到该文档类型唯一的属主模块
  ├─ module->openDocument(type, id)
  │     ├─ 从 ContentDatabase 取文档（如 findStage(id)），加载进编辑状态
  │     ├─ 重建检查器控件、刷新时间轴、重置画布预览
  │     └─ 返回 true（失败则弹「Open failed」并结束）
  ├─ activateModule(module->id())
  │     ├─ 旧模块 onDeactivated()
  │     ├─ 旧模块面板从 dock 栈摘下（仍归模块所有，隐藏）
  │     ├─ 新模块面板重新挂入检查器/时间轴停靠区
  │     ├─ CanvasManager::setPreviewScene(module->previewScene())
  │     └─ 新模块 onActivated()
  ├─ DocumentManager::openDocument(type, id, 显示名, module, 保存回调)
  ├─ 项目树选中该文档、画布刷新预览、更新画布标题
  └─ 完成
```

编辑时的数据变化遵循同一条路径：

1. 用户拖一个滑块或改一个文本框 → 模块的槽函数执行；
2. 模块修改 `ContentDatabase` 里对应文档的字段（ **原地修改**，指针来自取文档时的查找）；
3. 模块调用 `context.documents->markDirty(type, id, true)`——`DocumentManager` 记录脏标记，主窗口标题出现 `*`，`Save`
   动作变为可用；
4. 连续型编辑（拖动时间轴上的事件、拖动界面元素）在拖动过程中只改临时状态， **松开鼠标才提交一次撤销命令**；
5. 结构型变化（增删事件、切换引用）之后，模块调用 `context.canvas->refreshProject()` 让纹理和预览重新加载。

撤销/重做由每文档一个 `QUndoStack` 承担，`edit.undo`/`edit.redo` 是全局命令，模块在 `onActivated()` 时把自己的栈接到全局动作上、
`onDeactivated()` 时断开。这就是为什么撤销总是作用于「当前编辑器」的当前文档。

### 7.5 流程五：画布预览与直接操作

画布是编辑器的核心，它的运行分为「播放」和「交互」两条并行的路径。

**播放路径**由 `CanvasWindow` 的渲染时钟驱动：

```text
QTimer(≈16ms) 触发一帧
  │
  ▼
CanvasWindow
  ├─ 若未暂停：按固定步长推进模拟时钟（严格 60 Hz）
  │     └─ scene->advance(1)            ← 引擎预览推进一个 tick
  ├─ scene->seek/previewTick            ← 播放头位置（时间轴跟随）
  ├─ renderer.beginFrame()
  ├─ scene->draw(renderer, services, interpolation)
  │     └─ 引擎的 StagePreview/ScreenPreview/… 绘制游戏画面
  ├─ 画布叠加层（网格、安全区、FPS、状态行）
  ├─ renderer.endFrame() + present
  └─ emit playbackTick(tick, fraction)  ← 时间轴播放头平滑移动
```

播放控制（播放/暂停、单帧步进、重开、跳到开头/结尾、倍速）都由 `CanvasManager` 统一转发给 `CanvasWindow`，快捷键由
`ShortcutManager` 注册。`seek(tick)` 的契约是「确定性重建」：无论从哪个 tick 跳过来，场景都必须能独立重建出那个时刻的画面，不能依赖「一路播过来」的历史状态。

**交互路径**用于画布直接编辑：

```text
鼠标事件（QWindow）
  │
  ▼
CanvasWindow
  ├─ Renderer2D::mapWindowToLogical()      ← 逆变换：窗口像素 → 逻辑坐标
  ├─ scene->onPointerPress/Move/Release
  │     ├─ 场景用与绘制相同的几何做命中测试
  │     │   （StagePreview::pickEventAt、ScreenPreview::pickElementAt、
  │     │     StoryPreview::pickNodeAt……）
  │     └─ 命中后：更新模块的选中状态 → 同步时间轴与检查器
  └─ 拖动：只更新临时状态；松开鼠标时提交一次撤销命令
```

只有实现 `wantsPointerInput()` 返回 true 的场景才会显示编辑光标并接收指针事件。命中测试的几何必须和绘制完全一致，否则会出现「看到的位置和点选的位置对不上」——这是架构文档反复强调的一条不变量。

**分辨率模拟与全屏**：画布标题条的分辨率下拉框调用 `CanvasManager::setSimulatedResolution()` 锁定模拟帧；`F11`
全屏预览隐藏所有面板，只显示画布，`Esc` 恢复先前保存的界面布局。截图（`Ctrl+Shift+P`）通过交换链回读把当前帧存成
PNG，供分辨率测试对比。

### 7.6 流程六：保存、校验、构建、运行

这四步是「内容变成游戏」的完整链路，也是 Designer 与工具链、引擎协作最紧密的地方。

**保存**（`Ctrl+S` / `Ctrl+Alt+S`）：

```text
Save 动作
  └─ ModuleRegistry::saveAll() 或活动模块 saveCurrentDocument()
        └─ module->saveCurrentDocument(error)
              └─ Project::saveContentDocument(type, id, &error)
                    ├─ ContentDatabase 序列化文档（键排序、两空格缩进）
                    ├─ 原子写：先写临时文件，再 rename 覆盖
                    └─ 发 documentSaved(type, id)
        └─ DocumentManager::markDirty(type, id, false)
```

保存永远只有这一条路径：模块不直接写 JSON，因此「格式统一、原子写、错误处理」只有一份实现。

**校验**（`Ctrl+Shift+V`）：

```text
ValidationService::validateProject(project)
  └─ vstg::toolchains::ContentValidator::validate(contentRoot)
        ├─ schema/类型/范围/枚举/formatVersion 检查
        ├─ 重复 id、文件名与 id 一致性
        ├─ 跨文件引用（关卡→背景/对话/弹幕/符卡，剧情→角色/音频/字体……）
        └─ 返回带严重级别、诊断代码、文件、JSON 指针的问题列表
  └─ ValidationPanel 用表格展示（严重级别、文件、消息；顶部有「立即校验」按钮与汇总行）
```

校验是纯只读的，不会修改内容。`--strict` 模式（命令行）会把警告升级为失败，Designer 里则按严重级别分类显示。

**构建**（`Ctrl+B`）：

```text
BuildRunner::startBuild()
  ├─ findTool("cmake")、findTool("ninja")     ← 在 PATH 与常见安装目录里找
  ├─ 状态 Configuring：cmake -S <project> -B Builds/<preset>
  │     -DCMAKE_BUILD_TYPE=RelWithDebInfo
  │     -DVSTG_ENGINE_DIR=<项目指向的引擎源码目录>
  │     -DVSTG_BUILD_TESTS=OFF -DVSTG_BUILD_EXAMPLES=OFF -DVSTG_BUILD_GLFW_BACKEND=ON
  │     -G Ninja
  ├─ 状态 Building：cmake --build Builds/<preset> --parallel
  ├─ 标准输出/错误实时流入 LogPanel（日志停靠面板）
  └─ 结束：成功发 buildFinished(true)，失败弹错误框并保留日志
```

构建使用项目自己的 `CMakeLists.txt`，引擎位置通过 `VSTG_ENGINE_DIR` 显式传入；如果项目打包了引擎，则使用
`vendor/VulkanSTG_Engine/`。这意味着「编辑器里构建」和「在项目目录里执行 `scripts/build.sh`」走的是同一套 CMake 逻辑，不存在两套构建配置。

**运行**（`Ctrl+Shift+R`）：`BuildRunner::startRun()` 先找构建产物：找不到就退回到构建流程，找到后就把可执行文件作为独立进程启动（工作目录设为内容根目录）。生成的游戏入口是项目里的
`Source/main.cpp`：它解析内容根目录，读取 `game.json` 与 `GameConfig.layout` 决定窗口/逻辑尺寸，构造 `vstg::Application`
（GLFW 窗口 + Vulkan 渲染器 + 固定步长主循环）并开始运行。 **它读的是同一份 `Content/`
，用的是同一个引擎，所以编辑器的预览和运行起来的游戏表现一致。**

### 7.7 流程七：关闭项目与退出——顺序就是正确性

这是全书唯一一条「顺序错了就崩溃」的流程，值得单独讲。

**关闭项目**（`Ctrl+W`）回到启动器：

```text
File → Close Project
  └─ DesignerApplication::closeProjectToLauncher()
        ├─ 有未保存修改则询问（可保存/放弃/取消）
        ├─ project_->close()：清空 ContentDatabase、路径与名称，发 closed() 信号
        ├─ MainWindow::onProjectClosed()
        │     ├─ 每个模块 onProjectClosed()，DocumentManager::closeAll()
        │     ├─ canvas.setProjectServices(nullptr, "", locale)   ← 清空内容服务
        │     ├─ 项目树刷新、校验面板清空、标题与动作状态更新
        │     └─ 状态栏提示「Project closed.」
        ├─ setLastProjectWasOpen(false)      ← 下次启动显示启动器
        └─ showLauncher()（隐藏主窗口）
```

**退出程序**（`Ctrl+Q` 或关闭窗口）执行的顺序更严格：

```text
DesignerApplication::shutdown()                     designer/app/DesignerApplication.cpp
  ├─ window_->saveShellState()                      ← 保存窗口/停靠布局
  ├─ persistSession()                               ← 项目开/关写入 lastProjectWasOpen
  ├─ settings_->save()
  ├─ CanvasManager::prepareShutdown()
  │     ├─ CanvasWindow::setScene(nullptr, {})      ← 先摘掉预览场景
  │     └─ CanvasWindow::shutdownRendering()        ← 再停渲染时钟
  ├─ ModuleRegistry::shutdownAll()                  ← 销毁模块（它们拥有场景与预览资源）
  ├─ project_->close()
  ├─ delete launcher_; delete window_;              ← 销毁窗口（画布容器随之销毁）
  └─ CanvasManager::finalizeShutdown()              ← 最后释放 QVulkanInstance
```

为什么必须是这个顺序？历史崩溃的根因是：关闭窗口时，画布的渲染时钟还能再触发一帧，而那一帧会去访问 **已经被销毁的**
`PreviewScene`（场景属于模块，模块先于窗口被销毁时指针就悬空了），于是访问违例（Windows 上表现为 `0xC0000005`
）。修复办法不是「加个空指针检查」，而是把顺序固化：

1. `prepareShutdown()` 之后，不得再呈现任何一帧，也不得再解引用任何 `PreviewScene`；
2. 预览场景与其资源归模块所有，所以模块销毁必须 **晚于**画布摘场景、 **早于**窗口销毁；
3. `QVulkanInstance` 最后释放，绝不能早于从它创建的画布容器 `QWindow`。

这条顺序后来成了架构不变量（§5.9 第 11 条）：任何新增的、涉及画布/场景/模块的拆卸步骤，都必须插进 `shutdown()`的序列里，而不是塞进析构函数或
`QTimer` 回调。

### 7.8 一条总的因果链

把七条流程压缩成一条链，就是整个项目的数据流全貌：

```text
用户操作（菜单/面板/画布）
   │
   ▼
MainWindow → ModuleRegistry → EditorModule（功能模块）
   │                                   │
   │                                   ├─► ContentDatabase（改内存中的文档）
   │                                   └─► PreviewScene（改画布显示）
   │                                            │
   │                                            ▼
   │                                   CanvasWindow + Renderer2D（唯一渲染面）
   ▼
Project  ──保存──►  Content/*.json（schema v2，原子写）
   │
   └──校验/构建──►  toolchain（ContentValidator、ProjectGenerator）
                         │
                         ▼
                  生成的游戏项目 ──► engine（Application + GameSession）
                         │
                         ▼
                  玩家运行的 STG 游戏（读同一份 Content，用同一套模拟）
```

**小结**

- 启动流程由 `main.cpp` 和 `DesignerApplication` 编排，首屏由「恢复偏好 + 会话标志 + 清单可读」三个条件决定。
- 新建项目 = 工具链生成器写出自构建工程，再由 `Project::open` 按普通项目打开。
- 打开项目 = 读清单 + 一次性加载内容数据库，失败整体回退。
- 编辑流程 = 项目树路由到模块 → 改内容数据库 → 标脏 → 撤销栈快照。
- 画布流程 = 60 Hz 模拟时钟 + 渲染帧时钟；指针事件经逆变换进入场景命中测试。
- 保存/校验/构建/运行都走单一入口，编辑器预览与最终游戏共享同一个引擎。
- 关闭顺序是硬约束：停渲染 → 摘场景 → 销毁模块 → 销毁窗口 → 释放 Vulkan 实例。

## 8. 学习路线与动手练习

这一章给出一条可执行的阅读路线，以及十个由易到难的动手练习。不要从第 6 章第一页开始顺序硬啃；按下面的阶段走，每一阶段都以「能自己解释或改出一处行为」为完成标准。

### 8.1 分阶段学习路线

| 阶段                  | 读什么                                                                      | 目标                                                 | 建议投入 |
|-----------------------|-----------------------------------------------------------------------------|------------------------------------------------------|----------|
| 第 0 阶段：用起来     | 第 2 章 + `docs/OPERATION_MANUAL.md` 前 6 章                                | 能构建、能新建项目、能切换编辑器、能构建运行游戏     | 半天     |
| 第 1 阶段：看全景     | 第 1、4、5 章                                                               | 能画出「启动器/主窗口/模块/画布/内容数据库」的关系图 | 1 天     |
| 第 2 阶段：读外壳     | `app/main.cpp`、`DesignerApplication.*`、`MainWindow.*`、`LauncherWindow.*` | 能复述启动、打开项目、关闭的完整顺序                 | 2 天     |
| 第 3 阶段：读框架     | `framework/` 的 module、canvas、project、documents 四个子系统               | 理解 `EditorModule` 契约和 `PreviewScene` 契约       | 2–3 天   |
| 第 4 阶段：读一个模块 | 选 `modules/stage/` 或 `modules/screens/` 完整读一遍                        | 能说清「一个模块由哪些文件构成、各自负责什么」       | 2 天     |
| 第 5 阶段：读引擎接口 | `engine/include/vstg/` 的公共头文件（配合引擎自己的导读）                   | 知道预览、渲染、内容、模拟各自的入口                 | 2 天     |
| 第 6 阶段：改东西     | 做下面的练习 5–10                                                           | 完成至少一个能运行的功能改动                         | 1 周     |

一个实用建议：每读一个类，先用「它解决什么问题 → 它被谁创建 → 它和谁通信」三句话写在笔记里。写不出来，说明还没读懂，回去看调用点。

### 8.2 十个动手练习

练习按难度递增，每个都给出目标、涉及文件和完成标准。改代码前先提交一次 git，方便随时回退。

| #  | 练习                     | 涉及文件                                                                | 完成标准                                                                  |
|----|--------------------------|-------------------------------------------------------------------------|---------------------------------------------------------------------------|
| 1  | 改版本号并观察三处显示   | 顶层 `CMakeLists.txt` 的 `VSTG_DESIGNER_VERSION_STRING`                 | 重新配置后启动器侧栏、窗口标题、关于页都显示新版本                        |
| 2  | 加一个启动器命令行开关   | `designer/app/DesignerApplication.cpp` 的 `start()`                     | 例如 `--launcher-page about` 能直接打开启动器的关于页                     |
| 3  | 新增一条界面字符串并翻译 | 任意模块源码 + `designer/resources/i18n/*.json`                         | 跑 `python3 scripts/extract_i18n.py --check` 通过；切换五种语言都正确显示 |
| 4  | 自定义一个快捷键         | `framework/shortcuts/ShortcutManager.cpp` 的 `defineStandardActions()`  | 新命令出现在快捷键编辑器里，冲突检测有效，重启后保留                      |
| 5  | 给画布加一个显示开关     | `CanvasDisplaySettings`、`CanvasWindow`、`CanvasManager::createToolbar` | 新开关能控制画布上一处辅助显示，状态进设置并重启保留                      |
| 6  | 给模块加一个只读信息区   | 选一个模块的 `XxxInspector.cpp`                                         | 检查器多显示一项内容信息，切换文档时刷新，不崩溃                          |
| 7  | 做一个小模块（只读）     | 新建 `designer/modules/mymodule/` + `BuiltinModules.cpp` 注册           | 编辑器切换栏出现新模块，激活后面板正确挂载、画布不崩                      |
| 8  | 用内容数据库创建文档     | `Project::createContentDocument()`、项目树面板                          | 项目树右键能新建一个文档，保存在 `Content/` 下且能重新打开                |
| 9  | 在画布上做一次直接编辑   | 某个 `XxxPreviewScene` 的指针回调 + 模块选中同步                        | 点击画布能选中内容，拖动松开只产生一步撤销                                |
| 10 | 增加一个内容校验规则     | `toolchain/src/content_validator.cpp` 与测试                            | 新的非法内容能被 `vstg validate` 与 Designer 校验面板同时报出，测试覆盖   |

### 8.3 阅读与调试技巧

- **从调用点向上读**：不要从类的成员变量开始读。先找创建它的地方（`new Xxx`、`make_unique<Xxx>`）和调用它的地方，再回头看实现。
- **用构建产物定位**：`build/<preset>/compile_commands.json` 由 CMake 生成，任何编辑器都能用它跳转；
  `ctest --output-on-failure` 失败时先看是哪个测试、哪个断言。
- **无头运行**：`QT_QPA_PLATFORM=offscreen` 可以在没有显示器的环境跑界面测试；`--exit-after` 可以让自动化运行自动退出。
- **善用日志与状态栏**：`context.status(...)` 显示状态栏提示，`BuildRunner::logAppended` 把构建日志进
  LogPanel；排查流程问题先看这两处。
- **遇到崩溃看顺序**：涉及画布/模块/窗口的崩溃，先检查是否违反了 §5.5 与 §7.7 的拆卸顺序；涉及内容指针的崩溃，检查结构修改后是否重新按
  id 取文档（不要长期持有 `ContentDatabase` 里的指针）。
- **不要猜 API**：所有公共接口以头文件为准；引擎和工具链的行为以其 README 与测试为准。

## 9. 常见问题 FAQ

**Q1：完全不会 C++，能读懂这本书吗？**
能读大部分。第 3 章列出的 C++17 语法是最小集合，配合第 6 章的上下文可以边读边学；但完全没写过 C++
的人建议先补「类、指针、引用、编译链接」四件事，再做第 8 章的练习 1–3。

**Q2：为什么仓库里有两个「项目」？你 clone 的到底是什么？**
你 clone 的是 Designer 主仓库，它通过 Git 子模块引用 `engine/`（游戏引擎）与 `toolchain/`（构建工具链）两个独立仓库。带
`--recurse-submodules` 克隆时三者内容都齐全；不带时那两个目录是空的，需要补 `git submodule update --init --recursive`。

**Q3：没有独立显卡 / 没有 Vulkan 能跑吗？**
编辑器能启动，但画布会显示「Vulkan 不可用」的占位提示；内容编辑、项目树、检查器、保存、校验都仍然可用，构建和运行游戏也可以（游戏需要
Vulkan 才能显示，但命令行工具、测试不需要）。macOS 上 Vulkan 通过 MoltenVK 转译到 Metal，装好 Homebrew 的 `vulkan-loader`/
`molten-vk` 即可。

**Q4：第一次启动为什么看到的是启动器而不是编辑器？**
这是设计行为：没有打开项目时显示启动器。如果上次退出时项目还开着、启动设置为「恢复上次项目」，下次会直接进入主窗口。可在启动器
Settings 页或「工具 → 设置 → 启动」切换。

**Q5：为什么改了内容没保存？**
编辑只修改内存中的 `ContentDatabase`，必须 `Ctrl+S` 保存；标题栏出现 `*`
表示有未保存修改，关闭项目或退出时会提示。保存路径只有一条（模块 → `Project` → `ContentDatabase`），如果发现磁盘没变化，先确认
`hasUnsavedChanges()` 与保存动作是否接通。

**Q6：为什么构建失败提示找不到引擎？**
生成项目时如果没有打包引擎（未勾选 Bundle engine sources），项目在构建时需要能找到引擎源码：通过 `-DVSTG_ENGINE_DIR`、环境变量
`VSTG_ENGINE_DIR`、清单里的 `enginePath`，或者 `vendor/VulkanSTG_Engine/` 副本。编辑器内置构建会自动传入 `VSTG_ENGINE_DIR`
，项目目录里手动构建则要保证上面任一来源可用。

**Q7：编辑器预览和真正跑起来的游戏会不一致吗？**
正常情况下不会：预览用引擎的 `StagePreview` 等类，游戏用同一个引擎的 `Application`/`GameSession`，两边读同一份内容
JSON。唯一需要注意的差异是「编辑器辅助叠加层」（事件标记、网格、安全区）只在编辑器里画，以及预览的播放速度/暂停是编辑器行为。

**Q8：为什么语言切换后有些文字仍是英文？**
说明该字符串还没有对应语言的目录条目。目录以英文源文本为键，缺失时的回退顺序是当前语言 → 英文目录 → 调用点 fallback。跑
`python3 scripts/extract_i18n.py --check` 会列出缺失项。

**Q9：为什么在画布上点选的对象和看到的对不上？**
命中测试必须复用绘制时的几何（`pickEventAt`、`pickElementAt` 等）；如果有缩放，点击坐标要经过 `mapWindowToLogical()`
的逆变换。新写的场景如果把绘制和命中测试各写一套几何，就会出现偏移。

**Q10：为什么关闭程序时崩溃 / 偶尔崩溃？**
如果崩溃发生在退出时，几乎总是拆卸顺序问题（`PreviewScene` 在模块销毁后仍被渲染帧访问）。检查
`DesignerApplication::shutdown()` 的步骤是否被改动，以及是否有人在析构函数或定时器回调里碰画布/场景。

**Q11：你能用外部编辑器改 `Content/` 里的 JSON 吗？**
可以。内容格式是公开的 schema v2（见 `docs/PROJECT_FORMAT.md`），保存是确定性的。但要注意：编辑器打开项目时一次性加载内容，外部修改需要重新打开项目或触发重新加载才会生效；手改要遵守
id 规则与 `formatVersion`。

**Q12：模块为什么是静态注册？能写插件吗？**
当前版本（2.0）是静态注册：十个模块在 `BuiltinModules.cpp` 里编译期注册，没有动态 ABI 插件加载。`EditorModule`
的边界是为未来插件化预留的（架构文档把它列为「明确的非目标」之一），但现阶段新增编辑器必须改源码重新编译。

**Q13：为什么画布尺寸和 960×720 不一样？**
游戏画面布局（`vstg::data::GameScreenLayout`）可以给游戏区加侧栏或底栏，画布逻辑尺寸取布局的包围盒（如东方经典布局是
1280×720）。这是设计要求，不要写死 960×720，布局相关代码要读 `data::layoutMetrics()`。

**Q14：想参与开发，从哪里开始？**
先读 `docs/ARCHITECTURE.md` 与 `designer/MODULE_GUIDE.md`，跑通构建与测试，再从第 8 章的练习 1–5 开始做小改动。提交前确保构建警告干净、
`ctest` 通过、`extract_i18n.py --check` 通过。

## 10. 术语表

| 中文            | English              | 含义                                                                       |
|-----------------|----------------------|----------------------------------------------------------------------------|
| 项目            | project              | 一个包含 `project.vstg.json` 的文件夹，可在 Designer 中打开和构建          |
| 项目清单        | project manifest     | `project.vstg.json`，记录项目 id、本地化名称、内容/源码/构建目录、引擎路径 |
| 内容            | content              | 项目的全部游戏数据，位于 `Content/`，schema v2 的 JSON 文档加二进制资源    |
| 内容数据库      | content database     | `vstg::data::ContentDatabase`，内存中的内容数据源与唯一 I/O 入口           |
| 清单            | manifest             | 同「项目清单」；`Content/game.json` 则是游戏清单（入口、分辨率、tick 率）  |
| 文档            | document             | 内容数据库中的一份内容文件（一个关卡、一个弹幕模式……）                     |
| 模块            | module               | 一个功能编辑器，`EditorModule` 的子类，共十个                              |
| 检查器          | inspector            | 右侧停靠面板，编辑当前选中对象的属性                                       |
| 时间轴          | timeline             | 底部按 tick 排列事件的编辑控件（关卡、弹幕、剧情等）                       |
| 画布            | canvas               | 主窗口中央的 Vulkan 渲染面，唯一渲染游戏画面的地方                         |
| 预览场景        | preview scene        | `PreviewScene`，模块交给画布绘制的接口；实际绘制委托引擎预览类             |
| 启动器          | launcher             | 未打开项目时的欢迎窗口（Projects/Settings/About 三页）                     |
| 撤销栈          | undo stack           | Qt `QUndoStack`，每个文档一份，保存快照命令                                |
| 固定步长        | fixed timestep       | 模拟严格按固定时间间隔推进（默认 60 Hz），保证确定性                       |
| 逻辑帧 / tick   | tick                 | 一次模拟更新；默认 60 tick = 1 秒                                          |
| 确定性          | deterministic        | 相同内容 + 相同输入 + 相同随机种子 ⇒ 同一 tick 的 `stateHash()` 相同       |
| 精灵批处理      | sprite batch         | 把大量四边形按纹理/管线合批提交的 2D 渲染技术（引擎 `Renderer2D`）         |
| 交换链          | swapchain            | 一组轮流显示到屏幕的图像缓冲，Vulkan 呈现画面的机制                        |
| 渲染通道        | render pass          | Vulkan 中描述一次渲染流程（清屏、绘制、呈现）的对象                        |
| 管线            | pipeline             | 渲染状态与着色器编译结果的组合                                             |
| 着色器          | shader               | 运行在 GPU 上的小程序（引擎有精灵顶点/片元着色器）                         |
| 校验            | validation           | 用工具链检查内容 schema、引用、id 一致性等                                 |
| 诊断信息        | diagnostic           | 一条校验结果：严重级别、代码、文件、JSON 指针、消息                        |
| 打包 / 归档     | pack / archive       | 工具链把内容打成确定性的 `.vstgpack`（带 CRC32）                           |
| 回放            | replay               | 确定性输入记录 `.vstgreplay`，用于回归测试与玩家回放                       |
| 脚手架 / 生成器 | scaffold / generator | 工具链中生成项目目录与内容的组件（`ProjectGenerator`）                     |
| 退出码          | exit code            | 命令行程序返回值：0 成功、1 校验失败、2 用法错误等（见工具链 README）      |
| 本地化文本      | LocalizedText        | `{"en": "...", "zh-CN": "..."}` 形式的多语言文本值                         |
| 子模块          | submodule            | git submodule，主仓库引用的独立仓库（`engine/`、`toolchain/`）             |
| 布局            | layout               | 游戏画面布局（游戏区 + 侧栏/底栏），影响画布逻辑尺寸                       |
| 逻辑分辨率      | logical resolution   | 游戏坐标空间大小，默认 960×720；布局可能使画布更大                         |
| CMake 目标      | CMake target         | 一个可执行文件或库（如 `vstg_designer`、`vstg::engine`）                   |

**小结**

- 七条端到端流程覆盖了从启动到退出的全部主要路径，重点是「谁调用谁」和「顺序为什么重要」。
- 学习路线分六个阶段，从「用起来」到「改起来」，配十个由易到难的练习。
- FAQ 集中回答了环境、构建、预览一致性、崩溃排查、本地化、插件化等高频疑问。
- 术语表统一了全书用词，遇到不熟悉的词可以随时回查。

到这里，Designer 的指南就完整了：第 1–5 章建立全景与背景知识，第 6 章逐文件讲解代码，第 7–10 章串起流程、给出学习路径与参考资料。下一步就是打开编辑器、按第
8 章的练习动手改一处代码——那才是真正读懂一个项目的开始。

## 附录 A 全文件索引

下表把本项目所有代码文件索引到它们在正文中的小节，方便按文件学习或查找。行数来自撰写本文时的统计，仅用于估计阅读量。

| 小节 | 文件                                                                 | 行数 |
|------|----------------------------------------------------------------------|------|
| 6.1  | `CMakeLists.txt`                                                     | 153  |
| 6.1  | `CMakePresets.json`                                                  | 85   |
| 6.1  | `designer/CMakeLists.txt`                                            | 241  |
| 6.10 | `designer/framework/shortcuts/ShortcutManager.cpp`                   | 432  |
| 6.10 | `designer/framework/shortcuts/ShortcutManager.hpp`                   | 126  |
| 6.11 | `designer/framework/theme/ThemeManager.cpp`                          | 168  |
| 6.11 | `designer/framework/theme/ThemeManager.hpp`                          | 60   |
| 6.12 | `designer/framework/validation/ValidationService.cpp`                | 113  |
| 6.12 | `designer/framework/validation/ValidationService.hpp`                | 57   |
| 6.13 | `designer/framework/widgets/ColorButton.cpp`                         | 128  |
| 6.13 | `designer/framework/widgets/ColorButton.hpp`                         | 72   |
| 6.13 | `designer/framework/widgets/PathActions.cpp`                         | 206  |
| 6.13 | `designer/framework/widgets/PathActions.hpp`                         | 96   |
| 6.13 | `designer/framework/widgets/PropertyGrid.cpp`                        | 303  |
| 6.13 | `designer/framework/widgets/PropertyGrid.hpp`                        | 141  |
| 6.13 | `designer/framework/widgets/TimelineModel.hpp`                       | 220  |
| 6.13 | `designer/framework/widgets/TimelineWidget.cpp`                      | 1480 |
| 6.13 | `designer/framework/widgets/TimelineWidget.hpp`                      | 314  |
| 6.13 | `designer/framework/widgets/Vector2Edit.cpp`                         | 83   |
| 6.13 | `designer/framework/widgets/Vector2Edit.hpp`                         | 57   |
| 6.14 | `designer/platform/vulkan/CanvasWindow.cpp`                          | 540  |
| 6.14 | `designer/platform/vulkan/CanvasWindow.hpp`                          | 173  |
| 6.15 | `designer/app/CanvasGlyphs.hpp`                                      | 36   |
| 6.15 | `designer/app/DesignerApplication.cpp`                               | 605  |
| 6.15 | `designer/app/DesignerApplication.hpp`                               | 170  |
| 6.15 | `designer/app/LauncherWindow.cpp`                                    | 1066 |
| 6.15 | `designer/app/LauncherWindow.hpp`                                    | 182  |
| 6.15 | `designer/app/MainWindow.cpp`                                        | 1989 |
| 6.15 | `designer/app/MainWindow.hpp`                                        | 311  |
| 6.15 | `designer/app/main.cpp`                                              | 46   |
| 6.16 | `designer/app/dialogs/AboutContent.cpp`                              | 182  |
| 6.16 | `designer/app/dialogs/AboutContent.hpp`                              | 66   |
| 6.16 | `designer/app/dialogs/AboutDialog.cpp`                               | 130  |
| 6.16 | `designer/app/dialogs/AboutDialog.hpp`                               | 58   |
| 6.16 | `designer/app/dialogs/DialogSupport.hpp`                             | 226  |
| 6.16 | `designer/app/dialogs/HelpCenter.cpp`                                | 422  |
| 6.16 | `designer/app/dialogs/HelpCenter.hpp`                                | 103  |
| 6.16 | `designer/app/dialogs/I18N_KEYS.md`                                  | 225  |
| 6.16 | `designer/app/dialogs/ManualDialog.cpp`                              | 270  |
| 6.16 | `designer/app/dialogs/ManualDialog.hpp`                              | 72   |
| 6.16 | `designer/app/dialogs/MarkdownDocument.cpp`                          | 180  |
| 6.16 | `designer/app/dialogs/MarkdownDocument.hpp`                          | 51   |
| 6.16 | `designer/app/dialogs/NewProjectDialog.cpp`                          | 512  |
| 6.16 | `designer/app/dialogs/NewProjectDialog.hpp`                          | 131  |
| 6.16 | `designer/app/dialogs/ResolutionTestDialog.cpp`                      | 481  |
| 6.16 | `designer/app/dialogs/ResolutionTestDialog.hpp`                      | 97   |
| 6.16 | `designer/app/dialogs/SettingsDialog.cpp`                            | 89   |
| 6.16 | `designer/app/dialogs/SettingsDialog.hpp`                            | 62   |
| 6.16 | `designer/app/dialogs/SettingsPanel.cpp`                             | 709  |
| 6.16 | `designer/app/dialogs/SettingsPanel.hpp`                             | 159  |
| 6.16 | `designer/app/dialogs/ShortcutCheatSheetDialog.cpp`                  | 360  |
| 6.16 | `designer/app/dialogs/ShortcutCheatSheetDialog.hpp`                  | 82   |
| 6.16 | `designer/app/dialogs/ShortcutEditorDialog.cpp`                      | 553  |
| 6.16 | `designer/app/dialogs/ShortcutEditorDialog.hpp`                      | 109  |
| 6.17 | `designer/app/panels/LogPanel.cpp`                                   | 54   |
| 6.17 | `designer/app/panels/LogPanel.hpp`                                   | 39   |
| 6.17 | `designer/app/panels/ProjectPanel.cpp`                               | 341  |
| 6.17 | `designer/app/panels/ProjectPanel.hpp`                               | 76   |
| 6.17 | `designer/app/panels/ValidationPanel.cpp`                            | 100  |
| 6.17 | `designer/app/panels/ValidationPanel.hpp`                            | 45   |
| 6.19 | `designer/modules/stage/StageCommands.cpp`                           | 357  |
| 6.19 | `designer/modules/stage/StageContentQuery.cpp`                       | 133  |
| 6.19 | `designer/modules/stage/StageEventEditor.cpp`                        | 590  |
| 6.19 | `designer/modules/stage/StageInspector.cpp`                          | 392  |
| 6.19 | `designer/modules/stage/StageInspector.hpp`                          | 87   |
| 6.19 | `designer/modules/stage/StageModule.cpp`                             | 676  |
| 6.19 | `designer/modules/stage/StageModule.hpp`                             | 321  |
| 6.19 | `designer/modules/stage/StagePreviewScene.cpp`                       | 316  |
| 6.19 | `designer/modules/stage/StagePreviewScene.hpp`                       | 118  |
| 6.19 | `designer/modules/stage/StageSupport.hpp`                            | 374  |
| 6.19 | `designer/modules/stage/StageTimeline.cpp`                           | 319  |
| 6.19 | `designer/modules/stage/StageTimeline.hpp`                           | 62   |
| 6.19 | `designer/modules/stage/StageValidation.cpp`                         | 210  |
| 6.2  | `designer/framework/assets/AssetDatabase.cpp`                        | 398  |
| 6.2  | `designer/framework/assets/AssetDatabase.hpp`                        | 92   |
| 6.20 | `designer/modules/danmaku/DanmakuEmitterEditor.cpp`                  | 337  |
| 6.20 | `designer/modules/danmaku/DanmakuInspector.cpp`                      | 220  |
| 6.20 | `designer/modules/danmaku/DanmakuInspector.hpp`                      | 71   |
| 6.20 | `designer/modules/danmaku/DanmakuModule.cpp`                         | 696  |
| 6.20 | `designer/modules/danmaku/DanmakuModule.hpp`                         | 254  |
| 6.20 | `designer/modules/danmaku/DanmakuPreviewScene.cpp`                   | 251  |
| 6.20 | `designer/modules/danmaku/DanmakuPreviewScene.hpp`                   | 99   |
| 6.20 | `designer/modules/danmaku/DanmakuQuery.cpp`                          | 98   |
| 6.20 | `designer/modules/danmaku/DanmakuSupport.hpp`                        | 286  |
| 6.20 | `designer/modules/danmaku/DanmakuValidation.cpp`                     | 84   |
| 6.20 | `designer/modules/danmaku/EmitterTimeline.cpp`                       | 220  |
| 6.20 | `designer/modules/danmaku/EmitterTimeline.hpp`                       | 59   |
| 6.21 | `designer/modules/bullet/AdvancedBulletEditor.cpp`                   | 350  |
| 6.21 | `designer/modules/bullet/AdvancedBulletEditor.hpp`                   | 58   |
| 6.21 | `designer/modules/bullet/AdvancedBulletSim.cpp`                      | 217  |
| 6.21 | `designer/modules/bullet/AdvancedBulletSim.hpp`                      | 101  |
| 6.21 | `designer/modules/bullet/BulletDocumentPanel.cpp`                    | 296  |
| 6.21 | `designer/modules/bullet/BulletDocumentPanel.hpp`                    | 100  |
| 6.21 | `designer/modules/bullet/BulletEditorSupport.cpp`                    | 187  |
| 6.21 | `designer/modules/bullet/BulletEditorSupport.hpp`                    | 164  |
| 6.21 | `designer/modules/bullet/BulletModule.cpp`                           | 907  |
| 6.21 | `designer/modules/bullet/BulletModule.hpp`                           | 192  |
| 6.21 | `designer/modules/bullet/BulletPreviewScene.cpp`                     | 589  |
| 6.21 | `designer/modules/bullet/BulletPreviewScene.hpp`                     | 144  |
| 6.21 | `designer/modules/bullet/CurvePlot.cpp`                              | 222  |
| 6.21 | `designer/modules/bullet/CurvePlot.hpp`                              | 61   |
| 6.21 | `designer/modules/bullet/LaserEditor.cpp`                            | 377  |
| 6.21 | `designer/modules/bullet/LaserEditor.hpp`                            | 87   |
| 6.21 | `designer/modules/bullet/LocalizedTextEdit.cpp`                      | 93   |
| 6.21 | `designer/modules/bullet/LocalizedTextEdit.hpp`                      | 63   |
| 6.21 | `designer/modules/bullet/MathMotionEditor.cpp`                       | 829  |
| 6.21 | `designer/modules/bullet/MathMotionEditor.hpp`                       | 154  |
| 6.21 | `designer/modules/bullet/ShapeEditor.cpp`                            | 414  |
| 6.21 | `designer/modules/bullet/ShapeEditor.hpp`                            | 74   |
| 6.21 | `designer/modules/bullet/SpellCardEditor.cpp`                        | 448  |
| 6.21 | `designer/modules/bullet/SpellCardEditor.hpp`                        | 58   |
| 6.21 | `designer/modules/bullet/TexturePicker.cpp`                          | 174  |
| 6.21 | `designer/modules/bullet/TexturePicker.hpp`                          | 67   |
| 6.22 | `designer/modules/screens/NarrativeWidgets.cpp`                      | 537  |
| 6.22 | `designer/modules/screens/NarrativeWidgets.hpp`                      | 219  |
| 6.22 | `designer/modules/screens/ScreenElementPanel.cpp`                    | 685  |
| 6.22 | `designer/modules/screens/ScreenElementPanel.hpp`                    | 124  |
| 6.22 | `designer/modules/screens/ScreenPreviewScene.cpp`                    | 356  |
| 6.22 | `designer/modules/screens/ScreenPreviewScene.hpp`                    | 151  |
| 6.22 | `designer/modules/screens/ScreensInspector.cpp`                      | 611  |
| 6.22 | `designer/modules/screens/ScreensInspector.hpp`                      | 135  |
| 6.22 | `designer/modules/screens/ScreensModule.cpp`                         | 650  |
| 6.22 | `designer/modules/screens/ScreensModule.hpp`                         | 170  |
| 6.23 | `designer/modules/story/StoryEndingsEditor.cpp`                      | 422  |
| 6.23 | `designer/modules/story/StoryEndingsEditor.hpp`                      | 90   |
| 6.23 | `designer/modules/story/StoryFlowWidget.cpp`                         | 162  |
| 6.23 | `designer/modules/story/StoryFlowWidget.hpp`                         | 56   |
| 6.23 | `designer/modules/story/StoryModule.cpp`                             | 630  |
| 6.23 | `designer/modules/story/StoryModule.hpp`                             | 172  |
| 6.23 | `designer/modules/story/StoryNodeInspector.cpp`                      | 588  |
| 6.23 | `designer/modules/story/StoryNodeInspector.hpp`                      | 102  |
| 6.23 | `designer/modules/story/StoryPreviewScene.cpp`                       | 252  |
| 6.23 | `designer/modules/story/StoryPreviewScene.hpp`                       | 124  |
| 6.23 | `designer/modules/story/StoryStructurePanel.cpp`                     | 601  |
| 6.23 | `designer/modules/story/StoryStructurePanel.hpp`                     | 127  |
| 6.24 | `designer/modules/character/CharacterInspector.cpp`                  | 271  |
| 6.24 | `designer/modules/character/CharacterInspector.hpp`                  | 61   |
| 6.24 | `designer/modules/character/CharacterModule.cpp`                     | 646  |
| 6.24 | `designer/modules/character/CharacterModule.hpp`                     | 174  |
| 6.24 | `designer/modules/character/CharacterPreviewScene.cpp`               | 532  |
| 6.24 | `designer/modules/character/CharacterPreviewScene.hpp`               | 151  |
| 6.24 | `designer/modules/character/PortraitEditor.cpp`                      | 703  |
| 6.24 | `designer/modules/character/PortraitEditor.hpp`                      | 134  |
| 6.25 | `designer/modules/background/BackgroundInspector.cpp`                | 572  |
| 6.25 | `designer/modules/background/BackgroundInspector.hpp`                | 100  |
| 6.25 | `designer/modules/background/BackgroundLocalizedTextEdit.cpp`        | 61   |
| 6.25 | `designer/modules/background/BackgroundLocalizedTextEdit.hpp`        | 41   |
| 6.25 | `designer/modules/background/BackgroundModule.cpp`                   | 427  |
| 6.25 | `designer/modules/background/BackgroundModule.hpp`                   | 133  |
| 6.25 | `designer/modules/background/BackgroundPreviewScene.cpp`             | 190  |
| 6.25 | `designer/modules/background/BackgroundPreviewScene.hpp`             | 72   |
| 6.25 | `designer/modules/background/BackgroundSupport.cpp`                  | 44   |
| 6.25 | `designer/modules/background/BackgroundSupport.hpp`                  | 36   |
| 6.26 | `designer/modules/audio/AudioAuditioner.cpp`                         | 276  |
| 6.26 | `designer/modules/audio/AudioAuditioner.hpp`                         | 92   |
| 6.26 | `designer/modules/audio/AudioInspector.cpp`                          | 671  |
| 6.26 | `designer/modules/audio/AudioInspector.hpp`                          | 122  |
| 6.26 | `designer/modules/audio/AudioLocalizedTextEdit.cpp`                  | 60   |
| 6.26 | `designer/modules/audio/AudioLocalizedTextEdit.hpp`                  | 42   |
| 6.26 | `designer/modules/audio/AudioModule.cpp`                             | 634  |
| 6.26 | `designer/modules/audio/AudioModule.hpp`                             | 153  |
| 6.26 | `designer/modules/audio/AudioPreviewScene.cpp`                       | 408  |
| 6.26 | `designer/modules/audio/AudioPreviewScene.hpp`                       | 79   |
| 6.26 | `designer/modules/audio/AudioSupport.cpp`                            | 74   |
| 6.26 | `designer/modules/audio/AudioSupport.hpp`                            | 48   |
| 6.26 | `designer/modules/audio/AudioTagEditor.cpp`                          | 123  |
| 6.26 | `designer/modules/audio/AudioTagEditor.hpp`                          | 66   |
| 6.27 | `designer/modules/fonts/FontLocalizedTextEdit.cpp`                   | 44   |
| 6.27 | `designer/modules/fonts/FontLocalizedTextEdit.hpp`                   | 39   |
| 6.27 | `designer/modules/fonts/FontPreviewScene.cpp`                        | 486  |
| 6.27 | `designer/modules/fonts/FontPreviewScene.hpp`                        | 100  |
| 6.27 | `designer/modules/fonts/FontsInspector.cpp`                          | 600  |
| 6.27 | `designer/modules/fonts/FontsInspector.hpp`                          | 109  |
| 6.27 | `designer/modules/fonts/FontsModule.cpp`                             | 569  |
| 6.27 | `designer/modules/fonts/FontsModule.hpp`                             | 134  |
| 6.27 | `designer/modules/fonts/FontsSupport.cpp`                            | 135  |
| 6.27 | `designer/modules/fonts/FontsSupport.hpp`                            | 57   |
| 6.28 | `designer/modules/config/BgmStyleTable.cpp`                          | 284  |
| 6.28 | `designer/modules/config/BgmStyleTable.hpp`                          | 65   |
| 6.28 | `designer/modules/config/ConfigInspector.cpp`                        | 634  |
| 6.28 | `designer/modules/config/ConfigInspector.hpp`                        | 109  |
| 6.28 | `designer/modules/config/ConfigLocalizedTextEdit.cpp`                | 56   |
| 6.28 | `designer/modules/config/ConfigLocalizedTextEdit.hpp`                | 38   |
| 6.28 | `designer/modules/config/ConfigModule.cpp`                           | 711  |
| 6.28 | `designer/modules/config/ConfigModule.hpp`                           | 138  |
| 6.28 | `designer/modules/config/ConfigPreviewScene.cpp`                     | 532  |
| 6.28 | `designer/modules/config/ConfigPreviewScene.hpp`                     | 71   |
| 6.28 | `designer/modules/config/ConfigSupport.cpp`                          | 294  |
| 6.28 | `designer/modules/config/ConfigSupport.hpp`                          | 74   |
| 6.28 | `designer/modules/config/KeyBindingTable.cpp`                        | 223  |
| 6.28 | `designer/modules/config/KeyBindingTable.hpp`                        | 65   |
| 6.28 | `designer/modules/config/KeyCaptureButton.cpp`                       | 122  |
| 6.28 | `designer/modules/config/KeyCaptureButton.hpp`                       | 60   |
| 6.28 | `designer/modules/config/ResolutionPresetTable.cpp`                  | 260  |
| 6.28 | `designer/modules/config/ResolutionPresetTable.hpp`                  | 64   |
| 6.28 | `designer/modules/config/ScreenLayoutEditor.cpp`                     | 617  |
| 6.28 | `designer/modules/config/ScreenLayoutEditor.hpp`                     | 113  |
| 6.29 | `designer/MODULE_GUIDE.md`                                           | 240  |
| 6.29 | `designer/modules/BuiltinModules.cpp`                                | 35   |
| 6.3  | `designer/framework/canvas/CanvasGeometry.hpp`                       | 94   |
| 6.3  | `designer/framework/canvas/CanvasManager.cpp`                        | 401  |
| 6.3  | `designer/framework/canvas/CanvasManager.hpp`                        | 212  |
| 6.3  | `designer/framework/canvas/PreviewScene.hpp`                         | 102  |
| 6.30 | `designer/tests/TestCanvasGeometry.cpp`                              | 133  |
| 6.30 | `designer/tests/TestExpression.cpp`                                  | 754  |
| 6.30 | `designer/tests/TestHarness.hpp`                                     | 211  |
| 6.30 | `designer/tests/TestI18n.cpp`                                        | 713  |
| 6.30 | `designer/tests/TestMain.cpp`                                        | 261  |
| 6.30 | `designer/tests/TestMarkdown.cpp`                                    | 77   |
| 6.30 | `designer/tests/TestProjectFolder.cpp`                               | 151  |
| 6.30 | `designer/tests/TestSettings.cpp`                                    | 462  |
| 6.30 | `designer/tests/TestShortcuts.cpp`                                   | 495  |
| 6.30 | `designer/tests/TestTheme.cpp`                                       | 230  |
| 6.31 | `designer/resources/app.rc.in`                                       | 7    |
| 6.31 | `designer/resources/i18n/en.json`                                    | 1289 |
| 6.31 | `designer/resources/i18n/ja.json`                                    | 1289 |
| 6.31 | `designer/resources/i18n/ko.json`                                    | 1289 |
| 6.31 | `designer/resources/i18n/zh-CN.json`                                 | 1289 |
| 6.31 | `designer/resources/i18n/zh-TW.json`                                 | 1289 |
| 6.31 | `designer/resources/themes/dark.qss`                                 | 808  |
| 6.31 | `designer/resources/themes/light.qss`                                | 802  |
| 6.32 | `scripts/build.sh`                                                   | 39   |
| 6.32 | `scripts/extract_i18n.py`                                            | 238  |
| 6.32 | `scripts/make_app_icon.py`                                           | 118  |
| 6.32 | `scripts/run.sh`                                                     | 15   |
| 6.32 | `scripts/test.sh`                                                    | 26   |
| 6.33 | `examples/StarterProject/CMakeLists.txt`                             | 110  |
| 6.33 | `examples/StarterProject/CMakePresets.json`                          | 42   |
| 6.33 | `examples/StarterProject/Content/audio/bgm_battle.json`              | 22   |
| 6.33 | `examples/StarterProject/Content/audio/bgm_boss.json`                | 23   |
| 6.33 | `examples/StarterProject/Content/audio/bgm_night.json`               | 22   |
| 6.33 | `examples/StarterProject/Content/audio/sfx_shot.json`                | 20   |
| 6.33 | `examples/StarterProject/Content/backgrounds/bg_night.json`          | 53   |
| 6.33 | `examples/StarterProject/Content/bullets/advanced/bullet_burst.json` | 30   |
| 6.33 | `examples/StarterProject/Content/bullets/lasers/boss_laser.json`     | 30   |
| 6.33 | `examples/StarterProject/Content/bullets/motions/drift_a.json`       | 28   |
| 6.33 | `examples/StarterProject/Content/bullets/shapes/bullet_orb.json`     | 26   |
| 6.33 | `examples/StarterProject/Content/characters/boss.json`               | 68   |
| 6.33 | `examples/StarterProject/Content/characters/player.json`             | 68   |
| 6.33 | `examples/StarterProject/Content/config/default.json`                | 195  |
| 6.33 | `examples/StarterProject/Content/danmaku/pattern_boss.json`          | 140  |
| 6.33 | `examples/StarterProject/Content/danmaku/pattern_intro.json`         | 98   |
| 6.33 | `examples/StarterProject/Content/dialogue/boss_intro.json`           | 45   |
| 6.33 | `examples/StarterProject/Content/dialogue/intro.json`                | 45   |
| 6.33 | `examples/StarterProject/Content/fonts/main_font.json`               | 34   |
| 6.33 | `examples/StarterProject/Content/game.json`                          | 34   |
| 6.33 | `examples/StarterProject/Content/screens/ending.json`                | 161  |
| 6.33 | `examples/StarterProject/Content/screens/game_over.json`             | 161  |
| 6.33 | `examples/StarterProject/Content/screens/hud.json`                   | 345  |
| 6.33 | `examples/StarterProject/Content/screens/main_menu.json`             | 253  |
| 6.33 | `examples/StarterProject/Content/screens/splash.json`                | 161  |
| 6.33 | `examples/StarterProject/Content/screens/title.json`                 | 161  |
| 6.33 | `examples/StarterProject/Content/spellcards/boss_spell.json`         | 49   |
| 6.33 | `examples/StarterProject/Content/stages/stage_01.json`               | 174  |
| 6.33 | `examples/StarterProject/Content/stories/main_story.json`            | 308  |
| 6.33 | `examples/StarterProject/Source/GameApp.cpp`                         | 1356 |
| 6.33 | `examples/StarterProject/Source/GameApp.hpp`                         | 212  |
| 6.33 | `examples/StarterProject/Source/GameInfo.hpp`                        | 15   |
| 6.33 | `examples/StarterProject/Source/HudStrings.hpp`                      | 105  |
| 6.33 | `examples/StarterProject/Source/main.cpp`                            | 172  |
| 6.33 | `examples/StarterProject/cmake/ProjectDefaults.cmake`                | 12   |
| 6.33 | `examples/StarterProject/project.vstg.json`                          | 28   |
| 6.33 | `examples/StarterProject/scripts/build.bat`                          | 38   |
| 6.33 | `examples/StarterProject/scripts/build.sh`                           | 52   |
| 6.33 | `examples/StarterProject/scripts/run.bat`                            | 15   |
| 6.33 | `examples/StarterProject/scripts/run.sh`                             | 18   |
| 6.4  | `designer/framework/documents/DocumentManager.cpp`                   | 180  |
| 6.4  | `designer/framework/documents/DocumentManager.hpp`                   | 82   |
| 6.5  | `designer/framework/i18n/LanguageManager.cpp`                        | 210  |
| 6.5  | `designer/framework/i18n/LanguageManager.hpp`                        | 83   |
| 6.6  | `designer/framework/mathexpr/Expression.cpp`                         | 1167 |
| 6.6  | `designer/framework/mathexpr/Expression.hpp`                         | 102  |
| 6.7  | `designer/framework/module/BuiltinModules.hpp`                       | 11   |
| 6.7  | `designer/framework/module/EditorModule.hpp`                         | 141  |
| 6.7  | `designer/framework/module/ModuleRegistry.cpp`                       | 118  |
| 6.7  | `designer/framework/module/ModuleRegistry.hpp`                       | 73   |
| 6.8  | `designer/framework/project/BuildRunner.cpp`                         | 279  |
| 6.8  | `designer/framework/project/BuildRunner.hpp`                         | 90   |
| 6.8  | `designer/framework/project/Project.cpp`                             | 1164 |
| 6.8  | `designer/framework/project/Project.hpp`                             | 173  |
| 6.8  | `designer/framework/project/ProjectFolder.cpp`                       | 196  |
| 6.8  | `designer/framework/project/ProjectFolder.hpp`                       | 39   |
| 6.9  | `designer/framework/settings/EditorSettings.cpp`                     | 385  |
| 6.9  | `designer/framework/settings/EditorSettings.hpp`                     | 139  |
