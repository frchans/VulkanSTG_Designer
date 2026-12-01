// StageValidation.cpp — reference validation for Stage documents.
//
// Kept separate from StageModule.cpp so the module lifecycle/editing code stays
// readable. Every missing background/music/pattern/dialogue/spell-card/story
// reference is collected here; the timeline paints those events with the theme
// warning colour and the inspector + status bar show the messages.

#include <QStringList>

#include <algorithm>
#include <cstddef>

#include "framework/i18n/LanguageManager.hpp"
#include "modules/stage/StageModule.hpp"
#include "modules/stage/StageSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    using vstg::data::ContentDatabase;
    using vstg::data::Stage;
    using vstg::data::StageEvent;
    using vstg::data::StageEventType;

    // =============================================================================
    // Validation
    // =============================================================================

    void StageModule::computeIssues()
    {
        issues_.clear();
        const ContentDatabase *db = content();
        const Stage *doc = stage();
        if (db == nullptr || doc == nullptr || i18n() == nullptr) { return; }
        const auto tr = [this](const char *key, const char *fallback)
        {
            return stageditor::tr(*i18n(), key, fallback);
        };
        const auto add = [this](int eventIndex, const QString &message)
        {
            issues_.append(StageReferenceIssue{eventIndex, message});
        };

        if (!doc->background.empty() && db->findBackground(doc->background) == nullptr)
        {
            add(-1, tr("stage.warning.missingBackground", "Missing background: %1")
                .arg(stageditor::qs(doc->background)));
        }
        if (!doc->music.empty() && db->findAudio(doc->music) == nullptr)
        {
            add(-1, tr("stage.warning.missingMusic", "Missing stage music: %1")
                .arg(stageditor::qs(doc->music)));
        }
        if (!doc->bossMusic.empty() && db->findAudio(doc->bossMusic) == nullptr)
        {
            add(-1, tr("stage.warning.missingBossMusic", "Missing boss music: %1")
                .arg(stageditor::qs(doc->bossMusic)));
        }
        if (!doc->storyScene.empty())
        {
            bool found = false;
            for (const std::string &storyId: db->storyIds())
            {
                const vstg::data::Story *story = db->findStory(storyId);
                if (story == nullptr) { continue; }
                for (const vstg::data::StoryScene &scene: story->scenes)
                {
                    if (scene.id == doc->storyScene)
                    {
                        found = true;
                        break;
                    }
                }
                if (found) { break; }
            }
            if (!found)
            {
                add(-1, tr("stage.warning.missingScene", "Missing story scene: %1")
                    .arg(stageditor::qs(doc->storyScene)));
            }
        }
        if (!doc->endingId.empty())
        {
            bool found = false;
            for (const std::string &storyId: db->storyIds())
            {
                const vstg::data::Story *story = db->findStory(storyId);
                if (story == nullptr) { continue; }
                for (const vstg::data::EndingSpec &ending: story->endings)
                {
                    if (ending.id == doc->endingId)
                    {
                        found = true;
                        break;
                    }
                }
                if (found) { break; }
            }
            if (!found)
            {
                add(-1, tr("stage.warning.missingEnding", "Missing ending: %1")
                    .arg(stageditor::qs(doc->endingId)));
            }
        }

        const auto checkAudio = [&](int index, const std::string &id, const char *key,
                                    const char *fallback)
        {
            if (!id.empty() && db->findAudio(id) == nullptr) { add(index, tr(key, fallback).arg(stageditor::qs(id))); }
        };

        for (int index = 0; index < static_cast<int>(doc->events.size()); ++index)
        {
            const StageEvent &event = doc->events[static_cast<std::size_t>(index)];
            switch (event.type)
            {
                case StageEventType::Wave:
                {
                    const vstg::data::WaveSpec &wave = event.wave;
                    if (!wave.pattern.empty() && db->findPattern(wave.pattern) == nullptr)
                    {
                        add(index, tr("stage.warning.missingPattern", "Missing pattern: %1")
                            .arg(stageditor::qs(wave.pattern)));
                    }
                    checkAudio(index, wave.music, "stage.warning.missingEventMusic",
                               "Missing event music: %1");
                    checkAudio(index, wave.sfx, "stage.warning.missingSfx", "Missing SFX: %1");
                    break;
                }
                case StageEventType::Boss:
                {
                    const vstg::data::BossSpec &boss = event.boss;
                    if (!boss.characterId.empty() && db->findCharacter(boss.characterId) == nullptr)
                    {
                        add(index, tr("stage.warning.missingCharacter", "Missing character: %1")
                            .arg(stageditor::qs(boss.characterId)));
                    }
                    if (!boss.dialogue.empty() && db->findDialogue(boss.dialogue) == nullptr)
                    {
                        add(index, tr("stage.warning.missingDialogue", "Missing dialogue: %1")
                            .arg(stageditor::qs(boss.dialogue)));
                    }
                    checkAudio(index, boss.music, "stage.warning.missingEventMusic",
                               "Missing event music: %1");
                    for (std::size_t phase = 0; phase < boss.phases.size(); ++phase)
                    {
                        const vstg::data::BossPhaseSpec &spec = boss.phases[phase];
                        const int number = static_cast<int>(phase) + 1;
                        if (!spec.pattern.empty() && db->findPattern(spec.pattern) == nullptr)
                        {
                            add(index,
                                tr("stage.warning.missingPhasePattern",
                                   "Boss phase %1: missing pattern %2")
                                .arg(number)
                                .arg(stageditor::qs(spec.pattern)));
                        }
                        if (!spec.spellCard.empty() && db->findSpellCard(spec.spellCard) == nullptr)
                        {
                            add(index,
                                tr("stage.warning.missingPhaseSpellCard",
                                   "Boss phase %1: missing spell card %2")
                                .arg(number)
                                .arg(stageditor::qs(spec.spellCard)));
                        }
                    }
                    break;
                }
                case StageEventType::Dialogue:
                    if (!event.dialogue.empty() && db->findDialogue(event.dialogue) == nullptr)
                    {
                        add(index, tr("stage.warning.missingDialogue", "Missing dialogue: %1")
                            .arg(stageditor::qs(event.dialogue)));
                    }
                    break;
                case StageEventType::SpellCard:
                    if (!event.spellCard.empty() && db->findSpellCard(event.spellCard) == nullptr)
                    {
                        add(index, tr("stage.warning.missingSpellCard", "Missing spell card: %1")
                            .arg(stageditor::qs(event.spellCard)));
                    }
                    break;
                case StageEventType::Music:
                    checkAudio(index, event.music, "stage.warning.missingEventMusic",
                               "Missing event music: %1");
                    break;
                case StageEventType::Effect:
                case StageEventType::Wait:
                case StageEventType::Clear:
                    break;
            }
        }
    }

    bool StageModule::eventHasIssue(int eventIndex) const
    {
        for (const StageReferenceIssue &issue: issues_) { if (issue.eventIndex == eventIndex) { return true; } }
        return false;
    }

    QStringList StageModule::eventIssueMessages(int eventIndex) const
    {
        QStringList messages;
        for (const StageReferenceIssue &issue: issues_)
        {
            if (issue.eventIndex == eventIndex) { messages.append(issue.message); }
        }
        return messages;
    }
} // namespace vstg::designer
