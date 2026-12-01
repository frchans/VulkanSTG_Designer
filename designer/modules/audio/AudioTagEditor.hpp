#pragma once

// =============================================================================
// AudioTagEditor — BGM style tag editor used by the Audio module inspector.
//
// Tags drive the runtime BGM style switching (see BgmStyleRule): an audio asset
// tagged "battle" can be picked when the game enters the battle style even when
// the GameConfig has no explicit rule for it. This widget edits the
// `AudioAsset::styleTags` list as a comma separated string and offers one-click
// suggestion toggles (calm / battle / boss / spell).
//
// The widget is callback driven (no signals) so it needs no moc, and
// setTags() never fires the callback (no feedback loops while rebuilding the
// inspector).
// =============================================================================

#include <QStringList>
#include <QWidget>

#include <functional>

class QHBoxLayout;
class QLabel;
class QLineEdit;

namespace vstg::designer
{
    class AudioTagEditor : public QWidget
    {
    public:
        explicit AudioTagEditor(QWidget *parent = nullptr);

        // Replaces the tag list without emitting the change callback.
        void setTags(const QStringList &tags);

        [[nodiscard]] QStringList tags() const;

        // Suggestions offered as toggle buttons. Defaults to calm/battle/boss/spell.
        void setSuggestions(const QStringList &suggestions);

        // Small caption in front of the suggestion buttons (caller translates it).
        void setSuggestionHint(const QString &hint);

        std::function<void(const QStringList &)> onTagsChanged;

    private:
        void pushTags(const QStringList &tags, bool notify);

        void refreshSuggestions();

        void toggleSuggestion(const QString &tag);

        QLineEdit *edit_{nullptr};
        QLabel *hintLabel_{nullptr};
        QWidget *suggestionRow_{nullptr};
        QHBoxLayout *suggestionLayout_{nullptr};
        QStringList suggestions_;
        bool updating_{false};
    };

    // Parses a comma separated tag string the way the editor stores it.
    [[nodiscard]] QStringList parseAudioTags(const QString &text);

    // Joins tags as ", " (empty for an empty list).
    [[nodiscard]] QString joinAudioTags(const QStringList &tags);
} // namespace vstg::designer
