#pragma once

// =============================================================================
// AboutDialog — product, version and credits information.
//
// Shows the Designer/engine/toolchain versions (CMake compile definitions
// VSTG_DESIGNER_VERSION / VSTG_ENGINE_VERSION_STRING / optional
// VSTG_TOOLCHAIN_VERSION), the Qt runtime and build versions, platform
// information and the Vulkan canvas status. CanvasManager does not expose a
// renderer device query yet, so the device row honestly reports "n/a".
//
// The dialog is modal (call exec()) and null-safe: `canvas` may be nullptr when
// Vulkan could not be initialised. `i18n` and `settings` are optional; without
// them the dialog falls back to an internal English LanguageManager and does not
// persist its geometry.
// =============================================================================

#include <QDialog>

#include <memory>

class QLabel;

namespace vstg::designer
{
    class CanvasManager;
    class EditorSettings;
    class LanguageManager;

    namespace dialogs
    {
        class TranslationBinder;
    }

    class AboutDialog final : public QDialog
    {
        Q_OBJECT

    public:
        explicit AboutDialog(CanvasManager *canvas, QWidget *parent = nullptr,
                             LanguageManager *i18n = nullptr, EditorSettings *settings = nullptr);

        ~AboutDialog() override;

    private:
        void buildUi();

        void retranslateUi();

        void refreshValues();

        [[nodiscard]] QString designerVersionText() const;

        [[nodiscard]] QString engineVersionText() const;

        [[nodiscard]] QString toolchainVersionText() const;

        [[nodiscard]] QString qtVersionText() const;

        [[nodiscard]] QString platformText() const;

        [[nodiscard]] QString vulkanStatusText() const;

        [[nodiscard]] QString rendererDeviceText() const;

        CanvasManager *canvas_{nullptr};
        LanguageManager *i18n_{nullptr};
        std::unique_ptr<LanguageManager> ownedI18n_;
        EditorSettings *settings_{nullptr};
        std::unique_ptr<dialogs::TranslationBinder> binder_;

        QLabel *titleLabel_{nullptr};
        QLabel *subtitleLabel_{nullptr};
        QLabel *designerVersionValue_{nullptr};
        QLabel *engineVersionValue_{nullptr};
        QLabel *toolchainVersionValue_{nullptr};
        QLabel *qtVersionValue_{nullptr};
        QLabel *platformValue_{nullptr};
        QLabel *vulkanValue_{nullptr};
        QLabel *rendererValue_{nullptr};
        QLabel *licenseLabel_{nullptr};
        QLabel *creditsLabel_{nullptr};
    };
} // namespace vstg::designer
