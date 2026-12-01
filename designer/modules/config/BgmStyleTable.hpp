#pragma once

// =============================================================================
// BgmStyleTable — editor for GameConfig::bgmStyles.
//
// One card per BgmStyleRule: style id (editable combo with the calm/battle/
// boss/spell suggestions), track (combo over the project's Music AudioAssets),
// fade ticks, priority and requireFlag. Edits report the complete rule list
// through onChanged so the inspector persists it in the GameConfig document.
// =============================================================================

#include <QString>
#include <QStringList>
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

    class BgmStyleTable final : public QWidget
    {
    public:
        explicit BgmStyleTable(EditorContext &context, QWidget *parent = nullptr);

        void retranslate();

        void setRules(const std::vector<vstg::data::BgmStyleRule> &rules);

        [[nodiscard]] const std::vector<vstg::data::BgmStyleRule> &rules() const { return rules_; }

        std::function<void(const std::vector<vstg::data::BgmStyleRule> &)> onChanged;

    private:
        void rebuild();

        void emitChanged();

        void addRule();

        void removeRule(int index);

        void moveRule(int index, int delta);

        [[nodiscard]] QStringList musicTrackIds() const;

        [[nodiscard]] QString translateKey(const char *key, const char *fallback) const;

        EditorContext &context_;
        std::vector<vstg::data::BgmStyleRule> rules_;
        QScrollArea *scroll_{nullptr};
        QWidget *rowsHost_{nullptr};
        QVBoxLayout *rows_{nullptr};
        QPushButton *addButton_{nullptr};
        bool updating_{false};
    };
} // namespace vstg::designer
