#include "framework/module/ModuleRegistry.hpp"

#include <algorithm>

#include "framework/canvas/CanvasManager.hpp"
#include "framework/module/BuiltinModules.hpp"

namespace vstg::designer
{
    struct ModuleRegistry::Impl
    {
        std::vector<std::unique_ptr<EditorModule> > modules;
        EditorContext *context{nullptr};
    };

    ModuleRegistry::ModuleRegistry(QObject *parent) : QObject(parent), impl_(std::make_unique<Impl>()) {}

    ModuleRegistry::~ModuleRegistry() = default;

    void ModuleRegistry::addModule(std::unique_ptr<EditorModule> module)
    {
        if (!module) { return; }
        EditorModule *raw = module.get();
        impl_->modules.push_back(std::move(module));
        emit moduleAdded(raw);
    }

    void ModuleRegistry::registerBuiltinModules()
    {
        if (!impl_->modules.empty()) { return; }
        registerBuiltinModulesImpl(*this);
    }

    void ModuleRegistry::initializeAll(EditorContext &context)
    {
        impl_->context = &context;
        std::sort(impl_->modules.begin(), impl_->modules.end(),
                  [](const std::unique_ptr<EditorModule> &a, const std::unique_ptr<EditorModule> &b)
                  {
                      if (a->order() != b->order()) return a->order() < b->order();
                      return a->id() < b->id();
                  });
        for (const std::unique_ptr<EditorModule> &module: impl_->modules)
        {
            module->context_ = &context;
            module->initialize(context);
        }
    }

    void ModuleRegistry::shutdownAll()
    {
        for (const std::unique_ptr<EditorModule> &module: impl_->modules)
        {
            module->shutdown();
            module->context_ = nullptr;
        }
        impl_->modules.clear();
        active_ = nullptr;
    }

    QList<EditorModule *> ModuleRegistry::modules() const
    {
        QList<EditorModule *> result;
        result.reserve(static_cast<int>(impl_->modules.size()));
        for (const std::unique_ptr<EditorModule> &module: impl_->modules) { result.append(module.get()); }
        return result;
    }

    EditorModule *ModuleRegistry::moduleById(const QString &id) const
    {
        for (const std::unique_ptr<EditorModule> &module: impl_->modules)
        {
            if (module->id() == id) return module.get();
        }
        return nullptr;
    }

    EditorModule *ModuleRegistry::moduleForDocument(vstg::data::DocumentType type) const
    {
        for (const std::unique_ptr<EditorModule> &module: impl_->modules)
        {
            if (module->documentTypes().contains(type)) return module.get();
        }
        return nullptr;
    }

    bool ModuleRegistry::openDocument(vstg::data::DocumentType type, const QString &id)
    {
        EditorModule *module = moduleForDocument(type);
        if (module == nullptr) { return false; }
        return module->openDocument(type, id);
    }

    bool ModuleRegistry::hasUnsavedChanges() const
    {
        for (const std::unique_ptr<EditorModule> &module: impl_->modules)
        {
            if (module->hasUnsavedChanges()) return true;
        }
        return false;
    }

    bool ModuleRegistry::saveAll(QString *error) const
    {
        for (const std::unique_ptr<EditorModule> &module: impl_->modules)
        {
            if (!module->saveCurrentDocument(error)) { return false; }
        }
        return true;
    }

    void ModuleRegistry::retranslateAll()
    {
        for (const std::unique_ptr<EditorModule> &module: impl_->modules) { module->retranslate(); }
    }

    void ModuleRegistry::setActiveModule(EditorModule *module) { active_ = module; }
} // namespace vstg::designer
