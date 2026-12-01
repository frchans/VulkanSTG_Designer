#pragma once

// =============================================================================
// ResolutionTestDialog — resolution / scaling simulation panel for the canvas.
//
// Lets the creator try the authored logical playfield against common target
// resolutions (960x720, 1280x720, 1920x1080, 800x600, 1024x768 or a custom
// width/height), choose the scaling mode (letterbox, stretch, integer) and see
// the current device pixel ratio plus the resulting framebuffer size. Apply
// pushes the selection to CanvasManager (setLogicalResolution + setScaling) and
// stores it in the editor preferences; Capture Screenshot saves the current
// canvas frame as a PNG through QFileDialog.
//
// This only simulates the canvas presentation: the project content and its
// authored resolution are not modified. The dialog is modal and remembers its
// geometry in EditorSettings module state "resolutionTest" when `settings` is
// supplied.
// =============================================================================

#include <QDialog>

#include <memory>

class QLabel;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QTableWidget;

namespace vstg::designer
{
    class CanvasManager;
    class EditorSettings;
    class LanguageManager;

    namespace dialogs
    {
        class TranslationBinder;
    }

    class ResolutionTestDialog final : public QDialog
    {
        Q_OBJECT

    public:
        ResolutionTestDialog(CanvasManager &canvas, LanguageManager &i18n, QWidget *parent = nullptr,
                             EditorSettings *settings = nullptr);

        ~ResolutionTestDialog() override;

    private:
        void buildUi();

        void retranslateUi();

        void loadFromSettings();

        void onSelectionChanged();

        void onCustomSizeChanged();

        void onApply();

        void onCaptureScreenshot();

        void updateDpiInfo();

        void updateAvailability();

        void showFeedback(const QString &message, bool error);

        void selectPresetForSize(int width, int height);

        [[nodiscard]] int selectedWidth() const;

        [[nodiscard]] int selectedHeight() const;

        [[nodiscard]] QString scalingSetting() const;

        CanvasManager &canvas_;
        LanguageManager &i18n_;
        EditorSettings *settings_{nullptr};
        std::unique_ptr<dialogs::TranslationBinder> binder_;

        QTableWidget *presetsTable_{nullptr};
        QSpinBox *customWidthSpin_{nullptr};
        QSpinBox *customHeightSpin_{nullptr};
        QRadioButton *letterboxRadio_{nullptr};
        QRadioButton *stretchRadio_{nullptr};
        QRadioButton *integerRadio_{nullptr};
        QLabel *dpiInfoLabel_{nullptr};
        QLabel *feedbackLabel_{nullptr};
        QPushButton *applyButton_{nullptr};
        QPushButton *captureButton_{nullptr};
        bool loading_{false};
    };
} // namespace vstg::designer
