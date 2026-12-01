# Designer dialog i18n keys

Auto-generated inventory of every `LanguageManager::tr(key, englishFallback)` key used by
the dialogs in `designer/app/dialogs/`. The five catalogs (`designer/resources/i18n/*.json`)
must contain one string per key below; the English fallback shown is the value used when a
catalog is missing the key (and is a reasonable starting point for `en.json`).

Total keys: **170**

## dialog.common (1 key)

| Key                    | English fallback |
|------------------------|------------------|
| `dialog.common.cancel` | Cancel           |

## dialog.about (19 keys)

| Key                              | English fallback                                                                                                                                                                                                                                                        |
|----------------------------------|-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `dialog.about.canvasNotCreated`  | n/a (canvas not created)                                                                                                                                                                                                                                                |
| `dialog.about.credits`           | VulkanSTG Designer, the VulkanSTG engine and the embedded build toolchain are created by the VulkanSTG project.\nBuilt with Qt 6, Vulkan (MoltenVK on macOS), stb_truetype, nlohmann/json and miniaudio.\nThanks to everyone who reported bugs and contributed content. |
| `dialog.about.creditsTitle`      | Credits                                                                                                                                                                                                                                                                 |
| `dialog.about.designerVersion`   | Designer version                                                                                                                                                                                                                                                        |
| `dialog.about.developmentBuild`  | development build                                                                                                                                                                                                                                                       |
| `dialog.about.engineVersion`     | Engine version                                                                                                                                                                                                                                                          |
| `dialog.about.information`       | Information                                                                                                                                                                                                                                                             |
| `dialog.about.license`           | Released under the MIT License. See the LICENSE file for the full text.                                                                                                                                                                                                 |
| `dialog.about.licenseTitle`      | License                                                                                                                                                                                                                                                                 |
| `dialog.about.platform`          | Platform                                                                                                                                                                                                                                                                |
| `dialog.about.productName`       | VulkanSTG Designer                                                                                                                                                                                                                                                      |
| `dialog.about.qtVersion`         | Qt version                                                                                                                                                                                                                                                              |
| `dialog.about.subtitle`          | An integrated STG creation suite: content editors, a live Vulkan preview, validation, and a build toolchain that produces standalone games.                                                                                                                             |
| `dialog.about.title`             | About VulkanSTG Designer                                                                                                                                                                                                                                                |
| `dialog.about.toolchainEmbedded` | embedded                                                                                                                                                                                                                                                                |
| `dialog.about.toolchainVersion`  | Toolchain version                                                                                                                                                                                                                                                       |
| `dialog.about.vulkanAvailable`   | Available                                                                                                                                                                                                                                                               |
| `dialog.about.vulkanCanvas`      | Vulkan canvas                                                                                                                                                                                                                                                           |
| `dialog.about.vulkanUnavailable` | Unavailable                                                                                                                                                                                                                                                             |

## dialog.help (2 keys)

| Key                        | English fallback                 |
|----------------------------|----------------------------------|
| `dialog.help.about`        | About                            |
| `dialog.help.aboutMissing` | The About page is not available. |

## dialog.newProject (29 keys)

| Key                                      | English fallback                                                                                                                                                                                                                                                 |
|------------------------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `dialog.newProject.browse`               | Browse...                                                                                                                                                                                                                                                        |
| `dialog.newProject.create`               | Create Project                                                                                                                                                                                                                                                   |
| `dialog.newProject.folderExists`         | A folder named "%1" already exists in that directory.                                                                                                                                                                                                            |
| `dialog.newProject.idInvalid`            | The project ID may only contain a-z, 0-9, '_' and '-'.                                                                                                                                                                                                           |
| `dialog.newProject.idRequired`           | Enter a project ID.                                                                                                                                                                                                                                              |
| `dialog.newProject.identityGroup`        | Project name                                                                                                                                                                                                                                                     |
| `dialog.newProject.locationGroup`        | Location                                                                                                                                                                                                                                                         |
| `dialog.newProject.logicalResolution`    | Logical resolution                                                                                                                                                                                                                                               |
| `dialog.newProject.name`                 | Name                                                                                                                                                                                                                                                             |
| `dialog.newProject.namePlaceholder`      | My STG Project                                                                                                                                                                                                                                                   |
| `dialog.newProject.nameRequired`         | Enter a project name.                                                                                                                                                                                                                                            |
| `dialog.newProject.optionsGroup`         | Options                                                                                                                                                                                                                                                          |
| `dialog.newProject.parentDirectory`      | Parent folder                                                                                                                                                                                                                                                    |
| `dialog.newProject.parentMissing`        | The selected parent folder does not exist.                                                                                                                                                                                                                       |
| `dialog.newProject.parentRequired`       | Choose a parent folder.                                                                                                                                                                                                                                          |
| `dialog.newProject.preview`              | Project folder: %1                                                                                                                                                                                                                                               |
| `dialog.newProject.previewEmpty`         | Choose a parent folder and a project id to see the project location.                                                                                                                                                                                             |
| `dialog.newProject.projectId`            | Project ID                                                                                                                                                                                                                                                       |
| `dialog.newProject.projectIdPlaceholder` | my_stg_project                                                                                                                                                                                                                                                   |
| `dialog.newProject.templateEmpty`        | Blank project (start from scratch)                                                                                                                                                                                                                               |
| `dialog.newProject.templateEmptyHint`    | Minimal project: project manifest, game config, one background, splash/title screens and the main font. No stages, characters, story, danmaku or audio content.                                                                                                  |
| `dialog.newProject.templateGroup`        | Project template                                                                                                                                                                                                                                                 |
| `dialog.newProject.templateNote`         | Generated from the standard STG template: project.vstg.json, a Content/ tree with a starter game.json/config/stage, a Source/ runtime, CMakeLists.txt and build scripts. The Designer opens the generated folder directly.                                       |
| `dialog.newProject.templateNoteEmpty`    | Generated as a blank project: project.vstg.json, a minimal Content/ tree (game.json, config, one background, splash/title screens, main font), a Source/ runtime, CMakeLists.txt and build scripts. Add your own stages, characters and screens in the Designer. |
| `dialog.newProject.templateStarter`      | Example project (with demo content)                                                                                                                                                                                                                              |
| `dialog.newProject.templateStarterHint`  | Complete playable example: splash, title menu, story prologue, one stage with a boss and spell card, dialogue and an ending.                                                                                                                                     |
| `dialog.newProject.title`                | New Project                                                                                                                                                                                                                                                      |
| `dialog.newProject.vendorEngine`         | Bundle engine sources                                                                                                                                                                                                                                            |
| `dialog.newProject.vendorEngineHint`     | Copies the engine source tree into the project so it builds without the Designer installation. Recommended for standalone builds.                                                                                                                                |

## dialog.resolution (25 keys)

| Key                                     | English fallback                                                                                                                                               |
|-----------------------------------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `dialog.resolution.applied`             | Applied %1 × %2 logical pixels (%3).                                                                                                                           |
| `dialog.resolution.apply`               | Apply                                                                                                                                                          |
| `dialog.resolution.capture`             | Capture Screenshot...                                                                                                                                          |
| `dialog.resolution.column.preset`       | Preset                                                                                                                                                         |
| `dialog.resolution.column.size`         | Logical size                                                                                                                                                   |
| `dialog.resolution.custom`              | Custom                                                                                                                                                         |
| `dialog.resolution.customSize`          | Custom size:                                                                                                                                                   |
| `dialog.resolution.dpiGroup`            | Display information                                                                                                                                            |
| `dialog.resolution.dpiInfo`             | Device pixel ratio: %1\nLogical playfield: %2 × %3\nFramebuffer at current DPI: %4 × %5                                                                        |
| `dialog.resolution.note`                | This panel only simulates how the logical playfield is presented inside the Designer canvas. The authored resolution and the project content are not modified. |
| `dialog.resolution.preset.classic`      | 4:3 Classic                                                                                                                                                    |
| `dialog.resolution.preset.fullHd`       | Full HD (16:9)                                                                                                                                                 |
| `dialog.resolution.preset.hd`           | HD (16:9)                                                                                                                                                      |
| `dialog.resolution.preset.vga`          | VGA (4:3)                                                                                                                                                      |
| `dialog.resolution.preset.xga`          | XGA (4:3)                                                                                                                                                      |
| `dialog.resolution.presetsGroup`        | Resolution presets                                                                                                                                             |
| `dialog.resolution.scalingGroup`        | Scaling mode                                                                                                                                                   |
| `dialog.resolution.scalingInteger`      | Integer scale (pixel-perfect)                                                                                                                                  |
| `dialog.resolution.scalingLetterbox`    | Letterbox (preserve aspect ratio, black bars)                                                                                                                  |
| `dialog.resolution.scalingStretch`      | Stretch (fill the canvas)                                                                                                                                      |
| `dialog.resolution.screenshotFailed`    | Could not capture a screenshot.                                                                                                                                |
| `dialog.resolution.screenshotSaved`     | Screenshot saved to %1.                                                                                                                                        |
| `dialog.resolution.title`               | Resolution Test & Simulation                                                                                                                                   |
| `dialog.resolution.vulkanAvailableHint` | Vulkan is unavailable: %1                                                                                                                                      |
| `dialog.resolution.vulkanUnavailable`   | Vulkan is unavailable, so the simulation cannot be applied: %1                                                                                                 |

## dialog.settings (52 keys)

| Key                                               | English fallback                                                                                                                                                                       |
|---------------------------------------------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `dialog.settings.appearanceGroup`                 | Appearance                                                                                                                                                                             |
| `dialog.settings.appearanceNote`                  | Language and theme are applied immediately; the other tabs are saved with Apply or OK.                                                                                                 |
| `dialog.settings.browse`                          | Browse...                                                                                                                                                                              |
| `dialog.settings.buildGroup`                      | Build                                                                                                                                                                                  |
| `dialog.settings.buildJobs`                       | Parallel jobs                                                                                                                                                                          |
| `dialog.settings.buildJobsAuto`                   | Auto (all cores)                                                                                                                                                                       |
| `dialog.settings.buildNote`                       | The preset and job count are used by the build runner. The engine source directory is used when a project is generated or built without a vendored engine.                             |
| `dialog.settings.buildPreset`                     | Build preset                                                                                                                                                                           |
| `dialog.settings.canvasDisplay`                   | Resolution simulation                                                                                                                                                                  |
| `dialog.settings.canvasFps`                       | Show FPS counter                                                                                                                                                                       |
| `dialog.settings.canvasGrid`                      | Show grid                                                                                                                                                                              |
| `dialog.settings.canvasGuides`                    | Guides & performance                                                                                                                                                                   |
| `dialog.settings.canvasNotAvailable`              | The canvas is not available in this session.                                                                                                                                           |
| `dialog.settings.canvasNote`                      | The logical resolution is the authored playfield size; scaling controls how it is mapped onto the canvas. Changes are applied to the open canvas and stored in the editor preferences. |
| `dialog.settings.canvasReady`                     | Vulkan canvas is ready.                                                                                                                                                                |
| `dialog.settings.canvasSafeArea`                  | Show safe area                                                                                                                                                                         |
| `dialog.settings.canvasVsync`                     | Enable V-Sync                                                                                                                                                                          |
| `dialog.settings.captureScreenshot`               | Capture Screenshot...                                                                                                                                                                  |
| `dialog.settings.customizeShortcuts`              | Customize Shortcuts...                                                                                                                                                                 |
| `dialog.settings.engineSourceDir`                 | Engine source directory                                                                                                                                                                |
| `dialog.settings.language`                        | Language                                                                                                                                                                               |
| `dialog.settings.languageApplied`                 | Language applied.                                                                                                                                                                      |
| `dialog.settings.logicalResolution`               | Logical resolution                                                                                                                                                                     |
| `dialog.settings.restoreDefaultShortcuts`         | Restore Default Shortcuts                                                                                                                                                              |
| `dialog.settings.restoreDefaultShortcutsQuestion` | All custom shortcuts will be replaced by the built-in defaults. Continue?                                                                                                              |
| `dialog.settings.saved`                           | Settings saved.                                                                                                                                                                        |
| `dialog.settings.scaling`                         | Scaling                                                                                                                                                                                |
| `dialog.settings.scalingInteger`                  | Integer scale (pixel-perfect)                                                                                                                                                          |
| `dialog.settings.scalingLetterbox`                | Letterbox (preserve aspect)                                                                                                                                                            |
| `dialog.settings.scalingStretch`                  | Stretch (fill the canvas)                                                                                                                                                              |
| `dialog.settings.screenshotFailed`                | Could not capture a screenshot.                                                                                                                                                        |
| `dialog.settings.screenshotSaved`                 | Screenshot saved to %1.                                                                                                                                                                |
| `dialog.settings.shortcutsNote`                   | Customize the key binding of every command in the Shortcut Editor. Changes are applied immediately and saved; conflicting assignments are refused.                                     |
| `dialog.settings.shortcutsRestored`               | Default shortcuts restored.                                                                                                                                                            |
| `dialog.settings.shortcutsUnavailable`            | Shortcut management is not available in this session.                                                                                                                                  |
| `dialog.settings.shortcutsUpdated`                | Shortcut changes are applied immediately and saved.                                                                                                                                    |
| `dialog.settings.startupGroup`                    | Startup                                                                                                                                                                                |
| `dialog.settings.startupLauncher`                 | Always show the launcher                                                                                                                                                               |
| `dialog.settings.startupNote`                     | Startup behavior is applied the next time the Designer launches.                                                                                                                       |
| `dialog.settings.startupRestore`                  | Restore the last project                                                                                                                                                               |
| `dialog.settings.tab.appearance`                  | Appearance                                                                                                                                                                             |
| `dialog.settings.tab.build`                       | Build                                                                                                                                                                                  |
| `dialog.settings.tab.canvas`                      | Canvas                                                                                                                                                                                 |
| `dialog.settings.tab.shortcuts`                   | Shortcuts                                                                                                                                                                              |
| `dialog.settings.tab.startup`                     | Startup                                                                                                                                                                                |
| `dialog.settings.theme`                           | Theme                                                                                                                                                                                  |
| `dialog.settings.themeApplied`                    | Theme applied.                                                                                                                                                                         |
| `dialog.settings.themeDark`                       | Dark                                                                                                                                                                                   |
| `dialog.settings.themeLight`                      | Light                                                                                                                                                                                  |
| `dialog.settings.title`                           | Settings                                                                                                                                                                               |
| `dialog.settings.validateBeforeBuild`             | Validate content before building                                                                                                                                                       |
| `dialog.settings.vulkanUnavailable`               | Vulkan is unavailable: %1                                                                                                                                                              |

## dialog.shortcuts (42 keys)

| Key                                  | English fallback                                                                                                   |
|--------------------------------------|--------------------------------------------------------------------------------------------------------------------|
| `dialog.shortcuts.actionReset`       | Action reset to its default shortcut.                                                                              |
| `dialog.shortcuts.applied`           | Shortcut applied.                                                                                                  |
| `dialog.shortcuts.assignFailed`      | Shortcut not applied: %1                                                                                           |
| `dialog.shortcuts.category.edit`     | Edit                                                                                                               |
| `dialog.shortcuts.category.file`     | File                                                                                                               |
| `dialog.shortcuts.category.help`     | Help                                                                                                               |
| `dialog.shortcuts.category.playback` | Playback                                                                                                           |
| `dialog.shortcuts.category.project`  | Project                                                                                                            |
| `dialog.shortcuts.category.tools`    | Tools                                                                                                              |
| `dialog.shortcuts.category.view`     | View                                                                                                               |
| `dialog.shortcuts.categoryReset`     | Category reset to its default shortcuts.                                                                           |
| `dialog.shortcuts.cheatNote`         | Customize any shortcut in Tools > Shortcut Editor. This sheet can be copied as text or saved as a PDF and printed. |
| `dialog.shortcuts.cheatSheetTitle`   | Keyboard Shortcuts                                                                                                 |
| `dialog.shortcuts.column.category`   | Category                                                                                                           |
| `dialog.shortcuts.column.command`    | Command                                                                                                            |
| `dialog.shortcuts.column.default`    | Default                                                                                                            |
| `dialog.shortcuts.column.shortcut`   | Shortcut                                                                                                           |
| `dialog.shortcuts.column.status`     | Status                                                                                                             |
| `dialog.shortcuts.commandCount`      | %1 commands                                                                                                        |
| `dialog.shortcuts.conflictTooltip`   | This shortcut is assigned to more than one command.                                                                |
| `dialog.shortcuts.conflictWith`      | "%1" is already assigned to %2.                                                                                    |
| `dialog.shortcuts.conflictsPresent`  | %1 shortcut conflict(s) exist. Reassign one of the highlighted actions.                                            |
| `dialog.shortcuts.copied`            | Copied the shortcut sheet to the clipboard.                                                                        |
| `dialog.shortcuts.copyAsText`        | Copy as Text                                                                                                       |
| `dialog.shortcuts.note`              | Shortcuts apply and are saved immediately. Recording a new key replaces that command's existing binding.           |
| `dialog.shortcuts.pdfFailed`         | Could not write the PDF file: %1                                                                                   |
| `dialog.shortcuts.pdfSaved`          | Saved the shortcut sheet to %1.                                                                                    |
| `dialog.shortcuts.primaryHint`       | Record a key combination to replace this command's current binding.                                                |
| `dialog.shortcuts.resetAction`       | Reset Action                                                                                                       |
| `dialog.shortcuts.resetAllQuestion`  | All custom shortcuts will be replaced by the built-in defaults. Continue?                                          |
| `dialog.shortcuts.resetAllTitle`     | Restore Default Shortcuts?                                                                                         |
| `dialog.shortcuts.resetCategory`     | Reset Category                                                                                                     |
| `dialog.shortcuts.restoreDefaults`   | Restore Default Shortcuts                                                                                          |
| `dialog.shortcuts.restored`          | Default shortcuts restored.                                                                                        |
| `dialog.shortcuts.saveAsPdf`         | Save as PDF...                                                                                                     |
| `dialog.shortcuts.search`            | Search                                                                                                             |
| `dialog.shortcuts.searchPlaceholder` | Filter by command, category or id...                                                                               |
| `dialog.shortcuts.status.conflict`   | Conflict                                                                                                           |
| `dialog.shortcuts.status.custom`     | Custom                                                                                                             |
| `dialog.shortcuts.status.default`    | Default                                                                                                            |
| `dialog.shortcuts.status.unbound`    | Unbound                                                                                                            |
| `dialog.shortcuts.title`             | Keyboard Shortcuts                                                                                                 |

Notes:

- Standard dialog buttons (OK / Cancel / Apply / Close / Yes / No) are Qt standard
  buttons; their labels come from the installed `qtbase_<locale>` translator through
  LanguageManager, not from these catalogs.
- `dialog.shortcuts.category.<category>` is generated at runtime for the categories
  reported by ShortcutManager; the seven above are the current built-in categories.
- Build preset names (`Debug`, `Release`, `RelWithDebInfo`, `MinSizeRel`) are CMake
  identifiers and are intentionally not translated (they must match CMake presets).
- Version strings, file paths and numeric values are data and are not translated.

