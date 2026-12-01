#pragma once

// =============================================================================
// BackgroundInspector — the Background module's dock panel.
//
//   * action row: New Background / Delete,
//   * searchable background library,
//   * property grid for the selected Background: localized name, top/bottom
//     colours, star count/speed/colour, and the ordered scroll-layer list with a
//     per-layer editor (texture, scroll, repeat, alpha, tint, scale, offset),
//   * "Used by" assignment list (stages, screens, stories, endings) so creators
//     can see the impact of an edit before changing a shared background.
//
// Edits mutate the open project's ContentDatabase document and mark it dirty;
// project level commands (create/delete) are emitted as signals and executed by
// BackgroundModule so widgets never touch the filesystem directly.
// =============================================================================

#include <QString>
#include <QWidget>

#include <functional>

class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;

namespace vstg::data
{
    struct Background;
    class ContentDatabase;
}

namespace vstg::designer
{
    struct EditorContext;
    class PropertyGrid;

    class BackgroundInspector final : public QWidget
    {
        Q_OBJECT

    public:
        explicit BackgroundInspector(EditorContext &context, QWidget *parent = nullptr);

        void retranslate();

        void refreshLibrary();

        void selectDocument(const QString &id);

        [[nodiscard]] QString currentId() const { return currentId_; }

        signals:

        void documentSelected(const QString &id);

        void documentEdited(const QString &id);

        void createRequested();

        void deleteRequested();

    private:
        void buildUi();

        void rebuildInspector();

        void updateListLabels();

        void filterList(const QString &text);

        void handleSelection(QListWidgetItem *item);

        void applyEdit(const std::function<void(vstg::data::Background &)> &mutator);

        void addLayer();

        void removeLayer();

        [[nodiscard]] vstg::data::Background *currentBackground();

        [[nodiscard]] vstg::data::ContentDatabase *content();

        [[nodiscard]] QListWidgetItem *findItem(const QString &id) const;

        [[nodiscard]] QString translateKey(const char *key, const char *fallback) const;

        EditorContext &context_;
        QPushButton *newButton_{nullptr};
        QPushButton *deleteButton_{nullptr};
        QLineEdit *search_{nullptr};
        QListWidget *list_{nullptr};
        PropertyGrid *grid_{nullptr};
        QString currentId_{};
        int layerIndex_{0};
        bool updating_{false};
    };
} // namespace vstg::designer
