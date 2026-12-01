#pragma once

// =============================================================================
// FontsInspector — the in-game Fonts module's dock panel.
//
//   * action row: New Font / Import Font… / Delete,
//   * searchable font list,
//   * property grid for the selected FontSpec: localized name, family, file,
//     pixel size, weight, italic, pixelArt, lineHeight, letterSpacing, locale
//     coverage, usage tags, fallback font,
//   * assignment helper: which documents use the font, the current default UI
//     font, and a "Set as default UI font" command that updates GameConfig.
//
// The live specimen is rendered on the canvas by FontPreviewScene; project level
// commands (create/delete/import/default font) are emitted as signals and run by
// FontsModule so widgets never touch the filesystem directly.
// =============================================================================

#include <QString>
#include <QWidget>

#include <functional>

class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;

namespace vstg::data
{
    struct FontSpec;
    class ContentDatabase;
}

namespace vstg::designer
{
    struct EditorContext;
    class FontLocalizedTextEdit;
    class PropertyGrid;

    class FontsInspector final : public QWidget
    {
        Q_OBJECT

    public:
        explicit FontsInspector(EditorContext &context, QWidget *parent = nullptr);

        void retranslate();

        void refreshLibrary();

        void selectDocument(const QString &id);

        // File status of the current font, shown under the list (module supplied).
        void setFileStatus(const QString &status);

        [[nodiscard]] QString currentId() const { return currentId_; }

        signals:


        void documentSelected(const QString &id);

        void documentEdited(const QString &id);

        void createRequested();

        void importRequested();

        void deleteRequested();

        void setDefaultUiRequested();

    private:
        void buildUi();

        void rebuildInspector();

        void updateListLabels();

        void filterList(const QString &text);

        void handleSelection(QListWidgetItem *item);

        void applyEdit(const std::function<void(vstg::data::FontSpec &)> &mutator);

        [[nodiscard]] vstg::data::FontSpec *currentFont();

        [[nodiscard]] vstg::data::ContentDatabase *content();

        [[nodiscard]] QListWidgetItem *findItem(const QString &id) const;

        [[nodiscard]] QString translateKey(const char *key, const char *fallback) const;

        [[nodiscard]] QString weightLabel(int weight) const;

        EditorContext &context_;
        QPushButton *newButton_{nullptr};
        QPushButton *importButton_{nullptr};
        QPushButton *deleteButton_{nullptr};
        QLineEdit *search_{nullptr};
        QListWidget *list_{nullptr};
        PropertyGrid *grid_{nullptr};
        QLabel *fileStatus_{nullptr};
        QString currentId_{};
        bool updating_{false};
    };
} // namespace vstg::designer
