#pragma once

// =============================================================================
// AudioInspector — the Audio module's dock panel.
//
// Layout (single dock, so the module is usable without a second panel):
//   * action row: New / Import… / Delete
//   * search box + library tree grouped by category (music / sfx / ambience /
//     voice), each entry labelled with its localized title,
//   * the property grid for the selected AudioAsset (localized title, file,
//     category, volume, loop, fades, loop region, BGM style tags, usages),
//   * audition controls (Play / Pause / Stop) plus a status line.
//
// The inspector owns the editing widgets only: project mutations that create or
// delete documents are requested through signals and executed by AudioModule,
// which also owns the engine AudioEngine used for auditions.
// =============================================================================

#include <QString>
#include <QWidget>

#include <functional>

class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace vstg::data
{
    struct AudioAsset;
    class ContentDatabase;
}

namespace vstg::designer
{
    struct EditorContext;
    class AudioLocalizedTextEdit;
    class AudioTagEditor;
    class PropertyGrid;

    class AudioInspector final : public QWidget
    {
        Q_OBJECT

    public:
        explicit AudioInspector(EditorContext &context, QWidget *parent = nullptr);

        // Rebuilds every user visible string (language switch).
        void retranslate();

        // Rebuilds the grouped library tree from the ContentDatabase. Keeps the
        // current selection when the document still exists.
        void refreshLibrary();

        // Selects a document and repopulates the inspector (does not emit).
        void selectDocument(const QString &id);

        // Audition feedback driven by AudioModule.
        void setPlaybackStatus(const QString &text);

        void setPlaying(bool playing, bool paused);

        [[nodiscard]] QString currentId() const { return currentId_; }

        signals:


        void documentSelected(const QString &id);

        void documentEdited(const QString &id);

        void playRequested();

        void pauseRequested();

        void stopRequested();

        void importRequested();

        void createRequested();

        void deleteRequested();

    private:
        void buildUi();

        void rebuildInspector();

        void updateTreeLabels();

        void filterTree(const QString &text);

        void handleTreeSelection(QTreeWidgetItem *item);

        void applyEdit(const std::function<void(vstg::data::AudioAsset &)> &mutator,
                       bool refreshTree);

        [[nodiscard]] QTreeWidgetItem *findItem(const QString &id) const;

        [[nodiscard]] vstg::data::AudioAsset *currentAsset();

        [[nodiscard]] vstg::data::ContentDatabase *content();

        [[nodiscard]] QString translateKey(const char *key, const char *fallback) const;

        EditorContext &context_;
        QPushButton *newButton_{nullptr};
        QPushButton *importButton_{nullptr};
        QPushButton *deleteButton_{nullptr};
        QLineEdit *search_{nullptr};
        QTreeWidget *tree_{nullptr};
        PropertyGrid *grid_{nullptr};
        QPushButton *playButton_{nullptr};
        QPushButton *pauseButton_{nullptr};
        QPushButton *stopButton_{nullptr};
        QLabel *statusLabel_{nullptr};
        QString currentId_{};
        bool updating_{false};
    };
} // namespace vstg::designer
