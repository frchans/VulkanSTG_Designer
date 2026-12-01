#pragma once

// =============================================================================
// MathMotionEditor — the Bullet Designer's math/LaTeX motion editor.
//
// The core authoring surface for user-defined bullet motion:
//   * two authoring modes per slot: plain expression and LaTeX (recognised and
//     lowered by designer/framework/mathexpr, never by a second parser),
//   * the six BulletMotion slots (speed / angle / accel / x / y / size),
//   * live validation with the exact parser error, a sampled curve plot, the
//     generated C++ expression and a click-to-insert reference panel,
//   * Apply / Revert against the ContentDatabase document + preset examples.
//
// The editor holds authoring buffers; nothing is written to the document until
// Apply, so half-typed expressions never corrupt content.
// =============================================================================

#include <QString>
#include <QWidget>

#include <array>
#include <functional>
#include <memory>

#include "vstg/data/Types.hpp"

class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTabWidget;

namespace vstg::designer::mathexpr
{
    class Expression;
} // namespace vstg::designer::mathexpr

namespace vstg::designer
{
    class ThemeManager;

    namespace bullet
    {
        struct BulletEditorHost;
        class BulletUi;
        class CurvePlot;
        class LocalizedTextEdit;

        class MathMotionEditor : public QWidget
        {
            Q_OBJECT

        public:
            using DocumentAccessor = std::function<vstg::data::BulletMotion*()>;

            MathMotionEditor(BulletEditorHost &host, DocumentAccessor document,
                             QWidget *parent = nullptr);

            ~MathMotionEditor() override;

            // Reloads every slot from the current document (discards authoring buffers).
            void loadDocument();

            void retranslate();

            // Runs mathexpr::selfTest() and reports the result.
            void runSelfTest();

            // Fills the authoring buffers from one of the built-in example presets.
            void loadPreset(int index);

            signals:
            // A document field changed outside the Apply/Revert cycle (name/kind).


            void documentChanged();

        private:
            enum SlotIndex : int { SlotSpeed = 0, SlotAngle, SlotAccel, SlotX, SlotY, SlotSize, SlotCount };

            struct SlotBuffer
            {
                QString text{};
                bool latex{false};
            };

            void buildUi();

            void refreshFromDocument();

            void storeActiveSlot();

            void loadActiveSlot();

            void onSlotChanged(int index);

            void onModeChanged(int index);

            void onTextChanged();

            void updateValidation();

            void updateOutputs();

            void samplePlot(const mathexpr::Expression &expression);

            void apply();

            void revert();

            void insertReference(const QString &text, bool opensCall);

            void rebuildReferencePanel();

            [[nodiscard]] QString slotLabel(int index) const;

            [[nodiscard]] int sampledTicks() const;

            BulletEditorHost *host_{nullptr};
            DocumentAccessor document_{};
            std::unique_ptr<BulletUi> ui_;

            std::array<SlotBuffer, SlotCount> slots_{};
            int activeSlot_{SlotSpeed};

            LocalizedTextEdit *nameEdit_{nullptr};
            QComboBox *kindCombo_{nullptr};
            QLabel *idLabel_{nullptr};
            QLabel *usageLabel_{nullptr};
            QComboBox *slotCombo_{nullptr};
            QComboBox *modeCombo_{nullptr};
            QComboBox *presetCombo_{nullptr};
            QPushButton *presetButton_{nullptr};
            QPlainTextEdit *editor_{nullptr};
            QLabel *statusLabel_{nullptr};
            QTabWidget *referenceTabs_{nullptr};
            QPlainTextEdit *cppOutput_{nullptr};
            CurvePlot *plot_{nullptr};
            QSpinBox *ticksSpin_{nullptr};
            QPushButton *applyButton_{nullptr};
            QPushButton *revertButton_{nullptr};
            QPushButton *selfTestButton_{nullptr};
            QLabel *hintLabel_{nullptr};
            ThemeManager *theme_{nullptr};

            bool valid_{false};
            QString errorText_{};
            QString loweredText_{};
            QString cppText_{};
            QString liveStatusPrefix_{};
        };
    } // namespace bullet
} // namespace vstg::designer
