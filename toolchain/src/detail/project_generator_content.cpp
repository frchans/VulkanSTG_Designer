// Project generator: schema-v2 content documents.
//
// Every JSON document produced here follows the VulkanSTG engine content model
// (engine/include/vstg/data/Types.hpp) and the directory layout documented in
// engine/include/vstg/data/ContentDatabase.hpp:
//
//   * field keys are exactly the struct member names (camelCase);
//   * LocalizedText is a locale-keyed object, e.g. {"en": "...", "ja": "..."};
//   * Color is [r, g, b, a], Vec2 is [x, y], Rect is [x, y, w, h];
//   * enums are the lowercase strings from Types.hpp's k*Names arrays;
//   * every document has "formatVersion": 2 (the project manifest is v1);
//   * cross-document ids use plain strings and are kept consistent so
//     `vstg validate --strict` reports nothing.
//
// The starter content forms a complete playable vertical slice: splash ->
// title -> main menu -> story prologue -> stage (waves, boss, spell card) ->
// stage clear -> ending.

#include "detail/project_generator_detail.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/string_util.hpp"

namespace vstg::toolchains::detail
{
    namespace
    {
        using json = nlohmann::ordered_json;

        constexpr int kFormatVersion = 2;
        constexpr int kProjectFormatVersion = 1;
        constexpr const char *kEngineVersion = "2.0.0";

        std::string dumpJson(const json &document) { return document.dump(2) + "\n"; }

        void addJson(std::vector<GeneratedFile> &out, std::string relativePath, const json &document)
        {
            out.push_back(GeneratedFile{std::filesystem::path(std::move(relativePath)), dumpJson(document)});
        }

        // ---------------------------------------------------------------------------
        // Localized text
        // ---------------------------------------------------------------------------

        // Build one LocalizedText object for the project's authored locales.  Strings
        // that have no translation fall back to English (which the engine does anyway,
        // but authoring the fallback keeps the JSON explicit and diffable).
        json localized(const ProjectSpec &spec,
                       const char *english,
                       const char *simplifiedChinese = nullptr,
                       const char *traditionalChinese = nullptr,
                       const char *japanese = nullptr,
                       const char *korean = nullptr)
        {
            json text = json::object();
            for (const std::string &locale: spec.locales)
            {
                const char *value = english;
                if (locale == "zh-CN" && simplifiedChinese != nullptr) { value = simplifiedChinese; } else if (
                    locale == "zh-TW" && traditionalChinese != nullptr) { value = traditionalChinese; } else if (
                    locale == "ja" && japanese != nullptr) { value = japanese; } else if (
                    locale == "ko" && korean != nullptr) { value = korean; }
                text[locale] = value;
            }
            if (!text.contains(std::string("en"))) { text["en"] = english; }
            return text;
        }

        json localizedName(const ProjectSpec &spec)
        {
            json text = json::object();
            for (const std::string &locale: spec.locales) { text[locale] = spec.name; }
            if (!text.contains(std::string("en"))) { text["en"] = spec.name; }
            return text;
        }

        // ---------------------------------------------------------------------------
        // Small value helpers
        // ---------------------------------------------------------------------------

        json color(float r, float g, float b, float a = 1.0f) { return json::array({r, g, b, a}); }

        json vec2(float x, float y) { return json::array({x, y}); }

        json rect(float x, float y, float w, float h) { return json::array({x, y, w, h}); }

        json layoutRect(int x, int y, int width, int height)
        {
            json value = json::object();
            value["x"] = x;
            value["y"] = y;
            value["width"] = width;
            value["height"] = height;
            return value;
        }

        json stringArray(std::initializer_list<const char *> values)
        {
            json array = json::array();
            for (const char *value: values) { array.push_back(value); }
            return array;
        }

        json keyBinding(const char *action, int primary, int secondary)
        {
            json binding = json::object();
            binding["action"] = action;
            binding["primary"] = primary;
            binding["secondary"] = secondary;
            return binding;
        }

        json uiElement(std::string id,
                       const char *kind,
                       json text,
                       json box,
                       const char *action = "none",
                       std::string actionTarget = {},
                       int zOrder = 0,
                       float fontSize = 18.0f,
                       json textColor = nullptr,
                       json barColor = nullptr,
                       float value = 1.0f)
        {
            if (textColor.is_null()) { textColor = json::array({1.0f, 0.96f, 0.9f, 0.95f}); }
            if (barColor.is_null()) { barColor = json::array({0.95f, 0.35f, 0.55f, 1.0f}); }
            json element = json::object();
            element["id"] = std::move(id);
            element["kind"] = kind;
            element["text"] = std::move(text);
            element["texture"] = "";
            element["rect"] = std::move(box);
            element["rotation"] = 0.0f;
            element["color"] = color(1.0f, 1.0f, 1.0f, 1.0f);
            element["textColor"] = std::move(textColor);
            element["fontId"] = "main_font";
            element["fontSize"] = fontSize;
            element["zOrder"] = zOrder;
            element["visible"] = true;
            element["action"] = action;
            element["actionTarget"] = std::move(actionTarget);
            element["visibleFlag"] = "";
            element["name"] = "";
            element["value"] = value;
            element["barColor"] = std::move(barColor);
            return element;
        }

        // ---------------------------------------------------------------------------
        // Project manifest: <project>/project.vstg.json
        // ---------------------------------------------------------------------------

        json makeProjectManifest(const ProjectSpec &spec, const std::string &projectId,
                                 const std::string &enginePathForManifest)
        {
            json project = json::object();
            project["formatVersion"] = kProjectFormatVersion;
            project["projectId"] = projectId;
            project["name"] = localizedName(spec);
            project["engineVersion"] = kEngineVersion;
            project["contentRoot"] = "Content";
            project["sourceRoot"] = "Source";
            project["buildRoot"] = "Builds";
            project["cacheRoot"] = "Cache";
            project["enginePath"] = enginePathForManifest;
            project["vendoredEngine"] = spec.vendorEngine;
            project["defaultLocale"] = spec.defaultLocale;
            project["locales"] = spec.locales;
            project["gameManifest"] = "Content/game.json";
            project["buildPreset"] = "release";
            return project;
        }

        // ---------------------------------------------------------------------------
        // Content/game.json
        // ---------------------------------------------------------------------------

        json makeGameManifest(const ProjectSpec &spec, const std::string &gameId)
        {
            json game = json::object();
            game["formatVersion"] = kFormatVersion;
            game["id"] = gameId;
            game["title"] = localizedName(spec);
            game["logicalWidth"] = spec.logicalWidth;
            game["logicalHeight"] = spec.logicalHeight;
            game["tickRate"] = spec.tickRate;
            game["defaultLocale"] = spec.defaultLocale;
            game["locales"] = spec.locales;
            game["splashScreen"] = "splash";
            game["titleScreen"] = "title";
            game["story"] = "main_story";
            game["startupStage"] = "stage_01";
            game["gameConfig"] = "default";
            game["characters"] = json::array({"player", "boss"});
            game["stages"] = json::array({"stage_01"});
            return game;
        }

        // Empty template: the same manifest shape without example entry points.
        // The splash/title screens and the game config are the only references.
        json makeEmptyGameManifest(const ProjectSpec &spec, const std::string &gameId)
        {
            json game = json::object();
            game["formatVersion"] = kFormatVersion;
            game["id"] = gameId;
            game["title"] = localizedName(spec);
            game["logicalWidth"] = spec.logicalWidth;
            game["logicalHeight"] = spec.logicalHeight;
            game["tickRate"] = spec.tickRate;
            game["defaultLocale"] = spec.defaultLocale;
            game["locales"] = spec.locales;
            game["splashScreen"] = "splash";
            game["titleScreen"] = "title";
            game["story"] = "";
            game["startupStage"] = "";
            game["gameConfig"] = "default";
            return game;
        }

        // ---------------------------------------------------------------------------
        // Content/config/default.json
        // ---------------------------------------------------------------------------

        // Game screen layout block (UPGRADE_SPEC §2).  The preset geometry is mirrored
        // from the engine's layoutMetrics()/applyScreenLayoutPreset() contract so the
        // generated project is complete and self-describing.
        json makeScreenLayout(const ProjectSpec &spec, bool empty)
        {
            const ProjectGenerator::LayoutPresetGeometry geometry =
                    ProjectGenerator::layoutPresetGeometry(spec.layoutPreset);
            json layout = json::object();
            layout["preset"] = spec.layoutPreset;
            layout["playfield"] =
                    layoutRect(geometry.playfieldX, geometry.playfieldY, geometry.playfieldWidth,
                               geometry.playfieldHeight);
            layout["sidebarVisible"] = geometry.sidebarVisible;
            layout["sidebar"] = layoutRect(geometry.sidebarX, geometry.sidebarY, geometry.sidebarWidth,
                                           geometry.sidebarHeight);
            layout["sidebarColor"] = color(0.06f, 0.05f, 0.08f, 1.0f);
            layout["sidebarTexture"] = "";
            layout["sidebarTitle"] = empty
                                         ? localized(spec, spec.name.c_str())
                                         : localized(spec, "Nightfall", "夜幕", "夜幕", "夜の訪れ",
                                                     "밤의 도래");
            layout["hudOverlayScreen"] = "";
            layout["drawSidebarHud"] = true;
            layout["showFrameBorder"] = false;
            return layout;
        }

        json makeGameConfig(const ProjectSpec &spec, bool empty = false)
        {
            json config = json::object();
            config["formatVersion"] = kFormatVersion;
            config["id"] = "default";
            config["title"] = localized(spec, "Default Configuration", "默认配置", "預設設定", "既定の設定",
                                        "기본 설정");

            // Display
            config["logicalWidth"] = spec.logicalWidth;
            config["logicalHeight"] = spec.logicalHeight;
            config["resolutionMode"] = "letterbox";
            json presets = json::array();
            const std::array<std::array < int, 3>, 3 > resolutions{
                                                       {
                                                           {spec.logicalWidth, spec.logicalHeight, 0},
                                                           {1280, 960, 1},
                                                           {1920, 1440, 2}
                                                       }
                                                   };
            for (const auto &entry: resolutions)
            {
                json preset = json::object();
                preset["label"] = localized(
                    spec, (std::to_string(entry[0]) + " x " + std::to_string(entry[1])).c_str());
                preset["width"] = entry[0];
                preset["height"] = entry[1];
                preset["simulateHighDpi"] = entry[2] != 0;
                presets.push_back(std::move(preset));
            }
            config["resolutionPresets"] = std::move(presets);
            config["vsync"] = true;
            config["frameRateLimit"] = 0;
            config["integerScaling"] = false;
            config["layout"] = makeScreenLayout(spec, empty);

            // Audio
            config["masterVolume"] = 0.9f;
            config["musicVolume"] = 0.8f;
            config["sfxVolume"] = 0.9f;
            config["voiceVolume"] = 1.0f;
            config["bgmCrossFade"] = true;
            config["bgmFadeTicks"] = 60;

            json bgmStyles = json::array();
            const auto addStyle = [&bgmStyles](const char *style, const char *trackId, int fadeTicks,
                                               int priority)
            {
                json rule = json::object();
                rule["style"] = style;
                rule["trackId"] = trackId;
                rule["fadeTicks"] = fadeTicks;
                rule["priority"] = priority;
                rule["requireFlag"] = "";
                bgmStyles.push_back(std::move(rule));
            };
            if (!empty)
            {
                addStyle("calm", "bgm_night", 60, 0);
                addStyle("battle", "bgm_battle", 45, 10);
                addStyle("boss", "bgm_boss", 30, 20);
                addStyle("spell", "bgm_boss", 20, 30);
            }
            config["bgmStyles"] = std::move(bgmStyles);

            // Input.  Key codes are platform independent values owned by the host; the
            // generated game uses the action names to select the logical buttons it
            // reads (confirm/cancel/pause/up/down/left/right/shoot/bomb/focus).
            json bindings = json::array();
            bindings.push_back(keyBinding("up", 87, 0));
            bindings.push_back(keyBinding("down", 83, 0));
            bindings.push_back(keyBinding("left", 65, 0));
            bindings.push_back(keyBinding("right", 68, 0));
            bindings.push_back(keyBinding("shoot", 90, 0));
            bindings.push_back(keyBinding("bomb", 88, 0));
            bindings.push_back(keyBinding("focus", 16, 0));
            bindings.push_back(keyBinding("pause", 27, 0));
            bindings.push_back(keyBinding("confirm", 13, 90));
            bindings.push_back(keyBinding("cancel", 8, 0));
            bindings.push_back(keyBinding("skip", 9, 0));
            config["keyBindings"] = std::move(bindings);
            config["allowPlayerRebinding"] = true;
            config["arrowKeyMode"] = 0;

            // Gameplay
            config["startingLives"] = 3;
            config["startingBombs"] = 3;
            config["defaultDifficulty"] = "Normal";
            config["showHitbox"] = true;
            config["hitboxVisualScale"] = 1.0f;
            config["continueCount"] = 3;

            // Startup flow.  The empty template has no example stage, story or
            // ending yet; the Designer's Game Config editor fills those in.
            config["splashScreen"] = "splash";
            config["titleScreen"] = "title";
            config["story"] = empty ? "" : "main_story";
            config["startupStage"] = empty ? "" : "stage_01";
            config["endingScreen"] = empty ? "" : "ending";
            config["defaultFont"] = "main_font";
            return config;
        }

        // ---------------------------------------------------------------------------
        // Content/screens/*.json
        // ---------------------------------------------------------------------------

        json makeSplashScreen(const ProjectSpec &spec)
        {
            json screen = json::object();
            screen["formatVersion"] = kFormatVersion;
            screen["id"] = "splash";
            screen["title"] = localized(spec, "Splash", "启动画面", "啟動畫面", "スプラッシュ", "시작 화면");
            screen["kind"] = "splash";
            screen["background"] = "bg_night";
            screen["music"] = "bgm_night";
            screen["ambience"] = "";
            json elements = json::array();
            elements.push_back(uiElement(
                "splash_title", "label", localizedName(spec), rect(180.0f, 220.0f, 600.0f, 90.0f), "none",
                "", 1, 42.0f));
            elements.push_back(uiElement(
                "splash_subtitle", "label",
                localized(spec, "A Vulkan STG Project", "一个 Vulkan STG 项目", "一個 Vulkan STG 專案",
                          "Vulkan STG プロジェクト", "Vulkan STG 프로젝트"),
                rect(180.0f, 320.0f, 600.0f, 40.0f), "none", "", 2, 16.0f));
            elements.push_back(uiElement(
                "splash_hint", "label",
                localized(spec, "Press Z / Enter", "按 Z / 回车键开始", "按 Z / Enter 鍵開始",
                          "Z / Enter キーで開始", "Z / Enter 키로 시작"),
                rect(280.0f, 600.0f, 400.0f, 40.0f), "none", "", 3, 16.0f));
            screen["elements"] = std::move(elements);
            screen["autoAdvanceTicks"] = 180;
            screen["nextScreen"] = "title";
            screen["skipAction"] = "confirm";
            screen["fadeInTicks"] = 30.0f;
            screen["fadeOutTicks"] = 20.0f;
            screen["drawGameWorld"] = false;
            return screen;
        }

        json makeTitleScreen(const ProjectSpec &spec)
        {
            json screen = json::object();
            screen["formatVersion"] = kFormatVersion;
            screen["id"] = "title";
            screen["title"] = localizedName(spec);
            screen["kind"] = "title";
            screen["background"] = "bg_night";
            screen["music"] = "bgm_night";
            screen["ambience"] = "";
            json elements = json::array();
            elements.push_back(uiElement(
                "title_game_name", "label", localizedName(spec), rect(120.0f, 150.0f, 720.0f, 110.0f),
                "none", "", 1, 52.0f));
            elements.push_back(uiElement(
                "title_subtitle", "label",
                localized(spec, "Nightfall at the Shrine", "神社的夜幕", "神社的夜幕", "神社の夜",
                          "신사의 밤"),
                rect(120.0f, 280.0f, 720.0f, 50.0f), "none", "", 2, 20.0f));
            elements.push_back(uiElement(
                "title_hint", "label",
                localized(spec, "Z / Enter: select    X: back    Esc: pause",
                          "Z / 回车：确认    X：返回    Esc：暂停", "Z / Enter：確認    X：返回    Esc：暫停",
                          "Z / Enter：決定    X：戻る    Esc：一時停止", "Z / Enter: 선택    X: 뒤로    Esc: 일시정지"),
                rect(180.0f, 640.0f, 600.0f, 40.0f), "none", "", 3, 12.0f));
            screen["elements"] = std::move(elements);
            screen["autoAdvanceTicks"] = 0;
            screen["nextScreen"] = "main_menu";
            screen["skipAction"] = "confirm";
            screen["fadeInTicks"] = 20.0f;
            screen["fadeOutTicks"] = 10.0f;
            screen["drawGameWorld"] = false;
            return screen;
        }

        json makeMainMenuScreen(const ProjectSpec &spec)
        {
            json screen = json::object();
            screen["formatVersion"] = kFormatVersion;
            screen["id"] = "main_menu";
            screen["title"] = localized(spec, "Main Menu", "主菜单", "主選單", "メインメニュー", "메인 메뉴");
            screen["kind"] = "main_menu";
            screen["background"] = "bg_night";
            screen["music"] = "bgm_night";
            screen["ambience"] = "";
            json elements = json::array();
            elements.push_back(uiElement(
                "menu_header", "label", localized(spec, "Main Menu", "主菜单", "主選單", "メインメニュー",
                                                  "메인 메뉴"),
                rect(280.0f, 200.0f, 400.0f, 60.0f), "none", "", 3, 30.0f));
            elements.push_back(uiElement(
                "menu_start", "button",
                localized(spec, "Start Game", "开始游戏", "開始遊戲", "ゲーム開始", "게임 시작"),
                rect(330.0f, 330.0f, 300.0f, 56.0f), "start_game", "", 2, 22.0f));
            elements.push_back(uiElement(
                "menu_story", "button", localized(spec, "Story", "剧情", "劇情", "ストーリー", "스토리"),
                rect(330.0f, 410.0f, 300.0f, 56.0f), "show_story", "main_story", 2, 22.0f));
            elements.push_back(uiElement(
                "menu_quit", "button", localized(spec, "Quit", "退出", "離開", "終了", "종료"),
                rect(330.0f, 490.0f, 300.0f, 56.0f), "quit", "", 2, 22.0f));
            elements.push_back(uiElement(
                "menu_hint", "label",
                localized(spec, "Up / Down: choose    Z / Enter: confirm",
                          "上 / 下：选择    Z / 回车：确认", "上 / 下：選擇    Z / Enter：確認",
                          "上 / 下：選択    Z / Enter：決定", "위 / 아래: 선택    Z / Enter: 확인"),
                rect(180.0f, 620.0f, 600.0f, 40.0f), "none", "", 1, 12.0f));
            screen["elements"] = std::move(elements);
            screen["autoAdvanceTicks"] = 0;
            screen["nextScreen"] = "";
            screen["skipAction"] = "cancel";
            screen["fadeInTicks"] = 10.0f;
            screen["fadeOutTicks"] = 10.0f;
            screen["drawGameWorld"] = false;
            return screen;
        }

        json makeHudScreen(const ProjectSpec &spec)
        {
            json screen = json::object();
            screen["formatVersion"] = kFormatVersion;
            screen["id"] = "hud";
            screen["title"] = localized(spec, "Heads-up Display", "抬头显示", "抬頭顯示", "HUD", "HUD");
            screen["kind"] = "hud";
            screen["background"] = "";
            screen["music"] = "";
            screen["ambience"] = "";
            json elements = json::array();
            elements.push_back(uiElement("hud_label_score", "label",
                                         localized(spec, "Score", "得分", "得分", "スコア", "점수"),
                                         rect(24.0f, 14.0f, 120.0f, 24.0f), "none", "", 4, 12.0f));
            elements.push_back(uiElement("hud_value_score", "label", localized(spec, "0"),
                                         rect(96.0f, 14.0f, 180.0f, 24.0f),
                                         "none", "", 4, 12.0f));
            elements.push_back(uiElement("hud_label_lives", "label",
                                         localized(spec, "Lives", "残机", "殘機", "残機", "목숨"),
                                         rect(24.0f, 42.0f, 120.0f, 24.0f), "none", "", 4, 12.0f));
            elements.push_back(uiElement("hud_bar_lives", "bar", localized(spec, ""), rect(24.0f, 66.0f, 160.0f, 10.0f),
                                         "none", "", 4, 12.0f, nullptr, color(0.95f, 0.45f, 0.55f, 1.0f), 1.0f));
            elements.push_back(uiElement("hud_label_bombs", "label",
                                         localized(spec, "Bombs", "符卡", "符卡", "スペルカード", "폭탄"),
                                         rect(24.0f, 86.0f, 120.0f, 24.0f), "none", "", 4, 12.0f));
            elements.push_back(uiElement("hud_label_graze", "label",
                                         localized(spec, "Graze", "擦弹", "擦彈", "グレイズ", "그레이즈"),
                                         rect(24.0f, 114.0f, 120.0f, 24.0f), "none", "", 4, 12.0f));
            elements.push_back(uiElement("hud_bar_boss", "bar", localized(spec, ""), rect(240.0f, 20.0f, 480.0f, 12.0f),
                                         "none", "", 5, 12.0f, nullptr, color(0.85f, 0.3f, 0.65f, 1.0f), 1.0f));
            screen["elements"] = std::move(elements);
            screen["autoAdvanceTicks"] = 0;
            screen["nextScreen"] = "";
            screen["skipAction"] = "none";
            screen["fadeInTicks"] = 0.0f;
            screen["fadeOutTicks"] = 0.0f;
            screen["drawGameWorld"] = true;
            return screen;
        }

        json makeGameOverScreen(const ProjectSpec &spec)
        {
            json screen = json::object();
            screen["formatVersion"] = kFormatVersion;
            screen["id"] = "game_over";
            screen["title"] = localized(spec, "Game Over", "游戏结束", "遊戲結束", "ゲームオーバー",
                                        "게임 오버");
            screen["kind"] = "game_over";
            screen["background"] = "bg_night";
            screen["music"] = "bgm_battle";
            screen["ambience"] = "";
            json elements = json::array();
            elements.push_back(uiElement(
                "game_over_title", "label", localized(spec, "Game Over", "游戏结束", "遊戲結束",
                                                      "ゲームオーバー", "게임 오버"),
                rect(280.0f, 240.0f, 400.0f, 90.0f), "none", "", 2, 44.0f));
            elements.push_back(uiElement(
                "game_over_hint", "label",
                localized(spec, "Press Z / Enter to return to the title", "按 Z / 回车返回标题画面",
                          "按 Z / Enter 返回標題畫面", "Z / Enter キーでタイトルへ戻る",
                          "Z / Enter 키로 타이틀 화면으로 돌아가기"),
                rect(200.0f, 380.0f, 560.0f, 40.0f), "none", "", 2, 14.0f));
            elements.push_back(uiElement(
                "game_over_back", "button",
                localized(spec, "Return to Title", "返回标题", "返回標題", "タイトルへ戻る", "타이틀로 돌아가기"),
                rect(330.0f, 460.0f, 300.0f, 56.0f), "back", "title", 2, 18.0f));
            screen["elements"] = std::move(elements);
            screen["autoAdvanceTicks"] = 0;
            screen["nextScreen"] = "title";
            screen["skipAction"] = "confirm";
            screen["fadeInTicks"] = 20.0f;
            screen["fadeOutTicks"] = 20.0f;
            screen["drawGameWorld"] = false;
            return screen;
        }

        json makeEndingScreen(const ProjectSpec &spec)
        {
            json screen = json::object();
            screen["formatVersion"] = kFormatVersion;
            screen["id"] = "ending";
            screen["title"] = localized(spec, "Ending", "结局", "結局", "エンディング", "엔딩");
            screen["kind"] = "ending";
            screen["background"] = "bg_night";
            screen["music"] = "bgm_night";
            screen["ambience"] = "";
            json elements = json::array();
            elements.push_back(uiElement(
                "ending_title", "label", localized(spec, "The End", "终幕", "終幕", "終幕", "종막"),
                rect(280.0f, 180.0f, 400.0f, 90.0f), "none", "", 2, 44.0f));
            elements.push_back(uiElement(
                "ending_body", "label",
                localized(spec, "Thank you for playing!", "感谢游玩！", "感謝遊玩！", "プレイありがとうございました！",
                          "플레이해 주셔서 감사합니다!"),
                rect(180.0f, 300.0f, 600.0f, 80.0f), "none", "", 2, 18.0f));
            elements.push_back(uiElement(
                "ending_back", "button",
                localized(spec, "Return to Title", "返回标题", "返回標題", "タイトルへ戻る", "타이틀로 돌아가기"),
                rect(330.0f, 480.0f, 300.0f, 56.0f), "back", "title", 2, 18.0f));
            screen["elements"] = std::move(elements);
            screen["autoAdvanceTicks"] = 0;
            screen["nextScreen"] = "title";
            screen["skipAction"] = "confirm";
            screen["fadeInTicks"] = 30.0f;
            screen["fadeOutTicks"] = 30.0f;
            screen["drawGameWorld"] = false;
            return screen;
        }

        // ---------------------------------------------------------------------------
        // Empty template: boot screens
        // ---------------------------------------------------------------------------

        json makeEmptySplashScreen(const ProjectSpec &spec)
        {
            json screen = json::object();
            screen["formatVersion"] = kFormatVersion;
            screen["id"] = "splash";
            screen["title"] = localized(spec, "Splash", "启动画面", "啟動畫面", "スプラッシュ", "시작 화면");
            screen["kind"] = "splash";
            screen["background"] = "bg_default";
            screen["music"] = "";
            screen["ambience"] = "";
            json elements = json::array();
            elements.push_back(uiElement(
                "splash_title", "label", localizedName(spec), rect(180.0f, 220.0f, 600.0f, 90.0f),
                "none", "", 1, 42.0f));
            elements.push_back(uiElement(
                "splash_subtitle", "label",
                localized(spec, "An empty Vulkan STG project", "一个空的 Vulkan STG 项目",
                          "一個空的 Vulkan STG 專案", "空の Vulkan STG プロジェクト",
                          "빈 Vulkan STG 프로젝트"),
                rect(180.0f, 320.0f, 600.0f, 40.0f), "none", "", 2, 16.0f));
            elements.push_back(uiElement(
                "splash_hint", "label",
                localized(spec, "Press Z / Enter", "按 Z / 回车键开始", "按 Z / Enter 鍵開始",
                          "Z / Enter キーで開始", "Z / Enter 키로 시작"),
                rect(280.0f, 600.0f, 400.0f, 40.0f), "none", "", 3, 16.0f));
            screen["elements"] = std::move(elements);
            screen["autoAdvanceTicks"] = 0;
            screen["nextScreen"] = "title";
            screen["skipAction"] = "confirm";
            screen["fadeInTicks"] = 20.0f;
            screen["fadeOutTicks"] = 15.0f;
            screen["drawGameWorld"] = false;
            return screen;
        }

        json makeEmptyTitleScreen(const ProjectSpec &spec)
        {
            json screen = json::object();
            screen["formatVersion"] = kFormatVersion;
            screen["id"] = "title";
            screen["title"] = localizedName(spec);
            screen["kind"] = "title";
            screen["background"] = "bg_default";
            screen["music"] = "";
            screen["ambience"] = "";
            json elements = json::array();
            elements.push_back(uiElement(
                "title_game_name", "label", localizedName(spec), rect(120.0f, 150.0f, 720.0f, 110.0f),
                "none", "", 1, 52.0f));
            elements.push_back(uiElement(
                "title_subtitle", "label",
                localized(spec, "Empty project", "空项目", "空專案", "空のプロジェクト", "빈 프로젝트"),
                rect(120.0f, 280.0f, 720.0f, 50.0f), "none", "", 2, 20.0f));
            elements.push_back(uiElement(
                "title_hint", "label",
                localized(spec,
                          "Create stages, characters and screens in the Designer, then "
                          "set the entry points in the Game Config.",
                          "在编辑器中创建关卡、角色和界面，然后在游戏配置中设置入口。",
                          "在編輯器中建立關卡、角色和介面，然後在遊戲設定中設定入口。",
                          "エディターでステージ・キャラクター・画面を作成し、ゲーム設定で"
                          "エントリーポイントを指定してください。",
                          "에디터에서 스테이지, 캐릭터, 화면을 만든 뒤 게임 설정에서 진입점을 "
                          "지정하세요."),
                rect(120.0f, 560.0f, 720.0f, 60.0f), "none", "", 3, 13.0f));
            screen["elements"] = std::move(elements);
            screen["autoAdvanceTicks"] = 0;
            screen["nextScreen"] = "";
            screen["skipAction"] = "confirm";
            screen["fadeInTicks"] = 15.0f;
            screen["fadeOutTicks"] = 10.0f;
            screen["drawGameWorld"] = false;
            return screen;
        }

        // ---------------------------------------------------------------------------
        // Content/backgrounds/bg_night.json
        // ---------------------------------------------------------------------------

        json makeBackground(const ProjectSpec &spec)
        {
            json background = json::object();
            background["formatVersion"] = kFormatVersion;
            background["id"] = "bg_night";
            background["name"] = localized(spec, "Night Shrine", "夜色神社", "夜色神社", "夜の神社",
                                           "밤의 신사");
            background["topColor"] = color(0.02f, 0.01f, 0.06f, 1.0f);
            background["bottomColor"] = color(0.10f, 0.04f, 0.18f, 1.0f);
            background["starCount"] = 140;
            background["starSpeed"] = 18.0f;
            background["starColor"] = color(1.0f, 0.92f, 0.8f, 0.75f);
            json layers = json::array();
            json layer = json::object();
            layer["texture"] = "bg_stars";
            layer["scroll"] = vec2(0.0f, 0.3f);
            layer["repeat"] = true;
            layer["alpha"] = 0.8f;
            layer["tint"] = color(0.75f, 0.6f, 1.0f, 1.0f);
            layer["scale"] = 1.0f;
            layer["offset"] = vec2(0.0f, 0.0f);
            layers.push_back(std::move(layer));
            background["layers"] = std::move(layers);
            return background;
        }

        // Empty template: a calm gradient sky with a star field and no layers, so
        // creators can build their own backdrop from scratch.
        json makeEmptyBackground(const ProjectSpec &spec)
        {
            json background = json::object();
            background["formatVersion"] = kFormatVersion;
            background["id"] = "bg_default";
            background["name"] = localized(spec, "Default Background", "默认背景", "預設背景",
                                           "既定の背景", "기본 배경");
            background["topColor"] = color(0.04f, 0.03f, 0.10f, 1.0f);
            background["bottomColor"] = color(0.12f, 0.05f, 0.20f, 1.0f);
            background["starCount"] = 90;
            background["starSpeed"] = 12.0f;
            background["starColor"] = color(1.0f, 0.92f, 0.8f, 0.6f);
            background["layers"] = json::array();
            return background;
        }

        // ---------------------------------------------------------------------------
        // Content/characters/*.json
        // ---------------------------------------------------------------------------

        json makePortrait(const ProjectSpec &spec, const char *id, const char *labelEnglish,
                          const char *labelChinese, const char *labelJapanese, const char *texture)
        {
            json portrait = json::object();
            portrait["id"] = id;
            portrait["label"] = localized(spec, labelEnglish, labelChinese, nullptr, labelJapanese, nullptr);
            portrait["texture"] = texture;
            portrait["frames"] = json::array();
            portrait["loop"] = false;
            portrait["scale"] = 1.0f;
            portrait["offset"] = vec2(0.0f, 0.0f);
            portrait["anchorX"] = 0.5f;
            portrait["anchorY"] = 1.0f;
            return portrait;
        }

        json makePlayerCharacter(const ProjectSpec &spec)
        {
            json character = json::object();
            character["formatVersion"] = kFormatVersion;
            character["id"] = "player";
            character["name"] = localized(spec, "Reimu", "灵梦", "靈夢", "霊夢", "레이무");
            character["role"] = "player";
            character["sprite"] = "player_ship";
            character["focusSprite"] = "player_ship_focus";
            character["speed"] = 4.4f;
            character["focusSpeed"] = 2.2f;
            character["hitbox"] = 3.0f;
            character["lives"] = 3;
            character["bombs"] = 3;
            character["defaultFont"] = "main_font";
            character["nameColor"] = color(1.0f, 1.0f, 1.0f, 1.0f);
            json portraits = json::array();
            portraits.push_back(makePortrait(spec, "normal", "Normal", "平静", "通常", "portrait_player"));
            portraits.push_back(
                makePortrait(spec, "determined", "Determined", "坚定", "決意", "portrait_player"));
            character["portraits"] = std::move(portraits);
            return character;
        }

        json makeBossCharacter(const ProjectSpec &spec)
        {
            json character = json::object();
            character["formatVersion"] = kFormatVersion;
            character["id"] = "boss";
            character["name"] = localized(spec, "The Night Empress", "夜之女皇", "夜之女皇", "夜の女帝",
                                          "밤의 여제");
            character["role"] = "boss";
            character["sprite"] = "boss_night";
            character["focusSprite"] = "boss_night";
            character["speed"] = 0.0f;
            character["focusSpeed"] = 0.0f;
            character["hitbox"] = 3.0f;
            character["lives"] = 1;
            character["bombs"] = 0;
            character["defaultFont"] = "main_font";
            character["nameColor"] = color(0.9f, 0.6f, 1.0f, 1.0f);
            json portraits = json::array();
            portraits.push_back(makePortrait(spec, "normal", "Calm", "平静", "平静", "portrait_boss"));
            portraits.push_back(makePortrait(spec, "angry", "Angry", "愤怒", "激怒", "portrait_boss"));
            character["portraits"] = std::move(portraits);
            return character;
        }

        // ---------------------------------------------------------------------------
        // Content/dialogue/*.json
        // ---------------------------------------------------------------------------

        json dialogueLine(const char *speaker, const char *portrait, const char *side, json text,
                          int duration, const char *expression)
        {
            json line = json::object();
            line["speaker"] = speaker;
            line["portrait"] = portrait;
            line["side"] = side;
            line["text"] = std::move(text);
            line["duration"] = duration;
            line["fontId"] = "main_font";
            line["voiceId"] = "";
            line["expression"] = expression;
            return line;
        }

        json makeIntroDialogue(const ProjectSpec &spec)
        {
            json dialogue = json::object();
            dialogue["formatVersion"] = kFormatVersion;
            dialogue["id"] = "intro";
            dialogue["name"] = localized(spec, "Stage Intro", "关卡开场", "關卡開場", "ステージ導入",
                                         "스테이지 도입");
            json lines = json::array();
            lines.push_back(dialogueLine(
                "Reimu", "portrait_player", "left",
                localized(spec, "The shrine is quiet tonight. Too quiet...",
                          "今晚的神社很安静。安静得有些异常……", nullptr, "今夜の神社は静かだ。静かすぎる……", nullptr),
                0, "determined"));
            lines.push_back(dialogueLine(
                "The Night Empress", "portrait_boss", "right",
                localized(spec, "Come, shrine maiden. Let us settle this under the crimson moon.",
                          "来吧，巫女。就在这绯红之月下做个了断。", nullptr,
                          "来なさい、巫女。緋色の月の下で決着をつけましょう。", nullptr),
                0, "normal"));
            dialogue["lines"] = std::move(lines);
            return dialogue;
        }

        json makeBossIntroDialogue(const ProjectSpec &spec)
        {
            json dialogue = json::object();
            dialogue["formatVersion"] = kFormatVersion;
            dialogue["id"] = "boss_intro";
            dialogue["name"] = localized(spec, "Boss Intro", "Boss 登场", "Boss 登場", "ボス登場",
                                         "보스 등장");
            json lines = json::array();
            lines.push_back(dialogueLine(
                "The Night Empress", "portrait_boss", "right",
                localized(spec, "You have come far, little shrine maiden. Now witness the nightfall!",
                          "你走得够远了，小巫女。现在，见证夜幕降临吧！", nullptr,
                          "よくぞ参りました、小さな巫女よ。さあ、夜の訪れを目に焼き付けなさい！", nullptr),
                0, "angry"));
            lines.push_back(dialogueLine(
                "Reimu", "portrait_player", "left",
                localized(spec, "I'll be back at the shrine before sunrise.", "我会在日出前回到神社。",
                          nullptr, "日の出までに神社へ戻るわ。", nullptr),
                0, "determined"));
            dialogue["lines"] = std::move(lines);
            return dialogue;
        }

        // ---------------------------------------------------------------------------
        // Content/bullets/*.json
        // ---------------------------------------------------------------------------

        json makeBulletShape(const ProjectSpec &spec, const std::string &id, const char *nameEnglish,
                             const char *nameChinese, const char *nameJapanese, const char *kind,
                             json tint, float radius)
        {
            json shape = json::object();
            shape["formatVersion"] = kFormatVersion;
            shape["id"] = id;
            shape["name"] = localized(spec, nameEnglish, nameChinese, nullptr, nameJapanese, nullptr);
            shape["kind"] = kind;
            shape["texture"] = "";
            shape["color"] = std::move(tint);
            shape["radius"] = radius;
            shape["outline"] = 1.5f;
            shape["additive"] = true;
            shape["sides"] = 6;
            shape["innerRadius"] = 0.0f;
            shape["points"] = json::array();
            shape["generatorExpression"] = "";
            return shape;
        }

        json makeBulletMotion(const ProjectSpec &spec)
        {
            json motion = json::object();
            motion["formatVersion"] = kFormatVersion;
            motion["id"] = "drift_a";
            motion["name"] = localized(spec, "Drift", "漂移", "漂移", "ドリフト", "드리프트");
            motion["kind"] = "sinusoidal";
            motion["speedExpression"] = "2.6";
            motion["angleExpression"] = "90 + 25 * sin(t * 0.05)";
            motion["accelExpression"] = "";
            motion["xExpression"] = "";
            motion["yExpression"] = "";
            motion["sizeExpression"] = "";
            motion["latexSource"] = "v(t) = 2.6,  \\theta(t) = 90 + 25\\sin(0.05t)";
            motion["variables"] = stringArray({"t", "speed", "angle", "x", "y", "playerX", "playerY"});
            return motion;
        }

        json makeBulletLaser(const ProjectSpec &spec)
        {
            json laser = json::object();
            laser["formatVersion"] = kFormatVersion;
            laser["id"] = "boss_laser";
            laser["name"] = localized(spec, "Crimson Laser", "绯红激光", "緋紅雷射", "緋色のレーザー",
                                      "진홍 레이저");
            laser["kind"] = "rotating";
            laser["width"] = 16.0f;
            laser["length"] = 520.0f;
            laser["warmupTicks"] = 30;
            laser["activeTicks"] = 120;
            laser["cooldownTicks"] = 60;
            laser["rotateSpeed"] = 0.8f;
            laser["lengthSpeed"] = 4.0f;
            laser["hitboxEnabled"] = true;
            laser["grazeEnabled"] = true;
            laser["texture"] = "";
            laser["color"] = color(1.0f, 0.3f, 0.6f, 0.9f);
            laser["warmupAlpha"] = 0.25f;
            laser["motionId"] = "drift_a";
            return laser;
        }

        json makeAdvancedBullet(const ProjectSpec &spec)
        {
            json advanced = json::object();
            advanced["formatVersion"] = kFormatVersion;
            advanced["id"] = "bullet_burst";
            advanced["name"] = localized(spec, "Burst Bullet", "爆裂弹", "爆裂彈", "バースト弾",
                                         "버스트 탄");
            advanced["shapeId"] = "bullet_orb";
            advanced["motionId"] = "drift_a";
            advanced["aim"] = "player";
            advanced["aimSpread"] = 12.0f;
            advanced["aimLeadTicks"] = 6;
            advanced["count"] = 5;
            advanced["spread"] = 24.0f;
            advanced["speed"] = 2.4f;
            advanced["accel"] = 0.01f;
            advanced["maxSpeed"] = 4.0f;
            advanced["angularVelocity"] = 0.5f;
            advanced["lifetime"] = 300;
            advanced["hitbox"] = 2.6f;
            advanced["grazeRadius"] = 10.0f;
            advanced["splitShapeId"] = "bullet_orb";
            advanced["splitAtTick"] = 90;
            advanced["splitCount"] = 4;
            advanced["splitSpeed"] = 2.0f;
            advanced["splitSpread"] = 360.0f;
            return advanced;
        }

        // ---------------------------------------------------------------------------
        // Content/danmaku/*.json
        // ---------------------------------------------------------------------------

        json bulletSpec(json tint)
        {
            json bullet = json::object();
            bullet["sprite"] = "bullet_orb";
            bullet["color"] = std::move(tint);
            bullet["size"] = 12.0f;
            bullet["hitbox"] = 2.6f;
            bullet["grazeRadius"] = 10.0f;
            bullet["lifetime"] = 420;
            bullet["shapeId"] = "bullet_orb";
            return bullet;
        }

        json emitterBase(const std::string &id, const char *type, int count, int interval, int duration,
                         float angle, float spread, float speed)
        {
            json emitter = json::object();
            emitter["id"] = id;
            emitter["type"] = type;
            emitter["startTick"] = 0;
            emitter["duration"] = duration;
            emitter["interval"] = interval;
            emitter["count"] = count;
            emitter["angle"] = angle;
            emitter["spread"] = spread;
            emitter["speed"] = speed;
            emitter["speedJitter"] = 0.35f;
            emitter["angleJitter"] = 4.0f;
            emitter["accel"] = 0.0f;
            emitter["maxSpeed"] = 0.0f;
            emitter["angularVelocity"] = 0.0f;
            emitter["aim"] = "none";
            emitter["spinPerWave"] = 6.0f;
            emitter["aimSpread"] = 0.0f;
            emitter["aimLeadTicks"] = 0;
            emitter["origin"] = vec2(0.0f, 0.0f);
            emitter["shapeId"] = "bullet_orb";
            emitter["motionId"] = "drift_a";
            emitter["laserId"] = "";
            emitter["advancedId"] = "";
            return emitter;
        }

        json makePatternIntro(const ProjectSpec &spec)
        {
            json pattern = json::object();
            pattern["formatVersion"] = kFormatVersion;
            pattern["id"] = "pattern_intro";
            pattern["name"] = localized(spec, "Opening Fan", "开场扇弹", "開場扇彈", "開幕扇", "오프닝 팬");
            pattern["loop"] = false;
            json emitters = json::array();

            json fan = emitterBase("emitter_fan", "fan", 9, 8, 180, 90.0f, 80.0f, 2.8f);
            fan["aim"] = "none";
            fan["origin"] = vec2(480.0f, 130.0f);
            fan["bullet"] = bulletSpec(color(1.0f, 0.4f, 0.55f, 1.0f));
            emitters.push_back(std::move(fan));

            json aimed = emitterBase("emitter_aimed", "aimed", 3, 20, 120, 90.0f, 12.0f, 3.2f);
            aimed["aim"] = "player";
            aimed["aimSpread"] = 10.0f;
            aimed["aimLeadTicks"] = 8;
            aimed["origin"] = vec2(480.0f, 130.0f);
            aimed["bullet"] = bulletSpec(color(0.6f, 0.8f, 1.0f, 1.0f));
            emitters.push_back(std::move(aimed));

            pattern["emitters"] = std::move(emitters);
            return pattern;
        }

        json makePatternBoss(const ProjectSpec &spec)
        {
            json pattern = json::object();
            pattern["formatVersion"] = kFormatVersion;
            pattern["id"] = "pattern_boss";
            pattern["name"] = localized(spec, "Nightfall Barrage", "夜幕弹幕", "夜幕彈幕", "夜の弾幕",
                                        "밤의 탄막");
            pattern["loop"] = true;
            json emitters = json::array();

            json ring = emitterBase("emitter_ring", "ring", 24, 90, 270, 0.0f, 360.0f, 2.2f);
            ring["origin"] = vec2(480.0f, 180.0f);
            ring["angularVelocity"] = 1.2f;
            ring["bullet"] = bulletSpec(color(1.0f, 0.35f, 0.65f, 1.0f));
            emitters.push_back(std::move(ring));

            json laser = emitterBase("emitter_laser", "laser", 4, 120, 240, 0.0f, 90.0f, 0.0f);
            laser["laserId"] = "boss_laser";
            laser["origin"] = vec2(480.0f, 180.0f);
            laser["bullet"] = bulletSpec(color(1.0f, 0.3f, 0.6f, 1.0f));
            emitters.push_back(std::move(laser));

            json advanced = emitterBase("emitter_advanced", "spiral", 8, 24, 240, 0.0f, 360.0f, 2.4f);
            advanced["aim"] = "player_lead";
            advanced["advancedId"] = "bullet_burst";
            advanced["origin"] = vec2(480.0f, 180.0f);
            advanced["bullet"] = bulletSpec(color(0.55f, 0.85f, 1.0f, 1.0f));
            emitters.push_back(std::move(advanced));

            pattern["emitters"] = std::move(emitters);
            return pattern;
        }

        // ---------------------------------------------------------------------------
        // Content/spellcards/boss_spell.json
        // ---------------------------------------------------------------------------

        json makeSpellCard(const ProjectSpec &spec)
        {
            json spell = json::object();
            spell["formatVersion"] = kFormatVersion;
            spell["id"] = "boss_spell";
            spell["name"] = localized(spec, "Spell Card: Crimson Moon", "符卡：绯红之月", "符卡：緋紅之月",
                                      "スペルカード：緋色の月", "스펠 카드: 진홍의 달");
            spell["owner"] = localized(spec, "The Night Empress", "夜之女皇", "夜之女皇", "夜の女帝",
                                       "밤의 여제");
            spell["characterId"] = "boss";
            spell["patternId"] = "pattern_boss";
            spell["durationTicks"] = 1200;
            spell["hp"] = 800;
            spell["bonus"] = 2000000;
            spell["timeOut"] = false;
            spell["backgroundTexture"] = "";
            spell["backgroundTint"] = color(0.4f, 0.2f, 0.7f, 0.55f);
            spell["portraitExpression"] = "angry";
            spell["effectKind"] = "flash";
            spell["flashStrength"] = 0.8f;
            spell["flashTicks"] = 30;
            spell["shakeStrength"] = 6.0f;
            spell["shakeTicks"] = 40;
            spell["tint"] = color(1.0f, 1.0f, 1.0f, 1.0f);
            spell["tintAlpha"] = 0.0f;
            spell["slowdownTicks"] = 0;
            spell["overlayTexture"] = "";
            spell["startSfx"] = "sfx_shot";
            spell["declareVoice"] = "";
            spell["bgmStyle"] = "spell";
            return spell;
        }

        // ---------------------------------------------------------------------------
        // Content/stages/stage_01.json
        // ---------------------------------------------------------------------------

        json makeStage(const ProjectSpec &spec)
        {
            json stage = json::object();
            stage["formatVersion"] = kFormatVersion;
            stage["id"] = "stage_01";
            stage["name"] = localized(spec, "Stage 1: Nightfall", "第一关：夜幕降临", "第一關：夜幕降臨",
                                      "ステージ1：夜の訪れ", "스테이지 1: 밤의 도래");
            stage["background"] = "bg_night";
            stage["music"] = "bgm_night";
            stage["bossMusic"] = "bgm_boss";
            stage["bgmStyle"] = "calm";
            stage["length"] = 3600;
            stage["playerSpawn"] = vec2(480.0f, 640.0f);
            stage["storyScene"] = "";
            stage["endingId"] = "ending_clear";

            json events = json::array();

            json introEvent = json::object();
            introEvent["tick"] = 60;
            introEvent["type"] = "dialogue";
            introEvent["dialogue"] = "intro";
            events.push_back(std::move(introEvent));

            const auto waveEvent = [](int tick, const char *pattern, int count, int spawnInterval, int hp,
                                      const char *path, float startX, float startY, const char *dropItem)
            {
                json wave = json::object();
                wave["sprite"] = "enemy_fairy";
                wave["pattern"] = pattern;
                wave["count"] = count;
                wave["spawnInterval"] = spawnInterval;
                wave["hp"] = hp;
                wave["path"] = path;
                wave["start"] = vec2(startX, startY);
                wave["end"] = vec2(960.0f - startX, startY);
                wave["speed"] = 1.2f;
                wave["dropItem"] = dropItem;
                wave["music"] = "";
                wave["sfx"] = "";
                json event = json::object();
                event["tick"] = tick;
                event["type"] = "wave";
                event["wave"] = std::move(wave);
                return event;
            };

            events.push_back(waveEvent(180, "pattern_intro", 5, 30, 20, "left_to_right", 80.0f, 160.0f, "point"));
            events.push_back(waveEvent(600, "pattern_intro", 6, 24, 24, "right_to_left", 880.0f, 200.0f, "point"));
            events.push_back(waveEvent(1000, "pattern_intro", 4, 40, 30, "sine_left", 880.0f, 260.0f, "power"));

            json musicEvent = json::object();
            musicEvent["tick"] = 1500;
            musicEvent["type"] = "music";
            musicEvent["music"] = "bgm_battle";
            events.push_back(std::move(musicEvent));

            json boss = json::object();
            boss["characterId"] = "boss";
            boss["sprite"] = "boss_night";
            boss["name"] = localized(spec, "The Night Empress", "夜之女皇", "夜之女皇", "夜の女帝",
                                     "밤의 여제");
            boss["hp"] = 2400;
            boss["dialogue"] = "boss_intro";
            boss["enter"] = vec2(480.0f, 160.0f);
            boss["music"] = "bgm_boss";
            boss["bgmStyle"] = "boss";
            json phases = json::array();
            const auto bossPhase = [&spec](int hp, int duration, const char *pattern, const char *spellCard,
                                           const char *labelEnglish, const char *labelChinese,
                                           const char *labelJapanese)
            {
                json phase = json::object();
                phase["hp"] = hp;
                phase["duration"] = duration;
                phase["pattern"] = pattern;
                phase["spellCard"] = spellCard;
                phase["label"] = localized(spec, labelEnglish, labelChinese, nullptr, labelJapanese, nullptr);
                return phase;
            };
            phases.push_back(bossPhase(800, 1200, "pattern_boss", "boss_spell",
                                       "Spell Card: Crimson Moon", "符卡：绯红之月", "スペルカード：緋色の月"));
            phases.push_back(bossPhase(900, 1500, "pattern_boss", "boss_spell",
                                       "Spell Card: Nightfall", "符卡：夜幕降临", "スペルカード：夜の訪れ"));
            phases.push_back(bossPhase(700, 1200, "pattern_boss", "boss_spell",
                                       "Spell Card: Final Dawn", "符卡：终末黎明", "スペルカード：最後の夜明け"));
            boss["phases"] = std::move(phases);

            json bossEvent = json::object();
            bossEvent["tick"] = 1800;
            bossEvent["type"] = "boss";
            bossEvent["boss"] = std::move(boss);
            events.push_back(std::move(bossEvent));

            json clearEvent = json::object();
            clearEvent["tick"] = 3400;
            clearEvent["type"] = "clear";
            events.push_back(std::move(clearEvent));

            stage["events"] = std::move(events);
            return stage;
        }

        // ---------------------------------------------------------------------------
        // Content/stories/main_story.json
        // ---------------------------------------------------------------------------

        json storyNode(const char *kind, const ProjectSpec &spec, const char *speakerId, const char *side,
                       json text, const char *expression = "normal", int autoAdvanceTicks = 0)
        {
            json node = json::object();
            node["kind"] = kind;
            node["speakerId"] = speakerId;
            node["expression"] = expression;
            node["side"] = side;
            node["text"] = std::move(text);
            node["fontId"] = "main_font";
            node["autoAdvanceTicks"] = autoAdvanceTicks;
            node["voiceId"] = "";
            node["backgroundId"] = "";
            node["musicId"] = "";
            node["effectId"] = "";
            node["choices"] = json::array();
            node["targetScene"] = "";
            node["setFlag"] = "";
            node["requireFlag"] = "";
            node["endingId"] = "";
            node["waitTicks"] = 30;
            (void) spec;
            return node;
        }

        json makeStory(const ProjectSpec &spec)
        {
            json story = json::object();
            story["formatVersion"] = kFormatVersion;
            story["id"] = "main_story";
            story["title"] = localized(spec, "Main Story", "主线故事", "主線故事", "メインストーリー",
                                       "메인 스토리");
            story["startScene"] = "prologue";

            json scenes = json::array();

            json prologue = json::object();
            prologue["id"] = "prologue";
            prologue["name"] = localized(spec, "Prologue", "序章", "序章", "プロローグ", "프롤로그");
            prologue["backgroundId"] = "bg_night";
            prologue["musicId"] = "bgm_night";
            json prologueNodes = json::array();
            prologueNodes.push_back(storyNode(
                "line", spec, "", "center",
                localized(spec, "The shrine is quiet tonight. Too quiet...",
                          "今晚的神社很安静。安静得有些异常……", nullptr, "今夜の神社は静かだ。静かすぎる……",
                          nullptr)));
            prologueNodes.push_back(storyNode(
                "line", spec, "player", "left",
                localized(spec, "Something is gathering over the old well.",
                          "古井之上，有什么东西正在聚集。", nullptr, "古い井戸の上に、何かが集まっている。",
                          nullptr),
                "determined"));
            prologueNodes.push_back(storyNode(
                "line", spec, "boss", "right",
                localized(spec, "Come, shrine maiden. Let us settle this under the crimson moon.",
                          "来吧，巫女。就在这绯红之月下做个了断。", nullptr,
                          "来なさい、巫女。緋色の月の下で決着をつけましょう。", nullptr),
                "angry"));
            json jump = storyNode("jump", spec, "", "center", localized(spec, ""), "normal");
            jump["targetScene"] = "departure";
            prologueNodes.push_back(std::move(jump));
            prologue["nodes"] = std::move(prologueNodes);
            scenes.push_back(std::move(prologue));

            json departure = json::object();
            departure["id"] = "departure";
            departure["name"] = localized(spec, "Departure", "出发", "出發", "出発", "출발");
            departure["backgroundId"] = "bg_night";
            departure["musicId"] = "bgm_battle";
            json departureNodes = json::array();
            departureNodes.push_back(storyNode(
                "line", spec, "player", "left",
                localized(spec, "Here I go. The night ends now!", "出发吧。就在今夜做个了结！", nullptr,
                          "行くわよ。今夜で終わりにする！", nullptr),
                "determined"));
            departureNodes.push_back(storyNode("end", spec, "", "center", localized(spec, "")));
            departure["nodes"] = std::move(departureNodes);
            scenes.push_back(std::move(departure));

            json epilogue = json::object();
            epilogue["id"] = "epilogue";
            epilogue["name"] = localized(spec, "Epilogue", "终章", "終章", "エピローグ", "에필로그");
            epilogue["backgroundId"] = "bg_night";
            epilogue["musicId"] = "bgm_night";
            json epilogueNodes = json::array();
            epilogueNodes.push_back(storyNode(
                "line", spec, "", "center",
                localized(spec, "The crimson moon fades. Dawn breaks over the shrine.",
                          "绯红之月褪去，黎明照亮了神社。", nullptr, "緋色の月が消え、夜明けが神社を照らす。",
                          nullptr)));
            epilogueNodes.push_back(storyNode(
                "line", spec, "player", "left",
                localized(spec, "Next time, I'll finish this before dawn.", "下次，我会在天亮之前解决。",
                          nullptr, "次は夜明け前に終わらせるわ。", nullptr),
                "determined"));
            json endingNode = storyNode("ending", spec, "", "center", localized(spec, ""), "normal");
            endingNode["endingId"] = "ending_clear";
            epilogueNodes.push_back(std::move(endingNode));
            epilogue["nodes"] = std::move(epilogueNodes);
            scenes.push_back(std::move(epilogue));

            story["scenes"] = std::move(scenes);

            json endings = json::array();
            json ending = json::object();
            ending["id"] = "ending_clear";
            ending["title"] = localized(spec, "Dawn After the Night", "夜明之后", "夜明之後", "夜明けの後",
                                        "밤이 지난 새벽");
            ending["description"] = localized(
                spec, "The night ends and the shrine returns to peace. Thank you for playing!",
                "长夜结束，神社恢复了平静。感谢游玩！", "長夜結束，神社恢復了平靜。感謝遊玩！",
                "夜が終わり、神社に平和が戻った。プレイありがとうございました！",
                "밤이 끝나고 신사에 평화가 돌아왔습니다. 플레이해 주셔서 감사합니다!");
            ending["condition"] = "";
            ending["sceneId"] = "epilogue";
            ending["screenId"] = "ending";
            ending["musicId"] = "bgm_night";
            ending["backgroundId"] = "bg_night";
            ending["imageTexture"] = "";
            ending["trueEnding"] = true;
            ending["sortOrder"] = 0;
            endings.push_back(std::move(ending));
            story["endings"] = std::move(endings);
            return story;
        }

        // ---------------------------------------------------------------------------
        // Content/fonts/main_font.json
        // ---------------------------------------------------------------------------

        json makeFont(const ProjectSpec &spec)
        {
            json font = json::object();
            font["formatVersion"] = kFormatVersion;
            font["id"] = "main_font";
            font["name"] = localized(spec, "Main Font", "主字体", "主字體", "メインフォント", "메인 폰트");
            font["family"] = "Sans";
            font["file"] = "";
            font["pixelSize"] = 24.0f;
            font["weight"] = 400;
            font["italic"] = false;
            font["pixelArt"] = false;
            font["lineHeight"] = 1.25f;
            font["letterSpacing"] = 0.0f;
            font["locales"] = spec.locales;
            font["usages"] = stringArray({"ui", "hud", "story", "ending", "splash"});
            font["fallbackId"] = "";
            return font;
        }

        // ---------------------------------------------------------------------------
        // Content/audio/*.json
        // ---------------------------------------------------------------------------

        json makeAudio(const ProjectSpec &spec, const std::string &id, const char *titleEnglish,
                       const char *titleChinese, const char *titleJapanese, const char *path,
                       const char *category, float volume, bool loop, json styleTags)
        {
            json audio = json::object();
            audio["formatVersion"] = kFormatVersion;
            audio["id"] = id;
            audio["title"] = localized(spec, titleEnglish, titleChinese, nullptr, titleJapanese, nullptr);
            audio["path"] = path;
            audio["category"] = category;
            audio["volume"] = volume;
            audio["loop"] = loop;
            audio["fadeInTicks"] = loop ? 30.0f : 0.0f;
            audio["fadeOutTicks"] = loop ? 30.0f : 0.0f;
            audio["styleTags"] = std::move(styleTags);
            audio["loopStartTick"] = 0;
            audio["durationTicks"] = 0;
            return audio;
        }
    } // namespace

    void buildContentDocuments(const ProjectSpec &spec, const std::string &projectId,
                               const std::string &gameId, const std::string &enginePathForManifest,
                               std::vector<GeneratedFile> &out)
    {
        addJson(out, "project.vstg.json", makeProjectManifest(spec, projectId, enginePathForManifest));

        ProjectTemplate templateKind = ProjectTemplate::Starter;
        (void) parseProjectTemplate(spec.templateName, templateKind);
        if (templateKind == ProjectTemplate::Empty)
        {
            // A blank, valid content tree: the boot documents a project needs to
            // open in the Designer and start to its title screen.  No example
            // stage, character, story, danmaku, screen or audio documents.
            addJson(out, "Content/game.json", makeEmptyGameManifest(spec, gameId));
            addJson(out, "Content/config/default.json", makeGameConfig(spec, true));
            addJson(out, "Content/backgrounds/bg_default.json", makeEmptyBackground(spec));
            addJson(out, "Content/screens/splash.json", makeEmptySplashScreen(spec));
            addJson(out, "Content/screens/title.json", makeEmptyTitleScreen(spec));
            addJson(out, "Content/fonts/main_font.json", makeFont(spec));
            return;
        }

        addJson(out, "Content/game.json", makeGameManifest(spec, gameId));
        addJson(out, "Content/config/default.json", makeGameConfig(spec));

        addJson(out, "Content/backgrounds/bg_night.json", makeBackground(spec));
        addJson(out, "Content/characters/player.json", makePlayerCharacter(spec));
        addJson(out, "Content/characters/boss.json", makeBossCharacter(spec));
        addJson(out, "Content/dialogue/intro.json", makeIntroDialogue(spec));
        addJson(out, "Content/dialogue/boss_intro.json", makeBossIntroDialogue(spec));

        addJson(out, "Content/bullets/shapes/bullet_orb.json",
                makeBulletShape(spec, "bullet_orb", "Night Orb", "夜幕弹", "夜の球", "circle",
                                color(1.0f, 0.4f, 0.6f, 1.0f), 7.0f));
        addJson(out, "Content/bullets/motions/drift_a.json", makeBulletMotion(spec));
        addJson(out, "Content/bullets/lasers/boss_laser.json", makeBulletLaser(spec));
        addJson(out, "Content/bullets/advanced/bullet_burst.json", makeAdvancedBullet(spec));

        addJson(out, "Content/danmaku/pattern_intro.json", makePatternIntro(spec));
        addJson(out, "Content/danmaku/pattern_boss.json", makePatternBoss(spec));
        addJson(out, "Content/spellcards/boss_spell.json", makeSpellCard(spec));

        addJson(out, "Content/screens/splash.json", makeSplashScreen(spec));
        addJson(out, "Content/screens/title.json", makeTitleScreen(spec));
        addJson(out, "Content/screens/main_menu.json", makeMainMenuScreen(spec));
        addJson(out, "Content/screens/hud.json", makeHudScreen(spec));
        addJson(out, "Content/screens/game_over.json", makeGameOverScreen(spec));
        addJson(out, "Content/screens/ending.json", makeEndingScreen(spec));

        addJson(out, "Content/stages/stage_01.json", makeStage(spec));
        addJson(out, "Content/stories/main_story.json", makeStory(spec));
        addJson(out, "Content/fonts/main_font.json", makeFont(spec));

        json calmTags = stringArray({"calm"});
        json battleTags = stringArray({"battle"});
        json bossTags = stringArray({"boss", "spell"});
        addJson(out, "Content/audio/bgm_night.json",
                makeAudio(spec, "bgm_night", "Night Shrine", "夜色神社", "夜の神社",
                          "audio/bgm/night_theme.wav", "music", 0.8f, true, std::move(calmTags)));
        addJson(out, "Content/audio/bgm_battle.json",
                makeAudio(spec, "bgm_battle", "Battle at the Shrine", "神社之战", "神社の戦い",
                          "audio/bgm/battle_theme.wav", "music", 0.8f, true, std::move(battleTags)));
        addJson(out, "Content/audio/bgm_boss.json",
                makeAudio(spec, "bgm_boss", "Crimson Moon", "绯红之月", "緋色の月",
                          "audio/bgm/boss_theme.wav", "music", 0.85f, true, std::move(bossTags)));
        addJson(out, "Content/audio/sfx_shot.json",
                makeAudio(spec, "sfx_shot", "Shot", "射击", "ショット", "audio/sfx/shot.wav", "sfx",
                          0.6f, false, json::array()));
    }
} // namespace vstg::toolchains::detail
