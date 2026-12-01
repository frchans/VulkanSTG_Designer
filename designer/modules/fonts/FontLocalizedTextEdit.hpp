#pragma once

// =============================================================================
// FontLocalizedTextEdit — five-locale editor for FontSpec::name.
//
// One line edit per content locale, labelled with each language's native name.
// setText() never fires the change callback, so rebuilding the inspector does
// not loop back into the document.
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
    class FontLocalizedTextEdit : public QWidget
    {
    public:
        explicit FontLocalizedTextEdit(QWidget *parent = nullptr);

        // Fills the editors from a LocalizedText without reporting a change.
        void setText(const vstg::data::LocalizedText &text);

        std::function<void(const std::string & locale, const std::string & value)> onValueChanged;

    private:
        std::array<QLineEdit *, 5> edits_{};
    };
} // namespace vstg::designer
