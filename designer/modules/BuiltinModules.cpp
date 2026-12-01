#include "framework/module/BuiltinModules.hpp"

#include "framework/module/ModuleRegistry.hpp"

#include "modules/audio/AudioModule.hpp"
#include "modules/background/BackgroundModule.hpp"
#include "modules/bullet/BulletModule.hpp"
#include "modules/danmaku/DanmakuModule.hpp"
#include "modules/screens/ScreensModule.hpp"
#include "modules/stage/StageModule.hpp"
#include "modules/story/StoryModule.hpp"

#include "modules/character/CharacterModule.hpp"
#include "modules/config/ConfigModule.hpp"
#include "modules/fonts/FontsModule.hpp"

namespace vstg::designer
{
    void registerBuiltinModulesImpl(ModuleRegistry &registry)
    {
        // Registration order is by EditorModule::order(); the list here mirrors the
        // toolbar order. Keeping it in one place means adding an editor never
        // touches the framework.
        if (auto module = createStageModule()) registry.addModule(std::move(module));
        if (auto module = createDanmakuModule()) registry.addModule(std::move(module));
        if (auto module = createBulletModule()) registry.addModule(std::move(module));
        if (auto module = createScreensModule()) registry.addModule(std::move(module));
        if (auto module = createStoryModule()) registry.addModule(std::move(module));
        if (auto module = createCharacterModule()) registry.addModule(std::move(module));
        if (auto module = createBackgroundModule()) registry.addModule(std::move(module));
        if (auto module = createAudioModule()) registry.addModule(std::move(module));
        if (auto module = createFontsModule()) registry.addModule(std::move(module));
        if (auto module = createConfigModule()) registry.addModule(std::move(module));
    }
} // namespace vstg::designer
