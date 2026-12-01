#pragma once

// =============================================================================
// KeyBindingTable — editor for GameConfig::keyBindings.
//
// One row per binding: the gameplay action (combo of the eleven runtime actions
// shoot / bomb / focus / pause / up / down / left / right / skip / confirm /
// cancel) plus a primary and a secondary KeyCaptureButton. Add / remove rows and
// "Reset to defaults" restore the engine's canonical bindings. The complete list
// is reported through onChanged and persisted by the inspector.
// =============================================================================

#include <QString>
#include <QWidget>

#include <functional>
#include <vector>

#include "vstg/data/Types.hpp"

class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace vstg::designer
{
    struct EditorContext;

    class KeyBindingTable final : public QWidget
    {
    public:
        explicit KeyBindingTable(EditorContext &context, QWidget *parent = nullptr);

        void retranslate();

        void setBindings(const std::vector<vstg::data::KeyBinding> &bindings);

        [[nodiscard]] const std::vector<vstg::data::KeyBinding> &bindings() const { return bindings_; }

        std::function<void(const std::vector<vstg::data::KeyBinding> &)> onChanged;

        // Restores the canonical engine defaults (also used by the module action).
        void resetToDefaults();

    private:
        void rebuild();

        void emitChanged();

        void addBinding();

        void removeBinding(int index);

        [[nodiscard]] QString translateKey(const char *key, const char *fallback) const;

        EditorContext &context_;
        std::vector<vstg::data::KeyBinding> bindings_;
        QScrollArea *scroll_{nullptr};
        QWidget *rowsHost_{nullptr};
        QVBoxLayout *rows_{nullptr};
        QPushButton *addButton_{nullptr};
        QPushButton *resetButton_{nullptr};
        bool updating_{false};
    };
} // namespace vstg::designer
