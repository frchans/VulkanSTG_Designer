// StageContentQuery.cpp — content-id lists and localized display names used by
// the Stage inspector (background/music/pattern/dialogue/spell-card pickers).

#include <QStringList>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "modules/stage/StageModule.hpp"
#include "modules/stage/StageSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    namespace
    {
        [[nodiscard]] QString localizedOrId(const vstg::data::LocalizedText &text, const QString &id,
                                            const LanguageManager &i18n)
        {
            const QString resolved = stageditor::qs(text.resolve(i18n.locale().toStdString()));
            return resolved.isEmpty() ? id : resolved;
        }
    } // namespace

    using vstg::data::ContentDatabase;

    // =============================================================================
    // Content lists used by the inspector
    // =============================================================================

    QStringList StageModule::patternIds() const
    {
        const ContentDatabase *db = content();
        QStringList ids;
        if (db != nullptr) { for (const std::string &id: db->patternIds()) { ids.append(stageditor::qs(id)); } }
        return ids;
    }

    QStringList StageModule::dialogueIds() const
    {
        const ContentDatabase *db = content();
        QStringList ids;
        if (db != nullptr) { for (const std::string &id: db->dialogueIds()) { ids.append(stageditor::qs(id)); } }
        return ids;
    }

    QStringList StageModule::spellCardIds() const
    {
        const ContentDatabase *db = content();
        QStringList ids;
        if (db != nullptr) { for (const std::string &id: db->spellCardIds()) { ids.append(stageditor::qs(id)); } }
        return ids;
    }

    QStringList StageModule::audioIds(bool musicOnly) const
    {
        const ContentDatabase *db = content();
        QStringList ids;
        if (db == nullptr) { return ids; }
        for (const std::string &id: db->audioIds())
        {
            if (musicOnly)
            {
                const vstg::data::AudioAsset *audio = db->findAudio(id);
                if (audio == nullptr || audio->category != vstg::data::AudioCategory::Music) { continue; }
            }
            ids.append(stageditor::qs(id));
        }
        return ids;
    }

    QStringList StageModule::characterIds() const
    {
        const ContentDatabase *db = content();
        QStringList ids;
        if (db != nullptr) { for (const std::string &id: db->characterIds()) { ids.append(stageditor::qs(id)); } }
        return ids;
    }

    QStringList StageModule::textureIds() const
    {
        if (context().assets == nullptr) { return {}; }
        return context().assets->textures();
    }

    QString StageModule::localizedPatternName(const QString &id) const
    {
        const ContentDatabase *db = content();
        if (db == nullptr || id.isEmpty()) { return id; }
        const vstg::data::DanmakuPattern *pattern = db->findPattern(id.toStdString());
        return pattern == nullptr ? id : localizedOrId(pattern->name, id, *i18n());
    }

    QString StageModule::localizedDialogueName(const QString &id) const
    {
        const ContentDatabase *db = content();
        if (db == nullptr || id.isEmpty()) { return id; }
        const vstg::data::Dialogue *dialogue = db->findDialogue(id.toStdString());
        return dialogue == nullptr ? id : localizedOrId(dialogue->name, id, *i18n());
    }

    QString StageModule::localizedSpellCardName(const QString &id) const
    {
        const ContentDatabase *db = content();
        if (db == nullptr || id.isEmpty()) { return id; }
        const vstg::data::SpellCard *spellCard = db->findSpellCard(id.toStdString());
        return spellCard == nullptr ? id : localizedOrId(spellCard->name, id, *i18n());
    }

    QString StageModule::localizedAudioName(const QString &id) const
    {
        const ContentDatabase *db = content();
        if (db == nullptr || id.isEmpty()) { return id; }
        const vstg::data::AudioAsset *audio = db->findAudio(id.toStdString());
        return audio == nullptr ? id : localizedOrId(audio->title, id, *i18n());
    }

    QString StageModule::localizedCharacterName(const QString &id) const
    {
        const ContentDatabase *db = content();
        if (db == nullptr || id.isEmpty()) { return id; }
        const vstg::data::Character *character = db->findCharacter(id.toStdString());
        return character == nullptr ? id : localizedOrId(character->name, id, *i18n());
    }

    QString StageModule::localizedBackgroundName(const QString &id) const
    {
        const ContentDatabase *db = content();
        if (db == nullptr || id.isEmpty()) { return id; }
        const vstg::data::Background *background = db->findBackground(id.toStdString());
        return background == nullptr ? id : localizedOrId(background->name, id, *i18n());
    }
} // namespace vstg::designer
