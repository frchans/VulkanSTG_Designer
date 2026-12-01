#include "vstg/data/Types.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <string>

namespace vstg::data
{
    namespace
    {
        const std::string &emptyString()
        {
            static const std::string kEmpty;
            return kEmpty;
        }

        std::string lowerCopy(std::string_view text)
        {
            std::string out(text);
            for (char &c: out) { c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
            return out;
        }

        // Lowercase and strip separators so "player_lead", "playerLead" and
        // "Player-Lead" all match the same authoring name.
        std::string compactCopy(std::string_view text)
        {
            std::string out;
            out.reserve(text.size());
            for (char c: text)
            {
                const unsigned char uc = static_cast<unsigned char>(c);
                if (std::isalnum(uc) != 0) { out.push_back(static_cast<char>(std::tolower(uc))); }
            }
            return out;
        }

        template<std::size_t N>
        std::string_view nameFor(const std::array<std::string_view, N> &names, int value,
                                 std::string_view fallback) noexcept
        {
            if (value >= 0 && value < static_cast<int>(N)) { return names[static_cast<std::size_t>(value)]; }
            return fallback;
        }

        template<std::size_t N>
        bool parseName(const std::array<std::string_view, N> &names, std::string_view text, int &index)
        {
            const std::string lowered = lowerCopy(text);
            if (lowered.empty()) { return false; }
            for (std::size_t i = 0; i < N; ++i)
            {
                if (lowered == names[i])
                {
                    index = static_cast<int>(i);
                    return true;
                }
            }
            const std::string compact = compactCopy(lowered);
            if (compact.empty()) { return false; }
            for (std::size_t i = 0; i < N; ++i)
            {
                if (compact == compactCopy(names[i]))
                {
                    index = static_cast<int>(i);
                    return true;
                }
            }
            return false;
        }

        template<typename Enum, std::size_t N>
        bool parseEnum(const std::array<std::string_view, N> &names, std::string_view text,
                       Enum &out) noexcept
        {
            int index = -1;
            if (!parseName(names, text, index)) { return false; }
            out = static_cast<Enum>(index);
            return true;
        }
    } // namespace

    // ===========================================================================
    // LocalizedText
    // ===========================================================================

    const std::string &LocalizedText::get(std::string_view locale) const
    {
        const auto it = byLocale.find(std::string(locale));
        return it == byLocale.end() ? emptyString() : it->second;
    }

    std::string LocalizedText::resolve(std::string_view locale) const
    {
        if (!locale.empty())
        {
            const auto it = byLocale.find(std::string(locale));
            if (it != byLocale.end() && !it->second.empty()) { return it->second; }
        }
        const auto english = byLocale.find(std::string(kDefaultLocale));
        if (english != byLocale.end() && !english->second.empty()) { return english->second; }
        // First authored entry: std::map keeps locale keys sorted, so this is
        // deterministic regardless of insertion order.
        for (const auto &entry: byLocale) { if (!entry.second.empty()) { return entry.second; } }
        return {};
    }

    void LocalizedText::set(std::string_view locale, std::string value)
    {
        if (locale.empty()) { return; }
        byLocale[std::string(locale)] = std::move(value);
    }

    std::vector<std::string> LocalizedText::locales() const
    {
        std::vector<std::string> result;
        result.reserve(byLocale.size());
        for (const std::string_view locale: kLocales)
        {
            if (byLocale.find(std::string(locale)) != byLocale.end()) { result.emplace_back(locale); }
        }
        for (const auto &entry: byLocale)
        {
            const std::string_view locale(entry.first);
            const bool shipped = std::find(kLocales.begin(), kLocales.end(), locale) != kLocales.end();
            if (!shipped) { result.push_back(entry.first); }
        }
        return result;
    }

    // ===========================================================================
    // Screen layout helpers
    // ===========================================================================

    namespace
    {
        constexpr int kMinCanvasWidth = 320;
        constexpr int kMinCanvasHeight = 240;

        int positiveExtent(int value) noexcept { return std::max(0, value); }

        Rect toRect(const ScreenLayoutRect &rect) noexcept
        {
            return Rect{
                static_cast<float>(rect.x), static_cast<float>(rect.y),
                static_cast<float>(positiveExtent(rect.width)),
                static_cast<float>(positiveExtent(rect.height))
            };
        }

        void setGeometry(GameScreenLayout &layout, ScreenLayoutRect playfield, bool sidebarVisible,
                         ScreenLayoutRect sidebar) noexcept
        {
            layout.playfield = playfield;
            layout.sidebarVisible = sidebarVisible;
            layout.sidebar = sidebar;
        }
    } // namespace

    ScreenLayoutMetrics layoutMetrics(const GameScreenLayout &layout) noexcept
    {
        ScreenLayoutMetrics metrics;
        metrics.playfield = toRect(layout.playfield);
        metrics.sidebar = toRect(layout.sidebar);
        metrics.sidebarVisible = layout.sidebarVisible;

        // Canvas = bounding box of the playfield and the visible sidebar. Rects are
        // anchored at the canvas origin, so the extent is the farthest right/bottom
        // edge; negative rect sizes contribute nothing.
        int right = std::max(0, layout.playfield.x + positiveExtent(layout.playfield.width));
        int bottom = std::max(0, layout.playfield.y + positiveExtent(layout.playfield.height));
        if (layout.sidebarVisible)
        {
            right = std::max(right, layout.sidebar.x + positiveExtent(layout.sidebar.width));
            bottom = std::max(bottom, layout.sidebar.y + positiveExtent(layout.sidebar.height));
        }
        metrics.canvasWidth = std::max(kMinCanvasWidth, right);
        metrics.canvasHeight = std::max(kMinCanvasHeight, bottom);
        return metrics;
    }

    void applyScreenLayoutPreset(GameScreenLayout &layout, std::string_view presetId)
    {
        constexpr ScreenLayoutRect kPlayfield{0, 0, 960, 720};
        if (presetId == "full_canvas")
        {
            layout.preset = "full_canvas";
            setGeometry(layout, kPlayfield, false, ScreenLayoutRect{960, 0, 320, 720});
        } else if (presetId == "touhou_classic")
        {
            layout.preset = "touhou_classic";
            setGeometry(layout, kPlayfield, true, ScreenLayoutRect{960, 0, 320, 720});
        } else if (presetId == "touhou_wide")
        {
            layout.preset = "touhou_wide";
            setGeometry(layout, kPlayfield, true, ScreenLayoutRect{960, 0, 480, 720});
        } else if (presetId == "pc98_classic")
        {
            layout.preset = "pc98_classic";
            setGeometry(layout, kPlayfield, true, ScreenLayoutRect{0, 720, 960, 140});
        } else
        {
            // "custom" and unknown ids keep the authored geometry untouched.
            layout.preset = "custom";
        }
    }

    std::vector<std::string_view> screenLayoutPresetIds()
    {
        return {"full_canvas", "touhou_classic", "touhou_wide", "pc98_classic", "custom"};
    }

    // ===========================================================================
    // Enum string conversion
    // ===========================================================================

    std::string_view toString(Difficulty value) noexcept
    {
        return nameFor(kDifficultyNames, static_cast<int>(value), kDifficultyNames[1]);
    }

    std::string_view toString(Side value) noexcept
    {
        return nameFor(kSideNames, static_cast<int>(value), kSideNames[0]);
    }

    std::string_view toString(EmitterType value) noexcept
    {
        return nameFor(kEmitterTypeNames, static_cast<int>(value), kEmitterTypeNames[0]);
    }

    std::string_view toString(AimMode value) noexcept
    {
        return nameFor(kAimModeNames, static_cast<int>(value), kAimModeNames[0]);
    }

    std::string_view toString(EnemyPath value) noexcept
    {
        return nameFor(kEnemyPathNames, static_cast<int>(value), kEnemyPathNames[0]);
    }

    std::string_view toString(StageEventType value) noexcept
    {
        return nameFor(kEventTypeNames, static_cast<int>(value), kEventTypeNames[0]);
    }

    std::string_view toString(AudioCategory value) noexcept
    {
        return nameFor(kAudioCategoryNames, static_cast<int>(value), kAudioCategoryNames[0]);
    }

    std::string_view toString(ScreenKind value) noexcept
    {
        return nameFor(kScreenKindNames, static_cast<int>(value), kScreenKindNames[9]);
    }

    std::string_view toString(UiElementKind value) noexcept
    {
        return nameFor(kUiElementKindNames, static_cast<int>(value), kUiElementKindNames[0]);
    }

    std::string_view toString(UiAction value) noexcept
    {
        // kUiActionNames carries a legacy duplicate trailing entry; only the first
        // `UiAction`-valued entries are meaningful for conversion.
        return nameFor(kUiActionNames, static_cast<int>(value), kUiActionNames[0]);
    }

    std::string_view toString(StoryNodeKind value) noexcept
    {
        return nameFor(kStoryNodeKindNames, static_cast<int>(value), kStoryNodeKindNames[0]);
    }

    std::string_view toString(ShapeKind value) noexcept
    {
        return nameFor(kShapeKindNames, static_cast<int>(value), kShapeKindNames[0]);
    }

    std::string_view toString(MotionKind value) noexcept
    {
        return nameFor(kMotionKindNames, static_cast<int>(value), kMotionKindNames[0]);
    }

    std::string_view toString(LaserKind value) noexcept
    {
        return nameFor(kLaserKindNames, static_cast<int>(value), kLaserKindNames[0]);
    }

    std::string_view toString(SpellEffectKind value) noexcept
    {
        return nameFor(kSpellEffectKindNames, static_cast<int>(value), kSpellEffectKindNames[0]);
    }

    std::string_view toString(ResolutionMode value) noexcept
    {
        return nameFor(kResolutionModeNames, static_cast<int>(value), kResolutionModeNames[0]);
    }

    std::string_view toString(CharacterRole value) noexcept
    {
        return nameFor(kCharacterRoleNames, static_cast<int>(value), kCharacterRoleNames[0]);
    }

    bool parseDifficulty(std::string_view text, Difficulty &out) noexcept
    {
        return parseEnum(kDifficultyNames, text, out);
    }

    bool parseSide(std::string_view text, Side &out) noexcept
    {
        if (text.empty())
        {
            out = Side::Left;
            return true;
        }
        return parseEnum(kSideNames, text, out);
    }

    bool parseEmitterType(std::string_view text, EmitterType &out) noexcept
    {
        return parseEnum(kEmitterTypeNames, text, out);
    }

    bool parseAimMode(std::string_view text, AimMode &out) noexcept
    {
        if (text.empty())
        {
            out = AimMode::None;
            return true;
        }
        // Legacy v1 name for aiming at the player.
        if (lowerCopy(text) == "aimed")
        {
            out = AimMode::Player;
            return true;
        }
        return parseEnum(kAimModeNames, text, out);
    }

    bool parseEnemyPath(std::string_view text, EnemyPath &out) noexcept
    {
        return parseEnum(kEnemyPathNames, text, out);
    }

    bool parseStageEventType(std::string_view text, StageEventType &out) noexcept
    {
        return parseEnum(kEventTypeNames, text, out);
    }

    bool parseAudioCategory(std::string_view text, AudioCategory &out) noexcept
    {
        return parseEnum(kAudioCategoryNames, text, out);
    }

    bool parseScreenKind(std::string_view text, ScreenKind &out) noexcept
    {
        return parseEnum(kScreenKindNames, text, out);
    }

    bool parseUiElementKind(std::string_view text, UiElementKind &out) noexcept
    {
        return parseEnum(kUiElementKindNames, text, out);
    }

    bool parseUiAction(std::string_view text, UiAction &out) noexcept
    {
        // Only the entries that map onto a UiAction enumerator participate.
        constexpr std::size_t kActionCount = 10;
        const std::string lowered = lowerCopy(text);
        if (lowered.empty()) { return false; }
        for (std::size_t i = 0; i < kActionCount && i < kUiActionNames.size(); ++i)
        {
            if (lowered == kUiActionNames[i])
            {
                out = static_cast<UiAction>(i);
                return true;
            }
        }
        const std::string compact = compactCopy(lowered);
        for (std::size_t i = 0; i < kActionCount && i < kUiActionNames.size(); ++i)
        {
            if (compact == compactCopy(kUiActionNames[i]))
            {
                out = static_cast<UiAction>(i);
                return true;
            }
        }
        return false;
    }

    bool parseStoryNodeKind(std::string_view text, StoryNodeKind &out) noexcept
    {
        return parseEnum(kStoryNodeKindNames, text, out);
    }

    bool parseShapeKind(std::string_view text, ShapeKind &out) noexcept
    {
        return parseEnum(kShapeKindNames, text, out);
    }

    bool parseMotionKind(std::string_view text, MotionKind &out) noexcept
    {
        return parseEnum(kMotionKindNames, text, out);
    }

    bool parseLaserKind(std::string_view text, LaserKind &out) noexcept
    {
        return parseEnum(kLaserKindNames, text, out);
    }

    bool parseSpellEffectKind(std::string_view text, SpellEffectKind &out) noexcept
    {
        return parseEnum(kSpellEffectKindNames, text, out);
    }

    bool parseResolutionMode(std::string_view text, ResolutionMode &out) noexcept
    {
        return parseEnum(kResolutionModeNames, text, out);
    }

    bool parseCharacterRole(std::string_view text, CharacterRole &out) noexcept
    {
        return parseEnum(kCharacterRoleNames, text, out);
    }
} // namespace vstg::data
