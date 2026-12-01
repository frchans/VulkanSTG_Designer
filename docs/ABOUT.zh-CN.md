# 关于 VulkanSTG Designer

![VulkanSTG Designer 图标](images/app-icon.png)

面向东方 Project 风格弹幕射击游戏（STG）的统一创作工具：内容编辑器、实时
Vulkan 预览、内容校验，以及可生成独立可执行游戏的构建工具链。

## 版本信息

| 项目 | 值 |
|------|----|
| 编辑器 | %DESIGNER_VERSION% |
| 引擎 | %ENGINE_VERSION% |
| 工具链 | %TOOLCHAIN_VERSION% |
| Qt | %QT_VERSION% |
| 平台 | %PLATFORM% |
| Vulkan 画布 | %VULKAN% |

## 许可

以 MIT 许可证发布，完整文本见项目根目录的 `LICENSE` 文件。

## 致谢

VulkanSTG Designer、VulkanSTG 引擎与内嵌构建工具链由 VulkanSTG 项目开发。

使用的开源组件：Qt 6、Vulkan（macOS 上为 MoltenVK）、`stb_truetype`、
`nlohmann/json`、`miniaudio`。感谢所有反馈问题与贡献内容的作者。

## 如何编辑本页

本页内容来自 `docs/ABOUT.zh-CN.md`（中文界面）或 `docs/ABOUT.md`（其它语言），
在「帮助 → 关于」对话框和启动器的「关于」页面中实时渲染：

- 直接写 Markdown：标题、列表、表格、链接、图片都支持；
- `%DESIGNER_VERSION%`、`%ENGINE_VERSION%`、`%TOOLCHAIN_VERSION%`、
  `%QT_VERSION%`、`%PLATFORM%`、`%VULKAN%` 会被替换为真实值；
- 图片路径相对 `docs/`，例如 `![图标](images/app-icon.png)`；
- 删除该文件则回退到内置文本。
