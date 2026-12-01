#include "framework/documents/DocumentManager.hpp"

namespace vstg::designer
{
    DocumentManager::DocumentManager(QObject *parent) : QObject(parent) {}

    void DocumentManager::openDocument(vstg::data::DocumentType type, const QString &id,
                                       const QString &name, QObject *owner,
                                       std::function<bool(QString *)> save)
    {
        for (OpenDocument &document: documents_)
        {
            if (document.type == type && document.id == id)
            {
                document.name = name;
                document.owner = owner;
                document.save = std::move(save);
                emit documentsChanged();
                setActive(type, id);
                return;
            }
        }
        OpenDocument document;
        document.type = type;
        document.id = id;
        document.name = name;
        document.owner = owner;
        document.save = std::move(save);
        documents_.append(document);
        activeIndex_ = documents_.size() - 1;
        emit documentsChanged();
        emit activeDocumentChanged(type, id);
    }

    void DocumentManager::closeDocument(vstg::data::DocumentType type, const QString &id)
    {
        for (int index = 0; index < documents_.size(); ++index)
        {
            const OpenDocument &document = documents_.at(index);
            if (document.type != type || document.id != id) continue;
            documents_.removeAt(index);
            if (activeIndex_ == index)
            {
                activeIndex_ = documents_.isEmpty() ? -1 : qMin(index, documents_.size() - 1);
            } else if (activeIndex_ > index) { --activeIndex_; }
            emit documentsChanged();
            return;
        }
    }

    void DocumentManager::closeDocumentsOwnedBy(QObject *owner)
    {
        for (int index = documents_.size() - 1; index >= 0; --index)
        {
            if (documents_.at(index).owner == owner)
            {
                documents_.removeAt(index);
                if (activeIndex_ >= documents_.size()) activeIndex_ = documents_.size() - 1;
            }
        }
        emit documentsChanged();
    }

    void DocumentManager::closeAll()
    {
        documents_.clear();
        activeIndex_ = -1;
        emit documentsChanged();
    }

    const OpenDocument *DocumentManager::find(vstg::data::DocumentType type, const QString &id) const
    {
        for (const OpenDocument &document: documents_)
        {
            if (document.type == type && document.id == id) return &document;
        }
        return nullptr;
    }

    OpenDocument *DocumentManager::active()
    {
        if (activeIndex_ < 0 || activeIndex_ >= documents_.size()) return nullptr;
        return &documents_[activeIndex_];
    }

    const OpenDocument *DocumentManager::active() const
    {
        if (activeIndex_ < 0 || activeIndex_ >= documents_.size()) return nullptr;
        return &documents_.at(activeIndex_);
    }

    void DocumentManager::setActive(vstg::data::DocumentType type, const QString &id)
    {
        for (int index = 0; index < documents_.size(); ++index)
        {
            const OpenDocument &document = documents_.at(index);
            if (document.type == type && document.id == id)
            {
                if (activeIndex_ != index)
                {
                    activeIndex_ = index;
                    emit activeDocumentChanged(type, id);
                }
                return;
            }
        }
    }

    void DocumentManager::markDirty(vstg::data::DocumentType type, const QString &id, bool dirty)
    {
        for (OpenDocument &document: documents_)
        {
            if (document.type == type && document.id == id)
            {
                if (document.dirty != dirty)
                {
                    document.dirty = dirty;
                    emit documentDirtyChanged(type, id, dirty);
                    emit documentsChanged();
                }
                return;
            }
        }
    }

    void DocumentManager::renameDocument(vstg::data::DocumentType type, const QString &oldId,
                                         const QString &newId, const QString &newName)
    {
        for (OpenDocument &document: documents_)
        {
            if (document.type == type && document.id == oldId)
            {
                document.id = newId;
                document.name = newName;
                document.dirty = true;
                emit documentsChanged();
                return;
            }
        }
    }

    bool DocumentManager::hasUnsavedChanges() const
    {
        for (const OpenDocument &document: documents_) { if (document.dirty) return true; }
        return false;
    }

    bool DocumentManager::saveActiveDocument(QString *error)
    {
        OpenDocument *document = active();
        if (document == nullptr) { return true; }
        if (!document->save) { return true; }
        QString localError;
        if (!document->save(&localError))
        {
            if (error != nullptr) *error = localError;
            return false;
        }
        document->dirty = false;
        emit documentsChanged();
        return true;
    }

    bool DocumentManager::saveAll(QString *error)
    {
        for (OpenDocument &document: documents_)
        {
            if (!document.dirty || !document.save) continue;
            QString localError;
            if (!document.save(&localError))
            {
                if (error != nullptr) *error = localError;
                return false;
            }
            document.dirty = false;
        }
        emit documentsChanged();
        return true;
    }
} // namespace vstg::designer
