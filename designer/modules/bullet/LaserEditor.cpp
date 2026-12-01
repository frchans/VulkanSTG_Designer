#include "modules/bullet/LaserEditor.hpp"

#include <QComboBox>
#include <QFont>
#include <QPainter>
#include <QPaintEvent>
#include <QSignalBlocker>
#include <QStringList>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <cmath>

#include "framework/theme/ThemeManager.hpp"
#include "framework/widgets/PropertyGrid.hpp"
#include "modules/bullet/BulletEditorSupport.hpp"
#include "modules/bullet/LocalizedTextEdit.hpp"
#include "modules/bullet/TexturePicker.hpp"

namespace vstg::designer::bullet
{
    namespace
    {
        using vstg::data::LaserKind;
        using vstg::data::LaserSpec;

        struct KindInfo
        {
            LaserKind kind;
            const char *key;
            const char *fallback;
        };

        constexpr std::array<KindInfo, 5> kKinds{
            {
                {LaserKind::Straight, "bullet.laser.kind.straight", "Straight"},
                {LaserKind::Rotating, "bullet.laser.kind.rotating", "Rotating"},
                {LaserKind::Sweeping, "bullet.laser.kind.sweeping", "Sweeping"},
                {LaserKind::Homing, "bullet.laser.kind.homing", "Homing"},
                {LaserKind::Bent, "bullet.laser.kind.bent", "Bent"},
            }
        };

        int kindIndex(LaserKind kind)
        {
            for (size_t i = 0; i < kKinds.size(); ++i) { if (kKinds[i].kind == kind) return static_cast<int>(i); }
            return 0;
        }
    } // namespace

    // -----------------------------------------------------------------------------
    // LaserLifecycleStrip
    // -----------------------------------------------------------------------------

    LaserLifecycleStrip::LaserLifecycleStrip(QWidget *parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("bulletLaserLifecycle"));
        setMinimumHeight(40);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    LaserLifecycleStrip::~LaserLifecycleStrip() = default;

    void LaserLifecycleStrip::setTicks(int warmupTicks, int activeTicks, int cooldownTicks)
    {
        warmupTicks_ = std::max(0, warmupTicks);
        activeTicks_ = std::max(1, activeTicks);
        cooldownTicks_ = std::max(0, cooldownTicks);
        update();
    }

    void LaserLifecycleStrip::setTheme(ThemeManager *theme)
    {
        theme_ = theme;
        update();
    }

    QSize LaserLifecycleStrip::sizeHint() const { return QSize(320, 46); }

    void LaserLifecycleStrip::paintEvent(QPaintEvent *event)
    {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setFont(QFont(painter.font().family(), 8));

        const QColor surface =
                theme_ != nullptr ? theme_->color(ThemeColorRole::Surface) : QColor(30, 32, 38);
        const QColor border =
                theme_ != nullptr ? theme_->color(ThemeColorRole::Border) : QColor(70, 74, 86);
        const QColor text =
                theme_ != nullptr ? theme_->color(ThemeColorRole::TextDim) : QColor(196, 200, 210);
        const QColor accent =
                theme_ != nullptr ? theme_->color(ThemeColorRole::Accent) : QColor(96, 176, 255);
        const QColor warning =
                theme_ != nullptr ? theme_->color(ThemeColorRole::Warning) : QColor(240, 180, 90);
        const QColor track =
                theme_ != nullptr ? theme_->color(ThemeColorRole::Track) : QColor(46, 50, 60);

        const QRectF bar = QRectF(8.0, 6.0, std::max(20.0, static_cast<double>(width()) - 16.0), 20.0);
        painter.fillRect(bar, surface);
        painter.setPen(QPen(border, 1.0));
        painter.drawRect(bar);

        const int total = std::max(1, warmupTicks_ + activeTicks_ + cooldownTicks_);
        const auto partWidth = [&](int ticks)
        {
            return bar.width() * static_cast<double>(ticks) / static_cast<double>(total);
        };
        double x = bar.left();
        const auto drawPart = [&](int ticks, const QColor &color, const QString &label)
        {
            const double partWidthValue = partWidth(ticks);
            if (partWidthValue <= 0.0) return;
            const QRectF segment(x, bar.top(), partWidthValue, bar.height());
            painter.fillRect(segment, color);
            painter.setPen(QPen(border, 1.0));
            painter.drawRect(segment);
            const QString caption = QStringLiteral("%1 %2").arg(label).arg(ticks);
            if (segment.width() > 64.0)
            {
                painter.setPen(QPen(QColor(16, 18, 22)));
                painter.drawText(segment, Qt::AlignCenter, caption);
            }
            x += partWidthValue;
        };
        QColor warmupColor = warning;
        warmupColor.setAlpha(150);
        QColor cooldownColor = track;
        cooldownColor.setAlpha(220);
        drawPart(warmupTicks_, warmupColor, QStringLiteral("W"));
        drawPart(activeTicks_, accent, QStringLiteral("A"));
        drawPart(cooldownTicks_, cooldownColor, QStringLiteral("C"));

        painter.setPen(QPen(text));
        painter.drawText(QRectF(8.0, bar.bottom() + 2.0, width() - 16.0, 16.0),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         QStringLiteral("total %1 ticks").arg(total));
    }

    // -----------------------------------------------------------------------------
    // LaserEditor
    // -----------------------------------------------------------------------------

    LaserEditor::LaserEditor(BulletEditorHost &host, DocumentAccessor document, QWidget *parent)
        : QWidget(parent), host_(&host), document_(std::move(document)),
          ui_(std::make_unique<BulletUi>(host.i18n))
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        grid_ = new PropertyGrid(this);
        layout->addWidget(grid_);
        rebuild();
    }

    LaserEditor::~LaserEditor() = default;

    void LaserEditor::loadDocument() { rebuild(); }

    void LaserEditor::retranslate()
    {
        if (ui_ != nullptr) ui_->retranslate();
        rebuild();
    }

    void LaserEditor::rebuild()
    {
        if (grid_ == nullptr) return;
        grid_->clear();
        lifecycle_ = nullptr;
        LaserSpec *laser = document_();
        grid_->setEnabledIf([this]() { return document_() != nullptr; });
        if (laser == nullptr)
        {
            grid_->addLabelRow(
                ui_->tr("bullet.common.document", "Document"),
                ui_->tr("bullet.common.noDocument", "(no document selected)"));
            grid_->addStretch();
            return;
        }
        const QString id = QString::fromStdString(laser->id);

        grid_->addSection(ui_->tr("bullet.common.sectionDocument", "Document"));
        auto *nameEdit = new LocalizedTextEdit(host_->i18n, grid_->contentWidget());
        nameEdit->setText(laser->name);
        connect(nameEdit, &LocalizedTextEdit::edited, this, [this, nameEdit]()
        {
            if (auto *target = document_())
            {
                target->name = nameEdit->text();
                host_->notifyEdited();
                emit documentChanged();
            }
        });
        grid_->addWidgetRow(ui_->tr("bullet.common.name", "Name"), nameEdit);
        grid_->addLabelRow(ui_->tr("bullet.common.id", "Id"), id);
        grid_->addLabelRow(ui_->tr("bullet.common.usedBy", "Referenced by"),
                           usageSummary(*host_, vstg::data::DocumentType::Laser, id));

        grid_->addSection(ui_->tr("bullet.laser.sectionType", "Laser"));
        QStringList kindLabels;
        for (const KindInfo &info: kKinds)
        {
            kindLabels << ui_->tr(QString::fromLatin1(info.key), QString::fromLatin1(info.fallback));
        }
        grid_->addComboBox(
            ui_->tr("bullet.laser.kind", "Kind"), kindLabels, kindIndex(laser->kind),
            [this](int index)
            {
                if (auto *target = document_())
                {
                    target->kind = kKinds[static_cast<size_t>(
                        std::clamp(index, 0, static_cast<int>(kKinds.size()) - 1))].kind;
                    host_->notifyEdited();
                }
            });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.laser.width", "Width"), laser->width, 0.5, 512.0, 2,
            [this](double value)
            {
                if (auto *target = document_())
                {
                    target->width = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.laser.length", "Length"), laser->length, 1.0, 4096.0, 2,
            [this](double value)
            {
                if (auto *target = document_())
                {
                    target->length = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.laser.rotateSpeed", "Rotate speed"), laser->rotateSpeed,
            -180.0, 180.0, 3, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->rotateSpeed = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.laser.lengthSpeed", "Length speed"), laser->lengthSpeed,
            -256.0, 256.0, 3, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->lengthSpeed = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.laser.warmupAlpha", "Warmup alpha"),
            laser->warmupAlpha, 0.0, 1.0, 3, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->warmupAlpha = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });

        grid_->addSection(ui_->tr("bullet.laser.sectionLifecycle", "Lifecycle"));
        auto *lifecycle = new LaserLifecycleStrip(grid_->contentWidget());
        lifecycle->setTheme(host_->theme);
        lifecycle->setTicks(laser->warmupTicks, laser->activeTicks, laser->cooldownTicks);
        lifecycle_ = lifecycle;
        grid_->addWidgetRow(QString(), lifecycle);
        const auto updateLifecycle = [this](int warmup, int active, int cooldown)
        {
            if (lifecycle_ != nullptr) lifecycle_->setTicks(warmup, active, cooldown);
        };
        grid_->addSpinBox(
            ui_->tr("bullet.laser.warmupTicks", "Warmup ticks"), laser->warmupTicks,
            0, 3600, [this, updateLifecycle](int value)
            {
                if (auto *target = document_())
                {
                    target->warmupTicks = value;
                    updateLifecycle(target->warmupTicks, target->activeTicks, target->cooldownTicks);
                    host_->notifyEdited();
                }
            });
        grid_->addSpinBox(
            ui_->tr("bullet.laser.activeTicks", "Active ticks"), laser->activeTicks,
            1, 10000, [this, updateLifecycle](int value)
            {
                if (auto *target = document_())
                {
                    target->activeTicks = value;
                    updateLifecycle(target->warmupTicks, target->activeTicks, target->cooldownTicks);
                    host_->notifyEdited();
                }
            });
        grid_->addSpinBox(
            ui_->tr("bullet.laser.cooldownTicks", "Cooldown ticks"),
            laser->cooldownTicks, 0, 3600, [this, updateLifecycle](int value)
            {
                if (auto *target = document_())
                {
                    target->cooldownTicks = value;
                    updateLifecycle(target->warmupTicks, target->activeTicks, target->cooldownTicks);
                    host_->notifyEdited();
                }
            });

        grid_->addSection(ui_->tr("bullet.laser.sectionFlags", "Collision"));
        grid_->addCheckBox(ui_->tr("bullet.laser.hitbox", "Hitbox enabled"),
                           laser->hitboxEnabled, [this](bool checked)
                           {
                               if (auto *target = document_())
                               {
                                   target->hitboxEnabled = checked;
                                   host_->notifyEdited();
                               }
                           });
        grid_->addCheckBox(ui_->tr("bullet.laser.graze", "Graze enabled"),
                           laser->grazeEnabled, [this](bool checked)
                           {
                               if (auto *target = document_())
                               {
                                   target->grazeEnabled = checked;
                                   host_->notifyEdited();
                               }
                           });

        grid_->addSection(ui_->tr("bullet.laser.sectionVisuals", "Visuals"));
        auto *texturePicker = new TexturePicker(*host_, grid_->contentWidget());
        texturePicker->setTexture(QString::fromStdString(laser->texture));
        connect(texturePicker, &TexturePicker::textureChanged, this, [this](const QString &texture)
        {
            if (auto *target = document_())
            {
                target->texture = texture.toStdString();
                host_->notifyEdited();
            }
        });
        grid_->addWidgetRow(ui_->tr("bullet.laser.texture", "Texture"), texturePicker);
        grid_->addColor(ui_->tr("bullet.laser.color", "Colour"),
                        toQColor(laser->color), [this](const QColor &color)
                        {
                            if (auto *target = document_())
                            {
                                target->color = fromQColor(color);
                                host_->notifyEdited();
                            }
                        });

        grid_->addSection(ui_->tr("bullet.laser.sectionMotion", "Motion"));
        auto motionCombo = grid_->addComboBox(
            ui_->tr("bullet.laser.motion", "Motion"), QStringList(), 0,
            std::function < void(int) > {});
        fillDocumentCombo(motionCombo, vstg::data::DocumentType::BulletMotion,
                          host_->content() != nullptr
                              ? host_->content()->motionIds()
                              : std::vector<std::string>{},
                          QString::fromStdString(laser->motionId), *host_, true,
                          ui_->tr("bullet.common.none", "(none)"));
        connect(motionCombo, &QComboBox::currentIndexChanged, this, [this, motionCombo](int)
        {
            if (auto *target = document_())
            {
                target->motionId = comboDocumentId(motionCombo).toStdString();
                host_->notifyEdited();
                rebuild();
            }
        });
        grid_->addStretch();
    }
} // namespace vstg::designer::bullet
