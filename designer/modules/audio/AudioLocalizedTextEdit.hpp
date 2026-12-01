#pragma once

// =============================================================================
// AudioLocalizedTextEdit — five-locale editor for AudioAsset::title.
//
// The content model stores every user visible string as a LocalizedText keyed by
// locale code (en, zh-CN, zh-TW, ja, ko). This widget shows one line edit per
// locale (labelled with each language's native name) and reports edits through a
// callback; setText() never fires it, so rebuilding an inspector is loop free.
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
    class AudioLocalizedTextEdit : public QWidget
    {
    public:
        explicit AudioLocalizedTextEdit(QWidget *parent = nullptr);

        // Fills the editors from a LocalizedText without reporting a change.
        void setText(const vstg::data::LocalizedText &text);

        std::function<void(const std::string & locale, const std::string & value)> onValueChanged;
        // Called after an edit so the module can refresh the library display names.
        std::function<void()> onEdited;

    private:
        std::array<QLineEdit *, 5> edits_{};
    };
} // namespace vstg::designer
