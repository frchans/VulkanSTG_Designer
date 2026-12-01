#pragma once

// =============================================================================
// ContentDatabase
//
// Loads a project content root, keeps every authored document in memory, and
// serializes it back. JSON is an implementation detail: no public header
// exposes nlohmann/json.
//
// Directory layout under the content root (all optional except game.json):
//   game.json                 GameManifest
//   characters/<id>.json      Character
//   danmaku/<id>.json         DanmakuPattern
//   stages/<id>.json          Stage
//   dialogue/<id>.json        Dialogue
//   backgrounds/<id>.json     Background
//   audio/<id>.json           AudioAsset
//   screens/<id>.json         ScreenSpec
//   stories/<id>.json         Story
//   fonts/<id>.json           FontSpec
//   bullets/shapes/<id>.json  BulletShape
//   bullets/motions/<id>.json BulletMotion
//   bullets/lasers/<id>.json  LaserSpec
//   bullets/advanced/<id>.json AdvancedBulletSpec
//   spellcards/<id>.json      SpellCard
//   config/<id>.json          GameConfig
//   textures/  audio/bgm/  audio/sfx/  fonts/  (binary assets, content-relative)
// =============================================================================

#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "vstg/data/Types.hpp"

namespace vstg::data
{
    // Every document type the content system understands.
    enum class DocumentType
    {
        Manifest,
        Project,
        Character,
        Pattern,
        Stage,
        Dialogue,
        Background,
        Audio,
        Screen,
        Story,
        Font,
        BulletShape,
        BulletMotion,
        Laser,
        AdvancedBullet,
        SpellCard,
        GameConfig,
    };

    struct DocumentInfo
    {
        DocumentType type{DocumentType::Manifest};
        std::string id{};
        std::filesystem::path path{};
        std::string displayName{};
    };

    // Directory name (relative to the content root) that stores a document type.
    // Returns an empty string for Manifest/Project.
    std::string_view documentDirectory(DocumentType type) noexcept;

    std::string_view documentTypeName(DocumentType type) noexcept;

    bool parseDocumentType(std::string_view name, DocumentType &out) noexcept;

    class ContentDatabase
    {
    public:
        ContentDatabase() = default;

        ~ContentDatabase() = default;

        ContentDatabase(const ContentDatabase &) = delete;

        ContentDatabase &operator=(const ContentDatabase &) = delete;

        ContentDatabase(ContentDatabase &&) noexcept;

        ContentDatabase &operator=(ContentDatabase &&) noexcept;

        // Loads game.json and every JSON document under the standard directories.
        // Malformed documents are reported through `error` while loading continues,
        // so the Designer can show and repair broken content. Returns false when any
        // error was reported.
        bool load(const std::filesystem::path &contentRoot, std::string *error = nullptr);

        bool reload(std::string *error = nullptr);

        [[nodiscard]] bool loaded() const noexcept { return loaded_; }
        [[nodiscard]] const std::filesystem::path &root() const noexcept { return root_; }
        [[nodiscard]] const GameManifest &manifest() const noexcept { return manifest_; }
        [[nodiscard]] GameManifest &manifest() noexcept { return manifest_; }

        // ---- typed lookup ------------------------------------------------------
        [[nodiscard]] const Character *findCharacter(std::string_view id) const;

        [[nodiscard]] const DanmakuPattern *findPattern(std::string_view id) const;

        [[nodiscard]] const Stage *findStage(std::string_view id) const;

        [[nodiscard]] const Dialogue *findDialogue(std::string_view id) const;

        [[nodiscard]] const Background *findBackground(std::string_view id) const;

        [[nodiscard]] const AudioAsset *findAudio(std::string_view id) const;

        [[nodiscard]] const ScreenSpec *findScreen(std::string_view id) const;

        [[nodiscard]] const Story *findStory(std::string_view id) const;

        [[nodiscard]] const FontSpec *findFont(std::string_view id) const;

        [[nodiscard]] const BulletShape *findShape(std::string_view id) const;

        [[nodiscard]] const BulletMotion *findMotion(std::string_view id) const;

        [[nodiscard]] const LaserSpec *findLaser(std::string_view id) const;

        [[nodiscard]] const AdvancedBulletSpec *findAdvanced(std::string_view id) const;

        [[nodiscard]] const SpellCard *findSpellCard(std::string_view id) const;

        [[nodiscard]] const GameConfig *findGameConfig(std::string_view id) const;

        Character *findCharacter(std::string_view id);

        DanmakuPattern *findPattern(std::string_view id);

        Stage *findStage(std::string_view id);

        Dialogue *findDialogue(std::string_view id);

        Background *findBackground(std::string_view id);

        AudioAsset *findAudio(std::string_view id);

        ScreenSpec *findScreen(std::string_view id);

        Story *findStory(std::string_view id);

        FontSpec *findFont(std::string_view id);

        BulletShape *findShape(std::string_view id);

        BulletMotion *findMotion(std::string_view id);

        LaserSpec *findLaser(std::string_view id);

        AdvancedBulletSpec *findAdvanced(std::string_view id);

        SpellCard *findSpellCard(std::string_view id);

        GameConfig *findGameConfig(std::string_view id);

        // ---- id lists (first authored, stable) ---------------------------------
        [[nodiscard]] const std::vector<std::string> &characterIds() const noexcept { return characterIds_; }
        [[nodiscard]] const std::vector<std::string> &patternIds() const noexcept { return patternIds_; }
        [[nodiscard]] const std::vector<std::string> &stageIds() const noexcept { return stageIds_; }
        [[nodiscard]] const std::vector<std::string> &dialogueIds() const noexcept { return dialogueIds_; }
        [[nodiscard]] const std::vector<std::string> &backgroundIds() const noexcept { return backgroundIds_; }
        [[nodiscard]] const std::vector<std::string> &audioIds() const noexcept { return audioIds_; }
        [[nodiscard]] const std::vector<std::string> &screenIds() const noexcept { return screenIds_; }
        [[nodiscard]] const std::vector<std::string> &storyIds() const noexcept { return storyIds_; }
        [[nodiscard]] const std::vector<std::string> &fontIds() const noexcept { return fontIds_; }
        [[nodiscard]] const std::vector<std::string> &shapeIds() const noexcept { return shapeIds_; }
        [[nodiscard]] const std::vector<std::string> &motionIds() const noexcept { return motionIds_; }
        [[nodiscard]] const std::vector<std::string> &laserIds() const noexcept { return laserIds_; }
        [[nodiscard]] const std::vector<std::string> &advancedIds() const noexcept { return advancedIds_; }
        [[nodiscard]] const std::vector<std::string> &spellCardIds() const noexcept { return spellCardIds_; }
        [[nodiscard]] const std::vector<std::string> &gameConfigIds() const noexcept { return gameConfigIds_; }

        // ---- mutable storage (editors add/remove and then call refreshIdLists) --
        [[nodiscard]] std::unordered_map<std::string, Character> &characters() noexcept { return characters_; }
        [[nodiscard]] std::unordered_map<std::string, DanmakuPattern> &patterns() noexcept { return patterns_; }
        [[nodiscard]] std::unordered_map<std::string, Stage> &stages() noexcept { return stages_; }
        [[nodiscard]] std::unordered_map<std::string, Dialogue> &dialogues() noexcept { return dialogues_; }
        [[nodiscard]] std::unordered_map<std::string, Background> &backgrounds() noexcept { return backgrounds_; }
        [[nodiscard]] std::unordered_map<std::string, AudioAsset> &audio() noexcept { return audio_; }
        [[nodiscard]] std::unordered_map<std::string, ScreenSpec> &screens() noexcept { return screens_; }
        [[nodiscard]] std::unordered_map<std::string, Story> &stories() noexcept { return stories_; }
        [[nodiscard]] std::unordered_map<std::string, FontSpec> &fonts() noexcept { return fonts_; }
        [[nodiscard]] std::unordered_map<std::string, BulletShape> &shapes() noexcept { return shapes_; }
        [[nodiscard]] std::unordered_map<std::string, BulletMotion> &motions() noexcept { return motions_; }
        [[nodiscard]] std::unordered_map<std::string, LaserSpec> &lasers() noexcept { return lasers_; }
        [[nodiscard]] std::unordered_map<std::string, AdvancedBulletSpec> &advanced() noexcept { return advanced_; }
        [[nodiscard]] std::unordered_map<std::string, SpellCard> &spellCards() noexcept { return spellCards_; }
        [[nodiscard]] std::unordered_map<std::string, GameConfig> &gameConfigs() noexcept { return gameConfigs_; }

        [[nodiscard]] const std::unordered_map<std::string, Character> &characters() const noexcept
        {
            return characters_;
        }

        [[nodiscard]] const std::unordered_map<std::string, DanmakuPattern> &patterns() const noexcept
        {
            return patterns_;
        }

        [[nodiscard]] const std::unordered_map<std::string, Stage> &stages() const noexcept { return stages_; }
        [[nodiscard]] const std::unordered_map<std::string, Dialogue> &dialogues() const noexcept { return dialogues_; }

        [[nodiscard]] const std::unordered_map<std::string, Background> &backgrounds() const noexcept
        {
            return backgrounds_;
        }

        [[nodiscard]] const std::unordered_map<std::string, AudioAsset> &audio() const noexcept { return audio_; }
        [[nodiscard]] const std::unordered_map<std::string, ScreenSpec> &screens() const noexcept { return screens_; }
        [[nodiscard]] const std::unordered_map<std::string, Story> &stories() const noexcept { return stories_; }
        [[nodiscard]] const std::unordered_map<std::string, FontSpec> &fonts() const noexcept { return fonts_; }
        [[nodiscard]] const std::unordered_map<std::string, BulletShape> &shapes() const noexcept { return shapes_; }
        [[nodiscard]] const std::unordered_map<std::string, BulletMotion> &motions() const noexcept { return motions_; }
        [[nodiscard]] const std::unordered_map<std::string, LaserSpec> &lasers() const noexcept { return lasers_; }

        [[nodiscard]] const std::unordered_map<std::string, AdvancedBulletSpec> &advanced() const noexcept
        {
            return advanced_;
        }

        [[nodiscard]] const std::unordered_map<std::string, SpellCard> &spellCards() const noexcept
        {
            return spellCards_;
        }

        [[nodiscard]] const std::unordered_map<std::string, GameConfig> &gameConfigs() const noexcept
        {
            return gameConfigs_;
        }

        void refreshIdLists();

        // Registers/replaces a document from typed storage into the matching map.
        bool insert(const Character &document);

        bool insert(const DanmakuPattern &document);

        bool insert(const Stage &document);

        bool insert(const Dialogue &document);

        bool insert(const Background &document);

        bool insert(const AudioAsset &document);

        bool insert(const ScreenSpec &document);

        bool insert(const Story &document);

        bool insert(const FontSpec &document);

        bool insert(const BulletShape &document);

        bool insert(const BulletMotion &document);

        bool insert(const LaserSpec &document);

        bool insert(const AdvancedBulletSpec &document);

        bool insert(const SpellCard &document);

        bool insert(const GameConfig &document);

        bool remove(DocumentType type, std::string_view id);

        // ---- persistence -------------------------------------------------------
        // Saves one document into its conventional directory (creating it if
        // needed). Returns false and fills error on failure.
        bool saveCharacter(const Character &document, std::string *error = nullptr);

        bool savePattern(const DanmakuPattern &document, std::string *error = nullptr);

        bool saveStage(const Stage &document, std::string *error = nullptr);

        bool saveDialogue(const Dialogue &document, std::string *error = nullptr);

        bool saveBackground(const Background &document, std::string *error = nullptr);

        bool saveAudio(const AudioAsset &document, std::string *error = nullptr);

        bool saveScreen(const ScreenSpec &document, std::string *error = nullptr);

        bool saveStory(const Story &document, std::string *error = nullptr);

        bool saveFont(const FontSpec &document, std::string *error = nullptr);

        bool saveShape(const BulletShape &document, std::string *error = nullptr);

        bool saveMotion(const BulletMotion &document, std::string *error = nullptr);

        bool saveLaser(const LaserSpec &document, std::string *error = nullptr);

        bool saveAdvanced(const AdvancedBulletSpec &document, std::string *error = nullptr);

        bool saveSpellCard(const SpellCard &document, std::string *error = nullptr);

        bool saveGameConfig(const GameConfig &document, std::string *error = nullptr);

        bool saveManifest(std::string *error = nullptr);

        bool saveAll(std::string *error = nullptr);

        // Deletes the file for a document id (no-op when the file is absent).
        bool deleteDocumentFile(DocumentType type, std::string_view id, std::string *error = nullptr);

        // ---- path helpers ------------------------------------------------------
        [[nodiscard]] std::filesystem::path patternsDirectory() const { return root_ / "danmaku"; }
        [[nodiscard]] std::filesystem::path stagesDirectory() const { return root_ / "stages"; }
        [[nodiscard]] std::filesystem::path dialoguesDirectory() const { return root_ / "dialogue"; }
        [[nodiscard]] std::filesystem::path backgroundsDirectory() const { return root_ / "backgrounds"; }
        [[nodiscard]] std::filesystem::path charactersDirectory() const { return root_ / "characters"; }
        [[nodiscard]] std::filesystem::path audioDirectory() const { return root_ / "audio"; }
        [[nodiscard]] std::filesystem::path screensDirectory() const { return root_ / "screens"; }
        [[nodiscard]] std::filesystem::path storiesDirectory() const { return root_ / "stories"; }
        [[nodiscard]] std::filesystem::path fontsDirectory() const { return root_ / "fonts"; }
        [[nodiscard]] std::filesystem::path bulletShapesDirectory() const { return root_ / "bullets" / "shapes"; }
        [[nodiscard]] std::filesystem::path bulletMotionsDirectory() const { return root_ / "bullets" / "motions"; }
        [[nodiscard]] std::filesystem::path bulletLasersDirectory() const { return root_ / "bullets" / "lasers"; }
        [[nodiscard]] std::filesystem::path bulletAdvancedDirectory() const { return root_ / "bullets" / "advanced"; }
        [[nodiscard]] std::filesystem::path spellCardsDirectory() const { return root_ / "spellcards"; }
        [[nodiscard]] std::filesystem::path gameConfigDirectory() const { return root_ / "config"; }
        [[nodiscard]] std::filesystem::path texturesDirectory() const { return root_ / "textures"; }
        [[nodiscard]] std::filesystem::path audioBgmDirectory() const { return root_ / "audio" / "bgm"; }
        [[nodiscard]] std::filesystem::path audioSfxDirectory() const { return root_ / "audio" / "sfx"; }

        // Creates the standard content directory tree under `root`.
        static bool ensureDirectoryLayout(const std::filesystem::path &root, std::string *error = nullptr);

        // Standalone file helpers (used by Save As and the project generator).
        static bool loadCharacterFile(const std::filesystem::path &path, Character &out, std::string *error = nullptr);

        static bool saveCharacterFile(const std::filesystem::path &path, const Character &doc,
                                      std::string *error = nullptr);

        static bool loadPatternFile(const std::filesystem::path &path, DanmakuPattern &out,
                                    std::string *error = nullptr);

        static bool savePatternFile(const std::filesystem::path &path, const DanmakuPattern &doc,
                                    std::string *error = nullptr);

        static bool loadStageFile(const std::filesystem::path &path, Stage &out, std::string *error = nullptr);

        static bool saveStageFile(const std::filesystem::path &path, const Stage &doc, std::string *error = nullptr);

        static bool loadDialogueFile(const std::filesystem::path &path, Dialogue &out, std::string *error = nullptr);

        static bool saveDialogueFile(const std::filesystem::path &path, const Dialogue &doc,
                                     std::string *error = nullptr);

        static bool loadGameConfigFile(const std::filesystem::path &path, GameConfig &out,
                                       std::string *error = nullptr);

        static bool saveGameConfigFile(const std::filesystem::path &path, const GameConfig &doc,
                                       std::string *error = nullptr);

        static bool loadGameManifest(const std::filesystem::path &path, GameManifest &out,
                                     std::string *error = nullptr);

        static bool saveGameManifestFile(const std::filesystem::path &path, const GameManifest &doc,
                                         std::string *error = nullptr);

        static bool loadProjectManifest(const std::filesystem::path &path, ProjectManifest &out,
                                        std::string *error = nullptr);

        static bool saveProjectManifest(const std::filesystem::path &path, const ProjectManifest &doc,
                                        std::string *error = nullptr);

        // ---- default documents -------------------------------------------------
        static DanmakuPattern makeDefaultPattern(std::string id);

        static Stage makeDefaultStage(std::string id);

        static Dialogue makeDefaultDialogue(std::string id);

        static ScreenSpec makeDefaultScreen(std::string id, ScreenKind kind);

        static Story makeDefaultStory(std::string id);

        static Character makeDefaultCharacter(std::string id, CharacterRole role);

        static BulletShape makeDefaultShape(std::string id);

        static BulletMotion makeDefaultMotion(std::string id);

        static LaserSpec makeDefaultLaser(std::string id);

        static AdvancedBulletSpec makeDefaultAdvanced(std::string id);

        static SpellCard makeDefaultSpellCard(std::string id);

        static FontSpec makeDefaultFont(std::string id);

        static GameConfig makeDefaultGameConfig(std::string id);

        static AudioAsset makeDefaultAudio(std::string id, AudioCategory category);

    private:
        void clear();

        void rebuildIdLists();

        bool loadDocumentFile(const std::filesystem::path &file, std::string *error);

        bool writeDocument(DocumentType type, const std::string &id, const std::string &serialized,
                           std::string *error);

        std::filesystem::path fileFor(DocumentType type, std::string_view id) const;

        std::filesystem::path root_{};
        bool loaded_{false};
        GameManifest manifest_{};
        std::unordered_map<std::string, Character> characters_{};
        std::unordered_map<std::string, DanmakuPattern> patterns_{};
        std::unordered_map<std::string, Stage> stages_{};
        std::unordered_map<std::string, Dialogue> dialogues_{};
        std::unordered_map<std::string, Background> backgrounds_{};
        std::unordered_map<std::string, AudioAsset> audio_{};
        std::unordered_map<std::string, ScreenSpec> screens_{};
        std::unordered_map<std::string, Story> stories_{};
        std::unordered_map<std::string, FontSpec> fonts_{};
        std::unordered_map<std::string, BulletShape> shapes_{};
        std::unordered_map<std::string, BulletMotion> motions_{};
        std::unordered_map<std::string, LaserSpec> lasers_{};
        std::unordered_map<std::string, AdvancedBulletSpec> advanced_{};
        std::unordered_map<std::string, SpellCard> spellCards_{};
        std::unordered_map<std::string, GameConfig> gameConfigs_{};
        std::vector<std::string> characterIds_{};
        std::vector<std::string> patternIds_{};
        std::vector<std::string> stageIds_{};
        std::vector<std::string> dialogueIds_{};
        std::vector<std::string> backgroundIds_{};
        std::vector<std::string> audioIds_{};
        std::vector<std::string> screenIds_{};
        std::vector<std::string> storyIds_{};
        std::vector<std::string> fontIds_{};
        std::vector<std::string> shapeIds_{};
        std::vector<std::string> motionIds_{};
        std::vector<std::string> laserIds_{};
        std::vector<std::string> advancedIds_{};
        std::vector<std::string> spellCardIds_{};
        std::vector<std::string> gameConfigIds_{};
    };
} // namespace vstg::data
