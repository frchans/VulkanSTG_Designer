#include "modules/config/ScreenLayoutEditor.hpp"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPaintEvent>
#include <QPushButton>
#include <QSpinBox>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <string>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "framework/project/Project.hpp"
#include "framework/widgets/PropertyGrid.hpp"
#include "modules/config/ConfigLocalizedTextEdit.hpp"
#include "modules/config/ConfigSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::GameScreenLayout;
        using vstg::data::ScreenLayoutRect;

        const char *const kPresetIds[] = {
            "full_canvas", "touhou_classic", "touhou_wide", "pc98_classic",
            "custom"
        };

        QColor toQColor(const vstg::Color &color)
        {
            const auto channel = [](float value)
            {
                return std::clamp(static_cast<int>(std::lround(value * 255.0f)), 0, 255);
            };
            return QColor(channel(color.r), channel(color.g), channel(color.b), channel(color.a));
        }

        vstg::Color toColor(const QColor &color)
        {
            return vstg::Color{
                static_cast<float>(color.redF()), static_cast<float>(color.greenF()),
                static_cast<float>(color.blueF()), static_cast<float>(color.alphaF())
            };
        }

        bool sameRect(const ScreenLayoutRect &a, const ScreenLayoutRect &b)
        {
            return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
        }

        bool sameGeometry(const GameScreenLayout &a, const GameScreenLayout &b)
        {
            if (!sameRect(a.playfield, b.playfield)) { return false; }
            if (a.sidebarVisible != b.sidebarVisible) { return false; }
            if (a.sidebarVisible && !sameRect(a.sidebar, b.sidebar)) { return false; }
            return true;
        }
    } // namespace

    // =============================================================================
    // LayoutPresetButton — illustrated preset swatch.
    // =============================================================================

    class LayoutPresetButton final : public QAbstractButton
    {
    public:
        explicit LayoutPresetButton(QWidget *parent = nullptr) : QAbstractButton(parent)
        {
            setCheckable(true);
            setCursor(Qt::PointingHandCursor);
            setMinimumSize(104, 92);
            setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        }

        void setPreset(const GameScreenLayout &layout, const QString &title, const QString &detail,
                       bool custom)
        {
            preview_ = layout;
            title_ = title;
            detail_ = detail;
            custom_ = custom;
            setToolTip(detail.isEmpty() ? title : QStringLiteral("%1\n%2").arg(title, detail));
            update();
        }

        [[nodiscard]] QSize sizeHint() const override { return QSize(112, 92); }
        [[nodiscard]] QSize minimumSizeHint() const override { return QSize(96, 86); }

    protected:
        void paintEvent(QPaintEvent *event) override
        {
            Q_UNUSED(event);
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing, true);

            const QRectF frame = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
            const QColor highlight = palette().color(QPalette::Highlight);
            QColor border = palette().color(QPalette::Mid);
            border.setAlpha(160);
            if (isChecked()) { border = highlight; }
            QColor background = palette().color(QPalette::Base);
            background = isChecked() ? background.lighter(118) : background.darker(108);
            painter.setPen(QPen(border, isChecked() ? 2.0 : 1.0));
            painter.setBrush(background);
            painter.drawRoundedRect(frame, 5.0, 5.0);

            // Diagram area: fit the preset's canvas into the upper part of the button.
            const QRectF diagram = frame.adjusted(7.0, 7.0, -7.0, -30.0);
            const vstg::data::ScreenLayoutMetrics metrics = vstg::data::layoutMetrics(preview_);
            const double scale = std::min(diagram.width() / std::max(1, metrics.canvasWidth),
                                          diagram.height() / std::max(1, metrics.canvasHeight));
            const double canvasW = metrics.canvasWidth * scale;
            const double canvasH = metrics.canvasHeight * scale;
            const QRectF canvasRect(diagram.center().x() - canvasW * 0.5,
                                    diagram.center().y() - canvasH * 0.5, canvasW, canvasH);
            painter.setPen(QPen(border, 1.0, custom_ ? Qt::DashLine : Qt::SolidLine));
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(canvasRect);

            if (custom_)
            {
                painter.setPen(palette().color(QPalette::Mid));
                painter.drawText(canvasRect, Qt::AlignCenter, QStringLiteral("?"));
            } else
            {
                const auto mapped = [&](const QRectF &rect)
                {
                    return QRectF(canvasRect.x() + rect.x() * scale,
                                  canvasRect.y() + rect.y() * scale, rect.width() * scale,
                                  rect.height() * scale);
                };
                QColor playfieldColor = highlight;
                playfieldColor.setAlpha(90);
                painter.setPen(QPen(border, 0.75));
                painter.setBrush(playfieldColor);
                painter.drawRect(mapped(QRectF(static_cast<qreal>(preview_.playfield.x),
                                               static_cast<qreal>(preview_.playfield.y),
                                               static_cast<qreal>(preview_.playfield.width),
                                               static_cast<qreal>(preview_.playfield.height))));
                if (preview_.sidebarVisible)
                {
                    QColor sidebarColor = toQColor(preview_.sidebarColor);
                    if (sidebarColor.value() < 90)
                    {
                        // Authored sidebar colours are often near-black; lift them so
                        // the preset swatch stays readable on the dark theme.
                        sidebarColor = palette().color(QPalette::Mid).lighter(165);
                    }
                    sidebarColor.setAlpha(235);
                    painter.setBrush(sidebarColor);
                    painter.drawRect(mapped(QRectF(static_cast<qreal>(preview_.sidebar.x),
                                                   static_cast<qreal>(preview_.sidebar.y),
                                                   static_cast<qreal>(preview_.sidebar.width),
                                                   static_cast<qreal>(preview_.sidebar.height))));
                }
            }

            QFont titleFont = font();
            titleFont.setPointSizeF(std::max(7.5, titleFont.pointSizeF() - 1.0));
            titleFont.setBold(isChecked());
            painter.setFont(titleFont);
            painter.setPen(palette().color(QPalette::WindowText));
            const QRectF titleRect(frame.left() + 5.0, frame.bottom() - 27.0, frame.width() - 10.0,
                                   14.0);
            painter.drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter,
                             QFontMetrics(titleFont).elidedText(title_, Qt::ElideRight,
                                                                static_cast<int>(titleRect.width())));
            QFont detailFont = font();
            detailFont.setPointSizeF(std::max(6.5, detailFont.pointSizeF() - 2.0));
            painter.setFont(detailFont);
            QColor detailColor = palette().color(QPalette::WindowText);
            detailColor.setAlpha(165);
            painter.setPen(detailColor);
            painter.drawText(QRectF(frame.left() + 5.0, frame.bottom() - 14.0, frame.width() - 10.0,
                                    12.0),
                             Qt::AlignLeft | Qt::AlignVCenter,
                             QFontMetrics(detailFont).elidedText(
                                 detail_, Qt::ElideRight, static_cast<int>(frame.width() - 10.0)));
        }

    private:
        GameScreenLayout preview_{};
        QString title_{};
        QString detail_{};
        bool custom_{false};
    };

    // =============================================================================
    // ScreenLayoutEditor
    // =============================================================================

    ScreenLayoutEditor::ScreenLayoutEditor(EditorContext &context, QWidget *parent)
        : QWidget(parent), context_(context)
    {
        setObjectName(QStringLiteral("screenLayoutEditor"));
        buildUi();
        rebuild();
    }

    QString ScreenLayoutEditor::translateKey(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (context_.i18n == nullptr) { return english; }
        return context_.i18n->translate(QString::fromUtf8(key), english);
    }

    QString ScreenLayoutEditor::presetIdForIndex(int index) const
    {
        if (index < 0 || index >= PresetCount) { return QString::fromUtf8(kPresetIds[PresetCustom]); }
        return QString::fromUtf8(kPresetIds[index]);
    }

    QString ScreenLayoutEditor::presetLabel(const QString &presetId) const
    {
        if (presetId == QStringLiteral("full_canvas"))
        {
            return translateKey("config.layout.preset.fullCanvas", "Full canvas");
        }
        if (presetId == QStringLiteral("touhou_classic"))
        {
            return translateKey("config.layout.preset.touhouClassic", "Touhou classic");
        }
        if (presetId == QStringLiteral("touhou_wide"))
        {
            return translateKey("config.layout.preset.touhouWide", "Touhou wide");
        }
        if (presetId == QStringLiteral("pc98_classic"))
        {
            return translateKey("config.layout.preset.pc98Classic", "PC-98 classic");
        }
        return translateKey("config.layout.preset.custom", "Custom");
    }

    QString ScreenLayoutEditor::presetDetail(const QString &presetId) const
    {
        GameScreenLayout geometry = layout_;
        if (presetId != QStringLiteral("custom"))
        {
            vstg::data::applyScreenLayoutPreset(geometry, presetId.toStdString());
        }
        const vstg::data::ScreenLayoutMetrics metrics = vstg::data::layoutMetrics(geometry);
        if (presetId == QStringLiteral("custom"))
        {
            return translateKey("config.layout.preset.customDetail", "user geometry · %1 × %2")
                    .arg(metrics.canvasWidth)
                    .arg(metrics.canvasHeight);
        }
        return translateKey("config.layout.preset.detail", "%1 × %2 canvas")
                .arg(metrics.canvasWidth)
                .arg(metrics.canvasHeight);
    }

    int ScreenLayoutEditor::effectivePresetIndex() const
    {
        const GameScreenLayout &current = layout_;
        for (int index = 0; index < PresetCustom; ++index)
        {
            GameScreenLayout candidate = current;
            vstg::data::applyScreenLayoutPreset(candidate, kPresetIds[index]);
            if (sameGeometry(candidate, current)) { return index; }
        }
        return PresetCustom;
    }

    void ScreenLayoutEditor::buildUi()
    {
        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(6);

        auto *presetsHost = new QWidget(this);
        auto *presets = new QGridLayout(presetsHost);
        presets->setContentsMargins(0, 0, 0, 0);
        presets->setSpacing(4);
        auto *group = new QButtonGroup(this);
        group->setExclusive(true);
        for (int index = 0; index < PresetCount; ++index)
        {
            auto *button = new LayoutPresetButton(presetsHost);
            presetButtons_[index] = button;
            presets->addWidget(button, index / 3, index % 3);
            group->addButton(button, index);
            connect(button, &QAbstractButton::clicked, this, [this, index]() { applyPreset(presetIdForIndex(index)); });
        }
        root->addWidget(presetsHost);

        canvasInfo_ = new QLabel(this);
        canvasInfo_->setTextFormat(Qt::PlainText);
        canvasInfo_->setStyleSheet(QStringLiteral("color: palette(mid);"));
        root->addWidget(canvasInfo_);
        canvasDetail_ = new QLabel(this);
        canvasDetail_->setTextFormat(Qt::PlainText);
        canvasDetail_->setWordWrap(true);
        canvasDetail_->setStyleSheet(QStringLiteral("color: palette(mid);"));
        root->addWidget(canvasDetail_);

        geometryGrid_ = new PropertyGrid(this);
        root->addWidget(geometryGrid_, 1);

        syncLogicalButton_ = new QPushButton(this);
        root->addWidget(syncLogicalButton_);
        connect(syncLogicalButton_, &QPushButton::clicked, this, [this]()
        {
            if (onSyncLogicalRequested) { onSyncLogicalRequested(); }
        });
    }

    void ScreenLayoutEditor::setLayout(const vstg::data::GameScreenLayout &layout)
    {
        layout_ = layout;
        rebuild();
    }

    void ScreenLayoutEditor::retranslate()
    {
        syncLogicalButton_->setText(translateKey("config.layout.syncLogical",
                                                 "Use playfield size as logical resolution"));
        rebuild();
    }

    void ScreenLayoutEditor::rebuild()
    {
        updating_ = true;
        rebuildGeometryGrid();
        updating_ = false;
        refreshPresetSelection();
        refreshInfoLabel();
        refreshSidebarEnables();
    }

    void ScreenLayoutEditor::rebuildGeometryGrid()
    {
        geometryGrid_->clear();

        geometryGrid_->addSection(translateKey("config.layout.section.playfield", "Playfield"));
        geometryGrid_->addSpinBox(
            translateKey("config.layout.playfieldX", "Playfield X"), layout_.playfield.x, -2048, 4096,
            [this](int value) { mutate([value](GameScreenLayout &layout) { layout.playfield.x = value; }); },
            translateKey("config.layout.px", " px"));
        geometryGrid_->addSpinBox(
            translateKey("config.layout.playfieldY", "Playfield Y"), layout_.playfield.y, -2048, 4096,
            [this](int value) { mutate([value](GameScreenLayout &layout) { layout.playfield.y = value; }); },
            translateKey("config.layout.px", " px"));
        geometryGrid_->addSpinBox(
            translateKey("config.layout.playfieldW", "Playfield width"), layout_.playfield.width, 1,
            8192,
            [this](int value)
            {
                mutate([value](GameScreenLayout &layout) { layout.playfield.width = std::max(1, value); });
            },
            translateKey("config.layout.px", " px"));
        geometryGrid_->addSpinBox(
            translateKey("config.layout.playfieldH", "Playfield height"), layout_.playfield.height, 1,
            8192,
            [this](int value)
            {
                mutate([value](GameScreenLayout &layout) { layout.playfield.height = std::max(1, value); });
            },
            translateKey("config.layout.px", " px"));
        geometryGrid_->addLabelRow(QString(),
                                   translateKey("config.layout.hint.geometry",
                                                "Editing any geometry switches the preset to Custom unless the values exactly match a built-in preset. The playfield size should equal the authored logical resolution."));

        geometryGrid_->addSection(translateKey("config.layout.section.sidebar", "Sidebar / HUD panel"));
        sidebarEditorCount_ = 0;
        auto track = [this](QWidget *editor)
        {
            if (editor != nullptr && sidebarEditorCount_ < 8) { sidebarEditors_[sidebarEditorCount_++] = editor; }
        };
        // The visibility switch itself must never be disabled by refreshSidebarEnables():
        // otherwise unchecking the sidebar would also grey out the only control that can
        // turn it back on.
        geometryGrid_->addCheckBox(translateKey("config.layout.sidebarVisible", "Show sidebar"),
                                   layout_.sidebarVisible, [this](bool checked)
                                   {
                                       mutate([checked](GameScreenLayout &layout)
                                       {
                                           layout.sidebarVisible = checked;
                                       });
                                       refreshSidebarEnables();
                                   });
        track(geometryGrid_->addSpinBox(
            translateKey("config.layout.sidebarX", "Sidebar X"), layout_.sidebar.x, -2048, 4096,
            [this](int value) { mutate([value](GameScreenLayout &layout) { layout.sidebar.x = value; }); },
            translateKey("config.layout.px", " px")));
        track(geometryGrid_->addSpinBox(
            translateKey("config.layout.sidebarY", "Sidebar Y"), layout_.sidebar.y, -2048, 4096,
            [this](int value) { mutate([value](GameScreenLayout &layout) { layout.sidebar.y = value; }); },
            translateKey("config.layout.px", " px")));
        track(geometryGrid_->addSpinBox(
            translateKey("config.layout.sidebarW", "Sidebar width"), layout_.sidebar.width, 1, 8192,
            [this](int value)
            {
                mutate([value](GameScreenLayout &layout) { layout.sidebar.width = std::max(1, value); });
            },
            translateKey("config.layout.px", " px")));
        track(geometryGrid_->addSpinBox(
            translateKey("config.layout.sidebarH", "Sidebar height"), layout_.sidebar.height, 1, 8192,
            [this](int value)
            {
                mutate([value](GameScreenLayout &layout) { layout.sidebar.height = std::max(1, value); });
            },
            translateKey("config.layout.px", " px")));
        track(geometryGrid_->addColor(translateKey("config.layout.sidebarColor", "Sidebar color"),
                                      toQColor(layout_.sidebarColor), [this](const QColor &color)
                                      {
                                          mutate([color](GameScreenLayout &layout)
                                          {
                                              layout.sidebarColor = toColor(color);
                                          });
                                      }));

        const QStringList textures = sidebarTextureChoices();
        QStringList textureItems;
        textureItems.append(translateKey("config.layout.noTexture", "(no texture)"));
        textureItems.append(textures);
        const QString currentTexture = QString::fromStdString(layout_.sidebarTexture);
        int textureIndex = 0;
        if (!currentTexture.isEmpty())
        {
            textureIndex = static_cast<int>(textureItems.indexOf(currentTexture));
            if (textureIndex <= 0)
            {
                textureItems.append(currentTexture);
                textureIndex = textureItems.size() - 1;
            }
        }
        track(geometryGrid_->addComboBox(
            translateKey("config.layout.sidebarTexture", "Sidebar texture"), textureItems, textureIndex,
            [this, textureItems](int selected)
            {
                const QString value = selected <= 0 || selected >= textureItems.size()
                                          ? QString()
                                          : textureItems.at(selected);
                mutate([value](GameScreenLayout &layout) { layout.sidebarTexture = value.toStdString(); });
            }));

        titleEditor_ = new ConfigLocalizedTextEdit(geometryGrid_);
        titleEditor_->setText(layout_.sidebarTitle);
        titleEditor_->onValueChanged = [this](const std::string &locale, const std::string &value)
        {
            mutate([locale, value](GameScreenLayout &layout) { layout.sidebarTitle.set(locale, value); });
        };
        track(geometryGrid_->addWidgetRow(translateKey("config.layout.sidebarTitle", "Sidebar title"),
                                          titleEditor_));
        track(geometryGrid_->addCheckBox(
            translateKey("config.layout.drawSidebarHud", "Draw default sidebar HUD"),
            layout_.drawSidebarHud, [this](bool checked)
            {
                mutate([checked](GameScreenLayout &layout) { layout.drawSidebarHud = checked; });
            }));

        geometryGrid_->addSection(translateKey("config.layout.section.overlay", "HUD overlay"));
        const QStringList screens = hudScreenChoices();
        geometryGrid_->addComboBox(
            translateKey("config.layout.hudOverlay", "HUD overlay screen"), screens,
            documentIdIndex(screens, layout_.hudOverlayScreen), [this, screens](int selected)
            {
                const QString value = selected <= 0 || selected >= screens.size()
                                          ? QString()
                                          : screens.at(selected);
                mutate([value](GameScreenLayout &layout) { layout.hudOverlayScreen = value.toStdString(); });
            });
        geometryGrid_->addLabelRow(
            QString(),
            translateKey("config.layout.hint.hud",
                         "The overlay screen's UI elements are drawn over the default sidebar HUD by the game runtime; pick a screen of kind HUD."));

        geometryGrid_->addSection(translateKey("config.layout.section.decoration", "Decoration"));
        geometryGrid_->addCheckBox(
            translateKey("config.layout.showFrameBorder", "Draw decorative frame border"),
            layout_.showFrameBorder, [this](bool checked)
            {
                mutate([checked](GameScreenLayout &layout) { layout.showFrameBorder = checked; });
            });
        geometryGrid_->addStretch();
    }

    void ScreenLayoutEditor::applyPreset(const QString &presetId)
    {
        if (updating_) { return; }
        if (presetId == QStringLiteral("custom")) { layout_.preset = "custom"; } else
        {
            vstg::data::applyScreenLayoutPreset(layout_, presetId.toStdString());
        }
        updating_ = true;
        rebuildGeometryGrid();
        updating_ = false;
        refreshPresetSelection();
        refreshInfoLabel();
        refreshSidebarEnables();
        if (onChanged) { onChanged(layout_); }
    }

    void ScreenLayoutEditor::mutate(

    const std::function<void(vstg::data::GameScreenLayout &)> &mutator
    )
 {
    if (updating_ || !mutator) {
        return;
    }
    mutator(layout_);
    normalizePreset();
    refreshPresetSelection();
    refreshInfoLabel();
    refreshSidebarEnables();
    if (onChanged) {
        onChanged(layout_);
    }
}

    void ScreenLayoutEditor::normalizePreset()
    {
        layout_.preset = "custom";
        for (int index = 0; index < PresetCustom; ++index)
        {
            GameScreenLayout candidate = layout_;
            vstg::data::applyScreenLayoutPreset(candidate, kPresetIds[index]);
            if (sameGeometry(candidate, layout_))
            {
                layout_.preset = kPresetIds[index];
                return;
            }
        }
    }

    void ScreenLayoutEditor::refreshPresetSelection()
    {
        const int selected = effectivePresetIndex();
        for (int index = 0; index < PresetCount; ++index)
        {
            if (presetButtons_[index] == nullptr) { continue; }
            GameScreenLayout geometry = layout_;
            if (index != PresetCustom) { vstg::data::applyScreenLayoutPreset(geometry, kPresetIds[index]); }
            presetButtons_[index]->setPreset(geometry, presetLabel(presetIdForIndex(index)),
                                             presetDetail(presetIdForIndex(index)),
                                             index == PresetCustom);
            const QSignalBlocker blocker(presetButtons_[index]);
            presetButtons_[index]->setChecked(index == selected);
        }
    }

    void ScreenLayoutEditor::refreshInfoLabel()
    {
        const vstg::data::ScreenLayoutMetrics metrics = vstg::data::layoutMetrics(layout_);
        const QString sizeLine = translateKey("config.layout.canvasSize", "Canvas %1 × %2")
                .arg(metrics.canvasWidth)
                .arg(metrics.canvasHeight);
        const QString detailLine =
                metrics.sidebarVisible
                    ? translateKey("config.layout.canvasDetailSidebar",
                                   "playfield %1 × %2 · sidebar %3 × %4")
                    .arg(static_cast<int>(metrics.playfield.w))
                    .arg(static_cast<int>(metrics.playfield.h))
                    .arg(static_cast<int>(metrics.sidebar.w))
                    .arg(static_cast<int>(metrics.sidebar.h))
                    : translateKey("config.layout.canvasDetailNoSidebar", "playfield %1 × %2 · no sidebar")
                    .arg(static_cast<int>(metrics.playfield.w))
                    .arg(static_cast<int>(metrics.playfield.h));
        canvasInfo_->setText(sizeLine);
        canvasDetail_->setText(detailLine);
    }

    void ScreenLayoutEditor::refreshSidebarEnables()
    {
        for (int index = 0; index < sidebarEditorCount_; ++index)
        {
            if (sidebarEditors_[index] != nullptr)
            {
                geometryGrid_->setRowEnabled(sidebarEditors_[index], layout_.sidebarVisible);
            }
        }
    }

    QStringList ScreenLayoutEditor::sidebarTextureChoices() const
    {
        if (context_.assets == nullptr) { return {}; }
        return context_.assets->textures();
    }

    QStringList ScreenLayoutEditor::hudScreenChoices() const
    {
        QStringList choices;
        choices.append(QStringLiteral("(none)"));
        if (context_.project == nullptr || !context_.project->isOpen()) { return choices; }
        const vstg::data::ContentDatabase &content = context_.project->content();
        // HUD screens first, then every other screen so custom overlays are possible.
        for (int pass = 0; pass < 2; ++pass)
        {
            for (const std::string &id: content.screenIds())
            {
                const vstg::data::ScreenSpec *screen = content.findScreen(id);
                const bool isHud = screen != nullptr && screen->kind == vstg::data::ScreenKind::Hud;
                if ((pass == 0) != isHud) { continue; }
                choices.append(QString::fromStdString(id));
            }
        }
        return choices;
    }
} // namespace vstg::designer
