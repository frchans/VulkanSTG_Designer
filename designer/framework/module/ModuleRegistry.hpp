#pragma once

// =============================================================================
// ModuleRegistry — static module registration and document routing.
//
// Modules are created eagerly at startup, initialized with the shared
// EditorContext and then activated one at a time by the main window. Each
// content document type has exactly one owning module, so clicking an asset in
// the project tree switches to the right editor.
// =============================================================================

#include <QList>
#include <QObject>
#include <QString>

#include <memory>

#include "framework/module/EditorModule.hpp"

namespace vstg::designer
{
    struct EditorContext;

    class ModuleRegistry : public QObject
    {
        Q_OBJECT

    public:
        explicit ModuleRegistry(QObject *parent = nullptr);

        ~ModuleRegistry() override;

        // Creates every built-in module. Must be called once after construction.
        void registerBuiltinModules();

        void addModule(std::unique_ptr<EditorModule> module);

        void initializeAll(EditorContext &context);

        void shutdownAll();

        [[nodiscard]] QList<EditorModule *> modules() const;

        [[nodiscard]] EditorModule *moduleById(const QString &id) const;

        [[nodiscard]] EditorModule *moduleForDocument(vstg::data::DocumentType type) const;

        // Routing: finds the owning module and asks it to open the document.
        bool openDocument(vstg::data::DocumentType type, const QString &id);

        [[nodiscard]] bool hasUnsavedChanges() const;

        bool saveAll(QString *error = nullptr) const;

        void retranslateAll();

        void setActiveModule(EditorModule *module);

        [[nodiscard]] EditorModule *activeModule() const { return active_; }

        signals:
        // A module was registered during startup (main window builds its switcher).


        void moduleAdded(EditorModule *module);

    private:
        friend class EditorContextFactory;
        struct Impl;
        std::unique_ptr<Impl> impl_;
        EditorModule *active_{nullptr};
    };
} // namespace vstg::designer
