#pragma once

// =============================================================================
// DocumentManager — open-document tracking for the whole Designer.
//
// Modules edit one content document at a time but the Manager keeps the global
// view: which documents are open, which is active, which are dirty, and how to
// save them (File > Save / Save All, close confirmation, recent assets).
// The engine ContentDatabase remains the single source of truth for data.
// =============================================================================

#include <QList>
#include <QObject>
#include <QString>

#include <functional>

#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    struct OpenDocument
    {
        vstg::data::DocumentType type{vstg::data::DocumentType::Stage};
        QString id{};
        QString name{};
        QObject *owner{nullptr};
        bool dirty{false};
        std::function<bool(QString *)> save{};
    };

    class DocumentManager : public QObject
    {
        Q_OBJECT

    public:
        explicit DocumentManager(QObject *parent = nullptr);

        void openDocument(vstg::data::DocumentType type, const QString &id, const QString &name,
                          QObject *owner, std::function<bool(QString *)> save);

        void closeDocument(vstg::data::DocumentType type, const QString &id);

        void closeDocumentsOwnedBy(QObject *owner);

        void closeAll();

        [[nodiscard]] QList<OpenDocument> documents() const { return documents_; }

        [[nodiscard]] const OpenDocument *find(vstg::data::DocumentType type, const QString &id) const;

        [[nodiscard]] OpenDocument *active();

        [[nodiscard]] const OpenDocument *active() const;

        void setActive(vstg::data::DocumentType type, const QString &id);

        void markDirty(vstg::data::DocumentType type, const QString &id, bool dirty = true);

        void renameDocument(vstg::data::DocumentType type, const QString &oldId, const QString &newId,
                            const QString &newName);

        [[nodiscard]] bool hasUnsavedChanges() const;

        bool saveActiveDocument(QString *error = nullptr);

        bool saveAll(QString *error = nullptr);

        signals:


        void documentsChanged();

        void activeDocumentChanged(vstg::data::DocumentType type, const QString &id);

        void documentDirtyChanged(vstg::data::DocumentType type, const QString &id, bool dirty);

    private:
        QList<OpenDocument> documents_;
        int activeIndex_{-1};
    };
} // namespace vstg::designer
