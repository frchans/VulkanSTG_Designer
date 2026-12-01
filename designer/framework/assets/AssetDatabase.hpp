#pragma once

// =============================================================================
// AssetDatabase — the editor's index over a project's content.
//
// The engine ContentDatabase owns the actual documents; AssetDatabase derives a
// flat, categorized asset index for the project/asset browsers, computes display
// names in the active locale, scans imported binary assets (textures, audio,
// fonts) and answers reference queries ("what uses this background?").
// =============================================================================

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <vector>

#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    class Project;

    struct AssetEntry
    {
        vstg::data::DocumentType type{vstg::data::DocumentType::Stage};
        QString id{};
        QString name{};
        QString subtitle{};
    };

    class AssetDatabase : public QObject
    {
        Q_OBJECT

    public:
        explicit AssetDatabase(QObject *parent = nullptr);

        void setProject(Project *project);

        void rebuild();

        [[nodiscard]] Project *project() const { return project_; }

        [[nodiscard]] QList<AssetEntry> entries(vstg::data::DocumentType type) const;

        [[nodiscard]] QList<vstg::data::DocumentType> documentTypes() const;

        [[nodiscard]] QString displayName(vstg::data::DocumentType type, const QString &id,
                                          const QString &locale) const;

        // Binary assets discovered under Content/ (file names, content relative).
        [[nodiscard]] QStringList textures() const { return textures_; }
        [[nodiscard]] QStringList audioFiles() const { return audioFiles_; }
        [[nodiscard]] QStringList fontFiles() const { return fontFiles_; }

        // Human readable documents that reference `id` of `type`.
        [[nodiscard]] QStringList usagesOf(vstg::data::DocumentType type, const QString &id) const;

        [[nodiscard]] bool isReferenced(vstg::data::DocumentType type, const QString &id) const;

        // Suggested unique id for a new document of a type, e.g. "stage_02".
        [[nodiscard]] QString suggestNewId(vstg::data::DocumentType type) const;

        static QString typeTitleKey(vstg::data::DocumentType type);

        // English display name (catalog fallback) for UI strings.
        static QString typeEnglishName(vstg::data::DocumentType type);

        static QString typeIcon(vstg::data::DocumentType type);

        static bool isDocumentType(vstg::data::DocumentType type);

        signals:


        void rebuilt();

    private:
        void scanBinaryAssets();

        [[nodiscard]] QString localizedName(vstg::data::DocumentType type, const QString &id,
                                            const QString &locale) const;

        Project *project_{nullptr};
        QString locale_{QStringLiteral("en")};
        QStringList textures_;
        QStringList audioFiles_;
        QStringList fontFiles_;
    };
} // namespace vstg::designer
