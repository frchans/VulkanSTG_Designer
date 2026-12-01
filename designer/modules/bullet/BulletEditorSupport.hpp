#pragma once

// =============================================================================
// Bullet Designer support: shared editor context, i18n binding and small value
// helpers used by every editor widget in designer/modules/bullet/.
//
//   * BulletUi      — binds widget texts to i18n keys and re-applies them on a
//                     language switch (module retranslate()).
//   * BulletEditorHost — the services an editor needs (project content, asset
//                     index, canvas, status callbacks) plus the "document was
//                     edited" callback that drives dirty state and preview
//                     refresh.
//   * value helpers — QColor <-> vstg::Color, reference combo population.
//
// Editors re-read their document through a std::function accessor handed in by
// BulletModule, so no editor ever holds a pointer into the ContentDatabase
// across structural changes.
// =============================================================================

#include <QColor>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>
#include <vector>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"

class QAction;
class QComboBox;
class QWidget;

namespace vstg::designer
{
    class CanvasManager;
    class LanguageManager;
    class ThemeManager;

    namespace bullet
    {
        // -----------------------------------------------------------------------------
        // BulletUi — i18n binding helper.
        //
        // Widgets are bound once at construction; retranslate() re-applies every bound
        // text. Binding before the first language switch also acts as the initial set,
        // so callers do not repeat the fallback strings in two places.
        // -----------------------------------------------------------------------------
        class BulletUi
        {
        public:
            explicit BulletUi(LanguageManager *i18n);

            [[nodiscard]] QString tr(const QString &key, const QString &fallback) const;

            // Binds a QLabel / QAbstractButton / QGroupBox caption.
            void bind(QWidget *widget, const QString &key, const QString &fallback);

            // Binds a tooltip.
            void bindTip(QWidget *widget, const QString &key, const QString &fallback);

            // Binds a QAction text.
            void bindAction(QAction *action, const QString &key, const QString &fallback);

            // Binds combo item texts; one key/fallback per entry, applied in order.
            void bindCombo(QComboBox *combo, const QStringList &keys, const QStringList &fallbacks);

            // Re-applies every bound text; safe to call any number of times.
            void retranslate();

            [[nodiscard]] LanguageManager *languageManager() const { return i18n_; }

        private:
            struct WidgetText
            {
                QPointer<QWidget> widget;
                QString key;
                QString fallback;
                bool tooltip{false};
            };

            struct ActionText
            {
                QPointer<QAction> action;
                QString key;
                QString fallback;
            };

            struct ComboText
            {
                QPointer<QComboBox> combo;
                QStringList keys;
                QStringList fallbacks;
            };

            LanguageManager *i18n_{nullptr};
            QVector<WidgetText> widgetTexts_;
            QVector<ActionText> actionTexts_;
            QVector<ComboText> combos_;
        };

        // -----------------------------------------------------------------------------
        // BulletEditorHost — services and callbacks shared by the module and its editors.
        // -----------------------------------------------------------------------------
        struct BulletEditorHost
        {
            LanguageManager *i18n{nullptr};
            Project *project{nullptr};
            AssetDatabase *assets{nullptr};
            CanvasManager *canvas{nullptr};
            ThemeManager *theme{nullptr};
            // Called after a widget wrote into the current document: mark dirty and
            // refresh the canvas preview.
            std::function<void()> documentEdited{};
            // Optional user feedback hooks.
            std::function<void(const QString &)> status{};
            std::function<void(const QString & title, const QString & message)> error{};

            [[nodiscard]] QString tr(const QString &key, const QString &fallback) const
            {
                return i18n != nullptr ? i18n->translate(key, fallback) : fallback;
            }

            [[nodiscard]] bool projectOpen() const { return project != nullptr && project->isOpen(); }

            [[nodiscard]] vstg::data::ContentDatabase *content() const
            {
                return projectOpen() ? &project->content() : nullptr;
            }

            void notifyEdited() const { if (documentEdited) documentEdited(); }
            void showStatus(const QString &message) const { if (status) status(message); }
            void showError(const QString &title, const QString &message) const { if (error) error(title, message); }
        };

        // -----------------------------------------------------------------------------
        // Helpers
        // -----------------------------------------------------------------------------

        // Fills a reference combo with document ids of `type` (empty id entry optional).
        // The display text is the localized document name; the item data is the id.
        void fillDocumentCombo(QComboBox *combo, vstg::data::DocumentType type,
                               const std::vector<std::string> &ids, const QString &currentId,
                               const BulletEditorHost &host, bool includeEmpty,
                               const QString &emptyLabel);

        // Fills a combo that is not content backed (enum names); item data is the index.
        void fillEnumCombo(QComboBox *combo, const QStringList &labels, int currentIndex);

        // Current document id stored in a reference combo (empty when none/none entry).
        [[nodiscard]] QString comboDocumentId(const QComboBox *combo);

        [[nodiscard]] QColor toQColor(const vstg::Color &color);

        [[nodiscard]] vstg::Color fromQColor(const QColor &color);

        // Comma separated list of ids that reference the document (usage hints).
        [[nodiscard]] QString usageSummary(const BulletEditorHost &host,
                                           vstg::data::DocumentType type, const QString &id);
    } // namespace bullet
} // namespace vstg::designer
