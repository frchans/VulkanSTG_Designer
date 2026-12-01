#include "modules/config/ConfigSupport.hpp"

#include <algorithm>

#include "framework/i18n/LanguageManager.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        const char *const kActionIds[] = {
            "shoot", "bomb", "focus", "pause", "up", "down",
            "left", "right", "skip", "confirm", "cancel"
        };

        QString tr(const LanguageManager &i18n, const char *key, const char *fallback)
        {
            return i18n.translate(QString::fromUtf8(key), QString::fromUtf8(fallback));
        }
    } // namespace

    QString resolutionModeLabel(const LanguageManager &i18n, vstg::data::ResolutionMode mode)
    {
        switch (mode)
        {
            case vstg::data::ResolutionMode::Letterbox:
                return tr(i18n, "config.resolutionMode.letterbox", "Letterbox (keep aspect ratio)");
            case vstg::data::ResolutionMode::Stretch:
                return tr(i18n, "config.resolutionMode.stretch", "Stretch to fill");
            case vstg::data::ResolutionMode::IntegerScale:
                return tr(i18n, "config.resolutionMode.integer", "Integer scale (pixel perfect)");
        }
        return {};
    }

    QStringList resolutionModeLabels(const LanguageManager &i18n)
    {
        return {
            resolutionModeLabel(i18n, vstg::data::ResolutionMode::Letterbox),
            resolutionModeLabel(i18n, vstg::data::ResolutionMode::Stretch),
            resolutionModeLabel(i18n, vstg::data::ResolutionMode::IntegerScale)
        };
    }

    QString difficultyLabel(const LanguageManager &i18n, vstg::data::Difficulty difficulty)
    {
        switch (difficulty)
        {
            case vstg::data::Difficulty::Easy: return tr(i18n, "config.difficulty.easy", "Easy");
            case vstg::data::Difficulty::Normal: return tr(i18n, "config.difficulty.normal", "Normal");
            case vstg::data::Difficulty::Hard: return tr(i18n, "config.difficulty.hard", "Hard");
            case vstg::data::Difficulty::Lunatic: return tr(i18n, "config.difficulty.lunatic", "Lunatic");
        }
        return {};
    }

    QStringList difficultyLabels(const LanguageManager &i18n)
    {
        return {
            difficultyLabel(i18n, vstg::data::Difficulty::Easy),
            difficultyLabel(i18n, vstg::data::Difficulty::Normal),
            difficultyLabel(i18n, vstg::data::Difficulty::Hard),
            difficultyLabel(i18n, vstg::data::Difficulty::Lunatic)
        };
    }

    QString audioCategoryShortLabel(const LanguageManager &i18n, vstg::data::AudioCategory category)
    {
        switch (category)
        {
            case vstg::data::AudioCategory::Music: return tr(i18n, "config.audio.music", "Music");
            case vstg::data::AudioCategory::Sfx: return tr(i18n, "config.audio.sfx", "SFX");
            case vstg::data::AudioCategory::Ambience: return tr(i18n, "config.audio.ambience", "Ambience");
            case vstg::data::AudioCategory::Voice: return tr(i18n, "config.audio.voice", "Voice");
        }
        return {};
    }

    QStringList gameplayActionIds()
    {
        QStringList ids;
        for (const char *id: kActionIds) { ids.append(QString::fromUtf8(id)); }
        return ids;
    }

    QString gameplayActionLabel(const LanguageManager &i18n, const QString &actionId)
    {
        if (actionId == QStringLiteral("shoot")) return tr(i18n, "config.action.shoot", "Shoot");
        if (actionId == QStringLiteral("bomb")) return tr(i18n, "config.action.bomb", "Bomb");
        if (actionId == QStringLiteral("focus")) return tr(i18n, "config.action.focus", "Focus (slow)");
        if (actionId == QStringLiteral("pause")) return tr(i18n, "config.action.pause", "Pause");
        if (actionId == QStringLiteral("up")) return tr(i18n, "config.action.up", "Move up");
        if (actionId == QStringLiteral("down")) return tr(i18n, "config.action.down", "Move down");
        if (actionId == QStringLiteral("left")) return tr(i18n, "config.action.left", "Move left");
        if (actionId == QStringLiteral("right")) return tr(i18n, "config.action.right", "Move right");
        if (actionId == QStringLiteral("skip")) return tr(i18n, "config.action.skip", "Skip / menu");
        if (actionId == QStringLiteral("confirm")) return tr(i18n, "config.action.confirm", "Confirm");
        if (actionId == QStringLiteral("cancel")) return tr(i18n, "config.action.cancel", "Cancel / back");
        return actionId;
    }

    int defaultKeyCodeForAction(const QString &actionId)
    {
        // Same defaults the project generator writes: WASD move, Z/X shoot/bomb,
        // Shift focus, Esc pause, Tab skip, Enter confirm, Backspace cancel.
        if (actionId == QStringLiteral("up")) return 87; // W
        if (actionId == QStringLiteral("down")) return 83; // S
        if (actionId == QStringLiteral("left")) return 65; // A
        if (actionId == QStringLiteral("right")) return 68; // D
        if (actionId == QStringLiteral("shoot")) return 90; // Z
        if (actionId == QStringLiteral("bomb")) return 88; // X
        if (actionId == QStringLiteral("focus")) return 16; // Shift
        if (actionId == QStringLiteral("pause")) return 27; // Esc
        if (actionId == QStringLiteral("skip")) return 9; // Tab
        if (actionId == QStringLiteral("confirm")) return 13; // Enter
        if (actionId == QStringLiteral("cancel")) return 8; // Backspace
        return 0;
    }

    QString keyCodeName(int code)
    {
        if (code <= 0) { return QStringLiteral("-"); }
        if (code >= 65 && code <= 90) { return QString(QChar(code)); }
        if (code >= 48 && code <= 57) { return QString(QChar(code)); }
        if (code >= 112 && code <= 123) { return QStringLiteral("F%1").arg(code - 111); }
        switch (code)
        {
            case 8: return QStringLiteral("Backspace");
            case 9: return QStringLiteral("Tab");
            case 13: return QStringLiteral("Enter");
            case 16: return QStringLiteral("Shift");
            case 17: return QStringLiteral("Ctrl");
            case 18: return QStringLiteral("Alt");
            case 27: return QStringLiteral("Esc");
            case 32: return QStringLiteral("Space");
            case 33: return QStringLiteral("PageUp");
            case 34: return QStringLiteral("PageDown");
            case 35: return QStringLiteral("End");
            case 36: return QStringLiteral("Home");
            case 37: return QStringLiteral("Left");
            case 38: return QStringLiteral("Up");
            case 39: return QStringLiteral("Right");
            case 40: return QStringLiteral("Down");
            case 45: return QStringLiteral("Insert");
            case 46: return QStringLiteral("Delete");
            case 186: return QStringLiteral(";");
            case 187: return QStringLiteral("=");
            case 188: return QStringLiteral(",");
            case 189: return QStringLiteral("-");
            case 190: return QStringLiteral(".");
            case 191: return QStringLiteral("/");
            case 192: return QStringLiteral("`");
            case 219: return QStringLiteral("[");
            case 220: return QStringLiteral("\\");
            case 221: return QStringLiteral("]");
            case 222: return QStringLiteral("'");
            default: break;
        }
        return QStringLiteral("Key %1").arg(code);
    }

    int keyCodeFromQtKey(int qtKey)
    {
        if (qtKey >= Qt::Key_A && qtKey <= Qt::Key_Z) { return qtKey; }
        if (qtKey >= Qt::Key_0 && qtKey <= Qt::Key_9) { return qtKey; }
        if (qtKey >= Qt::Key_F1 && qtKey <= Qt::Key_F12) { return 112 + (qtKey - Qt::Key_F1); }
        switch (qtKey)
        {
            case Qt::Key_Backspace: return 8;
            case Qt::Key_Tab: return 9;
            case Qt::Key_Return: return 13;
            case Qt::Key_Enter: return 13;
            case Qt::Key_Shift: return 16;
            case Qt::Key_Control: return 17;
            case Qt::Key_Alt: return 18;
            case Qt::Key_Escape: return 27;
            case Qt::Key_Space: return 32;
            case Qt::Key_PageUp: return 33;
            case Qt::Key_PageDown: return 34;
            case Qt::Key_End: return 35;
            case Qt::Key_Home: return 36;
            case Qt::Key_Left: return 37;
            case Qt::Key_Up: return 38;
            case Qt::Key_Right: return 39;
            case Qt::Key_Down: return 40;
            case Qt::Key_Insert: return 45;
            case Qt::Key_Delete: return 46;
            case Qt::Key_Semicolon: return 186;
            case Qt::Key_Equal: return 187;
            case Qt::Key_Comma: return 188;
            case Qt::Key_Minus: return 189;
            case Qt::Key_Period: return 190;
            case Qt::Key_Slash: return 191;
            case Qt::Key_QuoteLeft: return 192;
            case Qt::Key_BracketLeft: return 219;
            case Qt::Key_Backslash: return 220;
            case Qt::Key_BracketRight: return 221;
            case Qt::Key_Apostrophe: return 222;
            default: break;
        }
        return 0;
    }

    QStringList arrowKeyModeLabels(const LanguageManager &i18n)
    {
        return {
            tr(i18n, "config.arrowMode.move", "Arrow keys move"),
            tr(i18n, "config.arrowMode.shoot", "Arrow keys shoot (Touhou style)")
        };
    }

    vstg::data::GameConfig *activeGameConfig(vstg::data::ContentDatabase *content)
    {
        if (content == nullptr) { return nullptr; }
        const std::string configId = content->manifest().gameConfig;
        if (!configId.empty())
        {
            if (vstg::data::GameConfig *config = content->findGameConfig(configId)) { return config; }
        }
        if (!content->gameConfigIds().empty()) { return content->findGameConfig(content->gameConfigIds().front()); }
        return nullptr;
    }

    const vstg::data::GameConfig *activeGameConfig(const vstg::data::ContentDatabase *content)
    {
        return activeGameConfig(const_cast<vstg::data::ContentDatabase *>(content));
    }

    QStringList documentIdChoices(const vstg::data::ContentDatabase *content,
                                  vstg::data::DocumentType type)
    {
        QStringList choices;
        choices.append(QStringLiteral("(none)"));
        if (content == nullptr) { return choices; }
        const auto appendAll = [&choices](const std::vector<std::string> &ids)
        {
            for (const std::string &id: ids) { choices.append(QString::fromStdString(id)); }
        };
        switch (type)
        {
            case vstg::data::DocumentType::Screen: appendAll(content->screenIds());
                break;
            case vstg::data::DocumentType::Story: appendAll(content->storyIds());
                break;
            case vstg::data::DocumentType::Stage: appendAll(content->stageIds());
                break;
            case vstg::data::DocumentType::Font: appendAll(content->fontIds());
                break;
            case vstg::data::DocumentType::Audio: appendAll(content->audioIds());
                break;
            default: break;
        }
        return choices;
    }

    int documentIdIndex(const QStringList &choices, const std::string &id)
    {
        if (id.empty()) { return 0; }
        const int index = static_cast<int>(choices.indexOf(QString::fromStdString(id)));
        return index >= 0 ? index : 0;
    }

    std::vector<vstg::data::KeyBinding> defaultKeyBindings()
    {
        // Must match ContentDatabase::makeDefaultGameConfig() and the project
        // generator: platform-independent key codes (WASD move, Z/X shoot/bomb,
        // Shift focus, Esc pause, Enter+Z confirm, Backspace cancel, Tab skip), in
        // the same order so a reset produces byte-identical bindings.
        struct DefaultBinding
        {
            const char *action;
            int primary;
            int secondary;
        };
        const DefaultBinding defaults[] = {
            {"up", 87, 0}, {"down", 83, 0}, {"left", 65, 0}, {"right", 68, 0},
            {"shoot", 90, 0}, {"bomb", 88, 0}, {"focus", 16, 0}, {"pause", 27, 0},
            {"confirm", 13, 90}, {"cancel", 8, 0}, {"skip", 9, 0},
        };
        std::vector<vstg::data::KeyBinding> bindings;
        bindings.reserve(sizeof(defaults) / sizeof(defaults[0]));
        for (const DefaultBinding &entry: defaults)
        {
            vstg::data::KeyBinding binding;
            binding.action = entry.action;
            binding.primary = entry.primary;
            binding.secondary = entry.secondary;
            binding.secondary = 0;
            bindings.push_back(binding);
        }
        return bindings;
    }
} // namespace vstg::designer
