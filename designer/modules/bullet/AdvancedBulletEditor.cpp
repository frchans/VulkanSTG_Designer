#include "modules/bullet/AdvancedBulletEditor.hpp"

#include <QComboBox>
#include <QLabel>
#include <QVBoxLayout>

#include <algorithm>
#include <array>

#include "framework/widgets/PropertyGrid.hpp"
#include "modules/bullet/BulletEditorSupport.hpp"
#include "modules/bullet/LocalizedTextEdit.hpp"

namespace vstg::designer::bullet
{
    namespace
    {
        using vstg::data::AdvancedBulletSpec;
        using vstg::data::AimMode;

        struct AimInfo
        {
            AimMode mode;
            const char *key;
            const char *fallback;
        };

        constexpr std::array<AimInfo, 5> kAimModes{
            {
                {AimMode::None, "bullet.aim.none", "None (straight)"},
                {AimMode::Player, "bullet.aim.player", "Aim at player"},
                {AimMode::PlayerLead, "bullet.aim.playerLead", "Aim at player (lead)"},
                {AimMode::Fixed, "bullet.aim.fixed", "Fixed angle"},
                {AimMode::Random, "bullet.aim.random", "Random"},
            }
        };

        int aimIndex(AimMode mode)
        {
            for (size_t i = 0; i < kAimModes.size(); ++i) { if (kAimModes[i].mode == mode) return static_cast<int>(i); }
            return 0;
        }
    } // namespace

    AdvancedBulletEditor::AdvancedBulletEditor(BulletEditorHost &host, DocumentAccessor document,
                                               QWidget *parent)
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

    AdvancedBulletEditor::~AdvancedBulletEditor() = default;

    void AdvancedBulletEditor::loadDocument() { rebuild(); }

    void AdvancedBulletEditor::retranslate()
    {
        if (ui_ != nullptr) ui_->retranslate();
        rebuild();
    }

    void AdvancedBulletEditor::rebuild()
    {
        if (grid_ == nullptr) return;
        grid_->clear();
        AdvancedBulletSpec *advanced = document_();
        grid_->setEnabledIf([this]() { return document_() != nullptr; });
        if (advanced == nullptr)
        {
            grid_->addLabelRow(
                ui_->tr("bullet.common.document", "Document"),
                ui_->tr("bullet.common.noDocument", "(no document selected)"));
            grid_->addStretch();
            return;
        }
        const QString id = QString::fromStdString(advanced->id);

        grid_->addSection(ui_->tr("bullet.common.sectionDocument", "Document"));
        auto *nameEdit = new LocalizedTextEdit(host_->i18n, grid_->contentWidget());
        nameEdit->setText(advanced->name);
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
                           usageSummary(*host_, vstg::data::DocumentType::AdvancedBullet, id));

        const vstg::data::ContentDatabase *content = host_->content();
        const std::vector<std::string> emptyIds{};

        // ---- References ------------------------------------------------------
        grid_->addSection(ui_->tr("bullet.adv.sectionReferences", "References"));
        auto *shapeCombo = grid_->addComboBox(
            ui_->tr("bullet.adv.shape", "Bullet shape"), QStringList(), 0,
            std::function < void(int) > {});
        fillDocumentCombo(shapeCombo, vstg::data::DocumentType::BulletShape,
                          content != nullptr ? content->shapeIds() : emptyIds,
                          QString::fromStdString(advanced->shapeId), *host_, true,
                          ui_->tr("bullet.common.none", "(none)"));
        connect(shapeCombo, &QComboBox::currentIndexChanged, this, [this, shapeCombo](int)
        {
            if (auto *target = document_())
            {
                target->shapeId = comboDocumentId(shapeCombo).toStdString();
                rebuild();
                host_->notifyEdited();
            }
        });
        auto *motionCombo = grid_->addComboBox(
            ui_->tr("bullet.adv.motion", "Motion"), QStringList(), 0,
            std::function < void(int) > {});
        fillDocumentCombo(motionCombo, vstg::data::DocumentType::BulletMotion,
                          content != nullptr ? content->motionIds() : emptyIds,
                          QString::fromStdString(advanced->motionId), *host_, true,
                          ui_->tr("bullet.common.none", "(none)"));
        connect(motionCombo, &QComboBox::currentIndexChanged, this, [this, motionCombo](int)
        {
            if (auto *target = document_())
            {
                target->motionId = comboDocumentId(motionCombo).toStdString();
                rebuild();
                host_->notifyEdited();
            }
        });

        // ---- Aiming ----------------------------------------------------------
        grid_->addSection(ui_->tr("bullet.adv.sectionAiming", "Aiming"));
        QStringList aimLabels;
        for (const AimInfo &info: kAimModes)
        {
            aimLabels << ui_->tr(QString::fromLatin1(info.key), QString::fromLatin1(info.fallback));
        }
        grid_->addComboBox(
            ui_->tr("bullet.adv.aim", "Aim mode"), aimLabels, aimIndex(advanced->aim),
            [this](int index)
            {
                if (auto *target = document_())
                {
                    target->aim = kAimModes[static_cast<size_t>(
                        std::clamp(index, 0, static_cast<int>(kAimModes.size()) - 1))].mode;
                    rebuild();
                    host_->notifyEdited();
                }
            });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.adv.aimSpread", "Aim spread"), advanced->aimSpread, 0.0,
            360.0, 2, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->aimSpread = static_cast<float>(value);
                    host_->notifyEdited();
                }
            }, QStringLiteral(" °"));
        grid_->addSpinBox(
            ui_->tr("bullet.adv.aimLeadTicks", "Predictive lead"),
            advanced->aimLeadTicks, 0, 600, [this](int value)
            {
                if (auto *target = document_())
                {
                    target->aimLeadTicks = value;
                    host_->notifyEdited();
                }
            });
        if (advanced->aim == AimMode::PlayerLead)
        {
            grid_->addLabelRow(
                QString(),
                ui_->tr("bullet.adv.leadHint",
                        "PlayerLead predicts the target position by the target's "
                        "estimated velocity × lead ticks before firing. Enable "
                        "\"Moving target\" in the preview options to see it."));
        }

        // ---- Firing ----------------------------------------------------------
        grid_->addSection(ui_->tr("bullet.adv.sectionFiring", "Firing"));
        grid_->addSpinBox(ui_->tr("bullet.adv.count", "Count"), advanced->count, 1,
                          512, [this](int value)
                          {
                              if (auto *target = document_())
                              {
                                  target->count = value;
                                  host_->notifyEdited();
                              }
                          });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.adv.spread", "Spread"), advanced->spread, 0.0, 720.0, 2,
            [this](double value)
            {
                if (auto *target = document_())
                {
                    target->spread = static_cast<float>(value);
                    host_->notifyEdited();
                }
            }, QStringLiteral(" °"));
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.adv.speed", "Speed"), advanced->speed, 0.0, 64.0, 3,
            [this](double value)
            {
                if (auto *target = document_())
                {
                    target->speed = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.adv.accel", "Acceleration"), advanced->accel, -4.0, 4.0,
            4, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->accel = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.adv.maxSpeed", "Max speed"), advanced->maxSpeed, 0.0, 64.0,
            3, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->maxSpeed = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.adv.angularVelocity", "Angular velocity"),
            advanced->angularVelocity, -180.0, 180.0, 3, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->angularVelocity = static_cast<float>(value);
                    host_->notifyEdited();
                }
            }, QStringLiteral(" °/t"));

        // ---- Lifetime / collision -------------------------------------------
        grid_->addSection(ui_->tr("bullet.adv.sectionLife", "Lifetime & collision"));
        grid_->addSpinBox(ui_->tr("bullet.adv.lifetime", "Lifetime"),
                          advanced->lifetime, 1, 100000, [this](int value)
                          {
                              if (auto *target = document_())
                              {
                                  target->lifetime = value;
                                  host_->notifyEdited();
                              }
                          }, ui_->tr("bullet.common.ticksSuffix", " ticks"));
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.adv.hitbox", "Hitbox"), advanced->hitbox, 0.0, 128.0, 2,
            [this](double value)
            {
                if (auto *target = document_())
                {
                    target->hitbox = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.adv.graze", "Graze radius"), advanced->grazeRadius, 0.0,
            512.0, 2, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->grazeRadius = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });

        // ---- Split -----------------------------------------------------------
        grid_->addSection(ui_->tr("bullet.adv.sectionSplit", "Split"));
        auto *splitShapeCombo = grid_->addComboBox(
            ui_->tr("bullet.adv.splitShape", "Split shape"), QStringList(), 0,
            std::function < void(int) > {});
        fillDocumentCombo(splitShapeCombo, vstg::data::DocumentType::BulletShape,
                          content != nullptr ? content->shapeIds() : emptyIds,
                          QString::fromStdString(advanced->splitShapeId), *host_, true,
                          ui_->tr("bullet.common.none", "(none)"));
        connect(splitShapeCombo, &QComboBox::currentIndexChanged, this,
                [this, splitShapeCombo](int)
                {
                    if (auto *target = document_())
                    {
                        target->splitShapeId = comboDocumentId(splitShapeCombo).toStdString();
                        host_->notifyEdited();
                    }
                });
        grid_->addSpinBox(ui_->tr("bullet.adv.splitAtTick", "Split at tick"),
                          advanced->splitAtTick, 0, 10000, [this](int value)
                          {
                              if (auto *target = document_())
                              {
                                  target->splitAtTick = value;
                                  host_->notifyEdited();
                              }
                          }, ui_->tr("bullet.common.ticksSuffix", " ticks"));
        grid_->addSpinBox(ui_->tr("bullet.adv.splitCount", "Split count"),
                          advanced->splitCount, 0, 512, [this](int value)
                          {
                              if (auto *target = document_())
                              {
                                  target->splitCount = value;
                                  host_->notifyEdited();
                              }
                          });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.adv.splitSpeed", "Split speed"), advanced->splitSpeed,
            0.0, 64.0, 3, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->splitSpeed = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.adv.splitSpread", "Split spread"), advanced->splitSpread,
            0.0, 720.0, 2, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->splitSpread = static_cast<float>(value);
                    host_->notifyEdited();
                }
            }, QStringLiteral(" °"));

        auto *note = new QLabel(
            ui_->tr("bullet.adv.previewNote",
                    "Preview: this document is simulated by the Bullet Designer's "
                    "own canvas scene (aim → flight → split). BulletPreview has no "
                    "advanced-bullet mode in the engine contract."),
            grid_->contentWidget());
        note->setWordWrap(true);
        note->setStyleSheet(QStringLiteral("color: #8a8f9c;"));
        grid_->addWidgetRow(QString(), note);
        grid_->addStretch();
    }
} // namespace vstg::designer::bullet
