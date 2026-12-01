# About VulkanSTG Designer

![VulkanSTG Designer icon](images/app-icon.png)

An integrated STG creation suite: content editors, a live Vulkan preview,
validation, and a build toolchain that produces standalone games.

## Versions

| Item | Value |
|------|-------|
| Designer | %DESIGNER_VERSION% |
| Engine | %ENGINE_VERSION% |
| Toolchain | %TOOLCHAIN_VERSION% |
| Qt | %QT_VERSION% |
| Platform | %PLATFORM% |
| Vulkan canvas | %VULKAN% |

## License

Released under the MIT License. See the `LICENSE` file in the project root for
the full text.

## Credits

VulkanSTG Designer, the VulkanSTG engine and the embedded build toolchain are
created by the VulkanSTG project.

Built with Qt 6, Vulkan (MoltenVK on macOS), `stb_truetype`, `nlohmann/json` and
`miniaudio`. Thanks to everyone who reported bugs and contributed content.

## Editing this page

This page is `docs/ABOUT.md` (or `docs/ABOUT.<locale>.md` for a localized
version). It is rendered by **Help → About** and by the launcher's **About**
page:

* write normal Markdown — headings, lists, tables, links and images all work;
* the placeholders `%DESIGNER_VERSION%`, `%ENGINE_VERSION%`,
  `%TOOLCHAIN_VERSION%`, `%QT_VERSION%`, `%PLATFORM%` and `%VULKAN%` are replaced
  with live values;
* images are relative to `docs/`, e.g. `![icon](images/app-icon.png)`;
* delete the file to fall back to the built-in text.
