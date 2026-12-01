#pragma once

// =============================================================================
// PathActions — reusable "displayed path + open folder" widgets.
//
// The Designer shows project/engine/parent paths in several places (status bar,
// Settings, New Project). This helper keeps that interaction consistent:
//
//   * OpenFolderButton — a small flat folder-glyph tool button that reveals the
//     path in the operating system's file manager
//     (QDesktopServices::openUrl(QUrl::fromLocalFile(...))).
//   * PathLabel — an elided, clickable path label with an inline
//     OpenFolderButton, used where the path is display-only (status bar).
//   * createPathRow() — convenience factory for a PathLabel.
//
// All user-visible strings ("Open folder", the tooltip hint) are localized
// through LanguageManager and refreshed on localeChanged; with a null manager the
// widgets fall back to English. Empty paths disable the action instead of opening
// a random directory.
// =============================================================================

#include <QString>
#include <QToolButton>
#include <QWidget>

class QLabel;
class QResizeEvent;

namespace vstg::designer
{
    class LanguageManager;

    // Reveals `path` in the system file manager. A file path opens its containing
    // folder. Empty paths and non-existent files/folders are ignored.
    void openInFileManager(const QString &path);

    // Flat folder button that opens the path it was given.
    class OpenFolderButton final : public QToolButton
    {
        Q_OBJECT

    public:
        explicit OpenFolderButton(QWidget *parent = nullptr, LanguageManager *i18n = nullptr);

        void setPath(const QString &path);

        [[nodiscard]] QString path() const { return path_; }

        void setLanguageManager(LanguageManager *i18n);

        void retranslate();

    private:
        void updateState();

        QString path_;
        LanguageManager *i18n_{nullptr};
    };

    // Clickable, elided path label with an inline open-folder button.
    class PathLabel final : public QWidget
    {
        Q_OBJECT

    public:
        explicit PathLabel(QWidget *parent = nullptr, LanguageManager *i18n = nullptr);

        void setPath(const QString &path);

        [[nodiscard]] QString path() const { return path_; }

        // Text shown when no path is set (e.g. "No project open").
        void setEmptyText(const QString &text);

        void setLanguageManager(LanguageManager *i18n);

        void retranslate();

    protected:
        bool eventFilter(QObject *watched, QEvent *event) override;

        void resizeEvent(QResizeEvent *event) override;

    private:
        void updateLabel();

        QString path_;
        QString emptyText_;
        LanguageManager *i18n_{nullptr};
        QLabel *label_{nullptr};
        OpenFolderButton *openButton_{nullptr};
    };

    // Convenience factory used by panels that only need a display row.
    QWidget *createPathRow(const QString &path, QWidget *parent, LanguageManager *i18n);
} // namespace vstg::designer
