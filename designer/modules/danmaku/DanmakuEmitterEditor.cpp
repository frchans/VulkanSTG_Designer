// DanmakuEmitterEditor.cpp — the emitter inspector rows of the Danmaku editor.
//
// Continuation of DanmakuInspector.cpp: implements the emitter field sections
// declared in DanmakuInspector.hpp. Every edit goes through
// DanmakuModule::editPattern(), so undo, dirty tracking and the live
// BulletPreview refresh happen centrally. Structural actions (add/remove/clone/
// reorder) live in DanmakuModule and rebuild the whole inspector.

#include <QLabel>
#include <QWidget>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <utility>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/theme/ThemeManager.hpp"
#include "modules/danmaku/DanmakuInspector.hpp"
#include "modules/danmaku/DanmakuModule.hpp"
#include "modules/danmaku/DanmakuSupport.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::DanmakuPattern;
        using vstg::data::EmitterSpec;

        using EmitterMutator = std::function<void(const std::function < void(EmitterSpec &) > &)>;

        [[nodiscard]] EmitterMutator emitterMutator(DanmakuModule &module, int emitterIndex)
        {
            return [&module, emitterIndex](const std::function<void(EmitterSpec &)> &change)
            {
                module.editPattern([emitterIndex, change](DanmakuPattern &doc)
                {
                    if (emitterIndex >= 0 && emitterIndex < static_cast<int>(doc.emitters.size()))
                    {
                        change(doc.emitters[static_cast<std::size_t>(emitterIndex)]);
                    }
                });
            };
        }

        [[nodiscard]] QList<danmakueditor::ComboEntry> idEntries(
            const QStringList &ids, const std::function<QString(const QString &)> &localizedName)
        {
            QList<danmakueditor::ComboEntry> entries;
            for (const QString &id: ids)
            {
                const QString name = localizedName(id);
                entries.append(danmakueditor::ComboEntry{
                    id, name.isEmpty() ? id : id + QStringLiteral(" · ") + name
                });
            }
            return entries;
        }
    } // namespace

    // =============================================================================
    // Timing
    // =============================================================================

    void DanmakuInspector::buildEmitterTiming(int emitterIndex, const EmitterSpec &emitter)
    {
        addSection(trText("danmaku.inspector.section.timing", "Timing"));
        const EmitterMutator mutate = emitterMutator(*module_, emitterIndex);
        addWidgetRow(trText("danmaku.inspector.emitter.startTick", "Start tick"),
                     danmakueditor::makeSpin(
                         this, emitter.startTick, 0, 360000,
                         [mutate](int value) { mutate([value](EmitterSpec &spec) { spec.startTick = value; }); },
                         trText("danmaku.inspector.ticksSuffix", " ticks")));
        addSpinBox(trText("danmaku.inspector.emitter.duration", "Duration"), emitter.duration, 1,
                   360000,
                   [mutate](int value) { mutate([value](EmitterSpec &spec) { spec.duration = value; }); },
                   trText("danmaku.inspector.ticksSuffix", " ticks"));
        addSpinBox(trText("danmaku.inspector.emitter.interval", "Wave interval"), emitter.interval, 1,
                   3600,
                   [mutate](int value) { mutate([value](EmitterSpec &spec) { spec.interval = value; }); },
                   trText("danmaku.inspector.ticksSuffix", " ticks"));
        addSpinBox(trText("danmaku.inspector.emitter.count", "Bullets per wave"), emitter.count, 0,
                   2000,
                   [mutate](int value) { mutate([value](EmitterSpec &spec) { spec.count = value; }); });
    }

    // =============================================================================
    // Motion
    // =============================================================================

    void DanmakuInspector::buildEmitterMotion(int emitterIndex, const EmitterSpec &emitter)
    {
        addSection(trText("danmaku.inspector.section.motion", "Motion"));
        const EmitterMutator mutate = emitterMutator(*module_, emitterIndex);
        addDoubleSpinBox(trText("danmaku.inspector.emitter.angle", "Angle"), emitter.angle, -720.0,
                         720.0, 1,
                         [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec) { spec.angle = static_cast<float>(value); });
                         },
                         trText("danmaku.inspector.degreesSuffix", "°"));
        addDoubleSpinBox(trText("danmaku.inspector.emitter.spread", "Spread"), emitter.spread, 0.0,
                         3600.0, 1,
                         [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec) { spec.spread = static_cast<float>(value); });
                         },
                         trText("danmaku.inspector.degreesSuffix", "°"));
        addDoubleSpinBox(trText("danmaku.inspector.emitter.speed", "Speed"), emitter.speed, 0.0, 200.0,
                         2, [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec) { spec.speed = static_cast<float>(value); });
                         });
        addDoubleSpinBox(trText("danmaku.inspector.emitter.speedJitter", "Speed jitter"),
                         emitter.speedJitter, 0.0, 100.0, 2,
                         [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec) { spec.speedJitter = static_cast<float>(value); });
                         });
        addDoubleSpinBox(trText("danmaku.inspector.emitter.angleJitter", "Angle jitter"),
                         emitter.angleJitter, 0.0, 720.0, 1,
                         [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec) { spec.angleJitter = static_cast<float>(value); });
                         },
                         trText("danmaku.inspector.degreesSuffix", "°"));
        addDoubleSpinBox(trText("danmaku.inspector.emitter.accel", "Acceleration"), emitter.accel,
                         -100.0, 100.0, 2, [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec) { spec.accel = static_cast<float>(value); });
                         });
        addDoubleSpinBox(trText("danmaku.inspector.emitter.maxSpeed", "Max speed"), emitter.maxSpeed,
                         0.0, 200.0, 2, [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec) { spec.maxSpeed = static_cast<float>(value); });
                         });
        addDoubleSpinBox(trText("danmaku.inspector.emitter.angularVelocity", "Angular velocity"),
                         emitter.angularVelocity, -720.0, 720.0, 2,
                         [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec) { spec.angularVelocity = static_cast<float>(value); });
                         },
                         trText("danmaku.inspector.degreesSuffix", "°/tick"));
        addDoubleSpinBox(trText("danmaku.inspector.emitter.spinPerWave", "Spin per wave"),
                         emitter.spinPerWave, -180.0, 180.0, 2,
                         [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec) { spec.spinPerWave = static_cast<float>(value); });
                         },
                         trText("danmaku.inspector.degreesSuffix", "°"));
    }

    // =============================================================================
    // Aim
    // =============================================================================

    void DanmakuInspector::buildEmitterAim(int emitterIndex, const EmitterSpec &emitter)
    {
        addSection(trText("danmaku.inspector.section.aim", "Aiming"));
        const EmitterMutator mutate = emitterMutator(*module_, emitterIndex);
        QStringList aimItems;
        for (int index = 0; index < 5; ++index)
        {
            aimItems.append(danmakueditor::aimModeName(
                *module_->i18n(), static_cast<vstg::data::AimMode>(index)));
        }
        addComboBox(trText("danmaku.inspector.emitter.aim", "Aim mode"), aimItems,
                    static_cast<int>(emitter.aim), [mutate](int index)
                    {
                        mutate([index](EmitterSpec &spec) { spec.aim = static_cast<vstg::data::AimMode>(index); });
                    });
        addDoubleSpinBox(trText("danmaku.inspector.emitter.aimSpread", "Aim spread"),
                         emitter.aimSpread, 0.0, 720.0, 1,
                         [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec) { spec.aimSpread = static_cast<float>(value); });
                         },
                         trText("danmaku.inspector.degreesSuffix", "°"));
        addSpinBox(trText("danmaku.inspector.emitter.aimLeadTicks", "Aim lead"),
                   emitter.aimLeadTicks, 0, 600,
                   [mutate](int value) { mutate([value](EmitterSpec &spec) { spec.aimLeadTicks = value; }); },
                   trText("danmaku.inspector.ticksSuffix", " ticks"));
    }

    // =============================================================================
    // Origin
    // =============================================================================

    void DanmakuInspector::buildEmitterOrigin(int emitterIndex, const EmitterSpec &emitter)
    {
        addSection(trText("danmaku.inspector.section.origin", "Origin"));
        const EmitterMutator mutate = emitterMutator(*module_, emitterIndex);
        addVector2(trText("danmaku.inspector.emitter.origin", "Origin offset"),
                   QPointF(emitter.origin.x, emitter.origin.y), -4096.0, 4096.0,
                   [mutate](const QPointF &value)
                   {
                       mutate([value](EmitterSpec &spec)
                       {
                           spec.origin = vstg::Vec2f{
                               static_cast<float>(value.x()),
                               static_cast<float>(value.y())
                           };
                       });
                   });
    }

    // =============================================================================
    // Bullet
    // =============================================================================

    void DanmakuInspector::buildBulletSection(int emitterIndex, const EmitterSpec &emitter)
    {
        addSection(trText("danmaku.inspector.section.bullet", "Bullet"));
        const EmitterMutator mutate = emitterMutator(*module_, emitterIndex);
        addWidgetRow(
            trText("danmaku.inspector.bullet.sprite", "Sprite"),
            danmakueditor::makeTextureCombo(
                this, module_->textureIds(), danmakueditor::qs(emitter.bullet.sprite),
                [mutate](const QString &value)
                {
                    mutate([value](EmitterSpec &spec) { spec.bullet.sprite = value.toStdString(); });
                }));
        addColor(trText("danmaku.inspector.bullet.color", "Colour"),
                 danmakueditor::toQColor(emitter.bullet.color), [mutate](const QColor &value)
                 {
                     mutate([value](EmitterSpec &spec) { spec.bullet.color = danmakueditor::toColor(value); });
                 });
        addDoubleSpinBox(trText("danmaku.inspector.bullet.size", "Size"), emitter.bullet.size, 0.1,
                         512.0, 2, [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec) { spec.bullet.size = static_cast<float>(value); });
                         });
        addDoubleSpinBox(trText("danmaku.inspector.bullet.hitbox", "Hitbox"),
                         emitter.bullet.hitbox, 0.0, 256.0, 2,
                         [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec) { spec.bullet.hitbox = static_cast<float>(value); });
                         });
        addDoubleSpinBox(trText("danmaku.inspector.bullet.graze", "Graze radius"),
                         emitter.bullet.grazeRadius, 0.0, 512.0, 2,
                         [mutate](double value)
                         {
                             mutate([value](EmitterSpec &spec)
                             {
                                 spec.bullet.grazeRadius = static_cast<float>(value);
                             });
                         });
        addSpinBox(trText("danmaku.inspector.bullet.lifetime", "Lifetime"),
                   emitter.bullet.lifetime, 0, 360000,
                   [mutate](int value) { mutate([value](EmitterSpec &spec) { spec.bullet.lifetime = value; }); },
                   trText("danmaku.inspector.ticksSuffix", " ticks"));
        addWidgetRow(
            trText("danmaku.inspector.bullet.shape", "Bullet shape"),
            danmakueditor::makeIdCombo(
                this,
                idEntries(module_->shapeIds(), [this](const QString &id) { return module_->localizedShapeName(id); }),
                danmakueditor::qs(emitter.bullet.shapeId),
                trText("danmaku.inspector.none", "— none —"),
                [mutate](const QString &value)
                {
                    mutate([value](EmitterSpec &spec) { spec.bullet.shapeId = value.toStdString(); });
                }));
    }

    // =============================================================================
    // Schema-v2 references
    // =============================================================================

    void DanmakuInspector::buildReferenceSection(int emitterIndex, const EmitterSpec &emitter)
    {
        addSection(trText("danmaku.inspector.section.references", "Advanced references"));
        const EmitterMutator mutate = emitterMutator(*module_, emitterIndex);
        const QString none = trText("danmaku.inspector.none", "— none —");
        addWidgetRow(
            trText("danmaku.inspector.reference.shape", "Shape"),
            danmakueditor::makeIdCombo(
                this,
                idEntries(module_->shapeIds(), [this](const QString &id) { return module_->localizedShapeName(id); }),
                danmakueditor::qs(emitter.shapeId), none,
                [mutate](const QString &value)
                {
                    mutate([value](EmitterSpec &spec) { spec.shapeId = value.toStdString(); });
                }));
        addWidgetRow(
            trText("danmaku.inspector.reference.motion", "Motion"),
            danmakueditor::makeIdCombo(
                this,
                idEntries(module_->motionIds(), [this](const QString &id) { return module_->localizedMotionName(id); }),
                danmakueditor::qs(emitter.motionId), none,
                [mutate](const QString &value)
                {
                    mutate([value](EmitterSpec &spec) { spec.motionId = value.toStdString(); });
                }));
        addWidgetRow(
            trText("danmaku.inspector.reference.laser", "Laser"),
            danmakueditor::makeIdCombo(
                this,
                idEntries(module_->laserIds(), [this](const QString &id) { return module_->localizedLaserName(id); }),
                danmakueditor::qs(emitter.laserId), none,
                [mutate](const QString &value)
                {
                    mutate([value](EmitterSpec &spec) { spec.laserId = value.toStdString(); });
                }));
        addWidgetRow(
            trText("danmaku.inspector.reference.advanced", "Advanced bullet"),
            danmakueditor::makeIdCombo(
                this,
                idEntries(module_->advancedIds(), [this](const QString &id)
                {
                    return module_->localizedAdvancedName(id);
                }),
                danmakueditor::qs(emitter.advancedId), none,
                [mutate](const QString &value)
                {
                    mutate([value](EmitterSpec &spec) { spec.advancedId = value.toStdString(); });
                }));
    }

    // =============================================================================
    // Reference warnings
    // =============================================================================

    void DanmakuInspector::buildEmitterIssues(int emitterIndex)
    {
        const QStringList messages = module_->emitterIssueMessages(emitterIndex);
        if (messages.isEmpty()) { return; }
        QLabel *label = addLabelRow(trText("danmaku.inspector.warnings", "Warnings"),
                                    messages.join(QLatin1Char('\n')));
        label->setWordWrap(true);
        const ThemeManager *theme = module_->theme();
        const QColor warning = theme != nullptr
                                   ? theme->color(ThemeColorRole::Warning)
                                   : QColor(QStringLiteral("#e0a030"));
        label->setStyleSheet(QStringLiteral("color: %1;").arg(warning.name()));
    }
} // namespace vstg::designer
