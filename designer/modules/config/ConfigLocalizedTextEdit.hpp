#pragma once

// =============================================================================
// ConfigLocalizedTextEdit — five-locale editor for GameConfig::title and for
// ResolutionPreset::label (used inside the resolution preset label dialog).
//
// One line edit per content locale, labelled with each language's native name.
// setText() is silent so rebuilding the inspector never loops.
// =============================================================================

#include <array>
#include <functional>
#include <string>

#include <QWidget>

class QLineEdit;

namespace vstg::data
{
    struct LocalizedText;
}

namespace vstg::designer
{
    class ConfigLocalizedTextEdit : public QWidget
    {
    public:
        explicit ConfigLocalizedTextEdit(QWidget *parent = nullptr);

        void setText(const vstg::data::LocalizedText &text);

        std::function<void(const std::string & locale, const std::string & value)> onValueChanged;

    private:
        std::array<QLineEdit *, 5> edits_{};
    };
} // namespace vstg::designer
