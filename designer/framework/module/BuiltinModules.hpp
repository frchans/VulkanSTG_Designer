#pragma once

// Built-in module registration. Implemented in modules/BuiltinModules.cpp so the
// module list grows independently of the framework.

namespace vstg::designer
{
    class ModuleRegistry;

    void registerBuiltinModulesImpl(ModuleRegistry &registry);
} // namespace vstg::designer
