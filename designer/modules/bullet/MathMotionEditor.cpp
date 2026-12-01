#include "modules/bullet/MathMotionEditor.hpp"

#include <QComboBox>
#include <QFormLayout>
#include <QFont>
#include <QFontDatabase>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QTextCursor>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "framework/mathexpr/Expression.hpp"
#include "modules/bullet/BulletEditorSupport.hpp"
#include "modules/bullet/CurvePlot.hpp"
#include "modules/bullet/LocalizedTextEdit.hpp"

namespace vstg::designer::bullet
{
    namespace
    {
        using vstg::data::BulletMotion;
        using vstg::data::MotionKind;
        using mathexpr::EvalContext;
        using mathexpr::Expression;

        struct SlotInfo
        {
            const char *key;
            const char *fallback;
        };

        constexpr std::array<SlotInfo, 6> kSlotInfos{
            {
                {"bullet.motion.slot.speed", "Speed"},
                {"bullet.motion.slot.angle", "Angle"},
                {"bullet.motion.slot.accel", "Acceleration"},
                {"bullet.motion.slot.x", "X position"},
                {"bullet.motion.slot.y", "Y position"},
                {"bullet.motion.slot.size", "Size"},
            }
        };

        struct KindInfo
        {
            MotionKind kind;
            const char *key;
            const char *fallback;
        };

        constexpr std::array<KindInfo, 6> kKinds{
            {
                {MotionKind::Linear, "bullet.motion.kind.linear", "Linear"},
                {MotionKind::Accelerate, "bullet.motion.kind.accelerate", "Accelerate"},
                {MotionKind::Curve, "bullet.motion.kind.curve", "Curve"},
                {MotionKind::Sinusoidal, "bullet.motion.kind.sinusoidal", "Sinusoidal"},
                {MotionKind::Homing, "bullet.motion.kind.homing", "Homing"},
                {MotionKind::Parametric, "bullet.motion.kind.parametric", "Parametric"},
            }
        };

        struct Preset
        {
            const char *key;
            const char *fallback;
            std::array<const char *, 6> expressions;
        };

        constexpr std::array<Preset, 6> kPresets{
            {
                {
                    "bullet.motion.preset.spiral", "Spiral",
                    {{"3.0", "t * 6", "", "", "", ""}}
                },
                {
                    "bullet.motion.preset.sine", "Sine wave",
                    {{"3.2", "90 + 40 * sin(t * 0.09)", "", "", "", ""}}
                },
                {
                    "bullet.motion.preset.accelerating", "Accelerating",
                    {{"1.2", "90", "0.02", "", "", ""}}
                },
                {
                    "bullet.motion.preset.aimed", "Aimed spread",
                    {
                        {
                            "3.5", "atan2(playerY - y, playerX - x) * 180 / pi + 18 * (count - 1)", "", "", "",
                            ""
                        }
                    }
                },
                {
                    "bullet.motion.preset.orbit", "Parametric orbit",
                    {{"0", "0", "", "480 + 140 * cos(t * 0.05)", "300 + 140 * sin(t * 0.05)", ""}}
                },
                {
                    "bullet.motion.preset.pulse", "Pulsing size",
                    {{"2.6", "90", "", "", "", "12 + 4 * sin(t * 0.15)"}}
                },
            }
        };

        QString expressionForSlot(const BulletMotion &motion, int slot)
        {
            switch (slot)
            {
                case 0: return QString::fromStdString(motion.speedExpression);
                case 1: return QString::fromStdString(motion.angleExpression);
                case 2: return QString::fromStdString(motion.accelExpression);
                case 3: return QString::fromStdString(motion.xExpression);
                case 4: return QString::fromStdString(motion.yExpression);
                case 5: return QString::fromStdString(motion.sizeExpression);
                default: return {};
            }
        }

        void setExpressionForSlot(BulletMotion &motion, int slot, const std::string &value)
        {
            switch (slot)
            {
                case 0: motion.speedExpression = value;
                    break;
                case 1: motion.angleExpression = value;
                    break;
                case 2: motion.accelExpression = value;
                    break;
                case 3: motion.xExpression = value;
                    break;
                case 4: motion.yExpression = value;
                    break;
                case 5: motion.sizeExpression = value;
                    break;
                default: break;
            }
        }

        QString normalizedExpression(const QString &text) { return text.simplified(); }

        // Compiles one authoring buffer. `lowered` receives the plain expression that is
        // stored in the document (for LaTeX buffers this is the lowered form).
        bool compileBuffer(const QString &text, bool latex, QString *error, QString *lowered,
                           Expression *expression)
        {
            const QString trimmed = text.trimmed();
            if (trimmed.isEmpty())
            {
                if (error != nullptr) error->clear();
                if (lowered != nullptr) lowered->clear();
                if (expression != nullptr) *expression = Expression{};
                return true;
            }
            std::string conversionError;
            if (latex)
            {
                const std::string plain = mathexpr::latexToExpression(trimmed.toStdString(), &conversionError);
                if (!conversionError.empty())
                {
                    if (error != nullptr) *error = QString::fromStdString(conversionError);
                    return false;
                }
                std::string compileError;
                Expression compiled = Expression::compile(plain, &compileError);
                if (!compiled.valid())
                {
                    if (error != nullptr)
                    {
                        *error = compileError.empty()
                                     ? QString::fromStdString(compiled.error())
                                     : QString::fromStdString(compileError);
                    }
                    return false;
                }
                if (lowered != nullptr) *lowered = QString::fromStdString(plain);
                if (expression != nullptr) *expression = std::move(compiled);
                return true;
            }
            std::string compileError;
            Expression compiled = Expression::compile(trimmed.toStdString(), &compileError);
            if (!compiled.valid())
            {
                if (error != nullptr)
                {
                    *error = compileError.empty()
                                 ? QString::fromStdString(compiled.error())
                                 : QString::fromStdString(compileError);
                }
                return false;
            }
            if (lowered != nullptr) *lowered = trimmed;
            if (expression != nullptr) *expression = std::move(compiled);
            return true;
        }
    } // namespace

    MathMotionEditor::MathMotionEditor(BulletEditorHost &host, DocumentAccessor document,
                                       QWidget *parent)
        : QWidget(parent), host_(&host), document_(std::move(document)),
          ui_(std::make_unique<BulletUi>(host.i18n))
    {
        buildUi();
        loadDocument();
    }

    MathMotionEditor::~MathMotionEditor() = default;

    QString MathMotionEditor::slotLabel(int index) const
    {
        if (index < 0 || index >= SlotCount) return {};
        return ui_->tr(QString::fromLatin1(kSlotInfos[static_cast<size_t>(index)].key),
                       QString::fromLatin1(kSlotInfos[static_cast<size_t>(index)].fallback));
    }

    int MathMotionEditor::sampledTicks() const { return ticksSpin_ != nullptr ? ticksSpin_->value() : 240; }

    void MathMotionEditor::buildUi()
    {
        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(0, 0, 0, 0);
        outer->setSpacing(0);

        auto *scroll = new QScrollArea(this);
        scroll->setObjectName(QStringLiteral("bulletMathScroll"));
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        outer->addWidget(scroll);

        auto *content = new QWidget(scroll);
        content->setObjectName(QStringLiteral("bulletMathContent"));
        scroll->setWidget(content);
        auto *layout = new QVBoxLayout(content);
        layout->setContentsMargins(8, 8, 8, 8);
        layout->setSpacing(6);

        const auto makeLabel = [this, content](const char *key, const char *fallback)
        {
            auto *label = new QLabel(content);
            ui_->bind(label, QString::fromLatin1(key), QString::fromUtf8(fallback));
            return label;
        };

        // ---- Document header -------------------------------------------------
        auto *headerForm = new QFormLayout();
        headerForm->setContentsMargins(0, 0, 0, 0);
        headerForm->setHorizontalSpacing(8);
        headerForm->setVerticalSpacing(4);
        headerForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

        nameEdit_ = new LocalizedTextEdit(host_->i18n, content);
        headerForm->addRow(makeLabel("bullet.motion.name", "Name"), nameEdit_);
        connect(nameEdit_, &LocalizedTextEdit::edited, this, [this]()
        {
            if (auto *motion = document_())
            {
                motion->name = nameEdit_->text();
                host_->notifyEdited();
                emit documentChanged();
            }
        });

        kindCombo_ = new QComboBox(content);
        QStringList kindKeys;
        QStringList kindFallbacks;
        for (const KindInfo &info: kKinds)
        {
            kindKeys << QString::fromLatin1(info.key);
            kindFallbacks << QString::fromLatin1(info.fallback);
        }
        ui_->bindCombo(kindCombo_, kindKeys, kindFallbacks);
        headerForm->addRow(makeLabel("bullet.motion.kind", "Motion kind"), kindCombo_);
        connect(kindCombo_, &QComboBox::currentIndexChanged, this, [this](int index)
        {
            if (auto *motion = document_())
            {
                motion->kind = kKinds[static_cast<size_t>(std::clamp(index, 0, 5))].kind;
                host_->notifyEdited();
                emit documentChanged();
            }
        });

        idLabel_ = new QLabel(content);
        idLabel_->setTextFormat(Qt::PlainText);
        idLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        headerForm->addRow(makeLabel("bullet.common.id", "Id"), idLabel_);

        usageLabel_ = new QLabel(content);
        usageLabel_->setTextFormat(Qt::PlainText);
        usageLabel_->setWordWrap(true);
        headerForm->addRow(makeLabel("bullet.common.usedBy", "Referenced by"), usageLabel_);
        layout->addLayout(headerForm);

        // ---- Slot / mode / editor -------------------------------------------
        auto *section = makeLabel("bullet.motion.section.expressions", "Motion expressions");
        QFont sectionFont = section->font();
        sectionFont.setBold(true);
        section->setFont(sectionFont);
        layout->addWidget(section);

        auto *slotRow = new QHBoxLayout();
        slotRow->setContentsMargins(0, 0, 0, 0);
        slotRow->setSpacing(4);
        slotCombo_ = new QComboBox(content);
        slotCombo_->setObjectName(QStringLiteral("bulletMotionSlotCombo"));
        QStringList slotKeys;
        QStringList slotFallbacks;
        for (const SlotInfo &info: kSlotInfos)
        {
            slotKeys << QString::fromLatin1(info.key);
            slotFallbacks << QString::fromLatin1(info.fallback);
        }
        ui_->bindCombo(slotCombo_, slotKeys, slotFallbacks);
        slotRow->addWidget(slotCombo_, 1);

        modeCombo_ = new QComboBox(content);
        modeCombo_->setObjectName(QStringLiteral("bulletMotionModeCombo"));
        ui_->bindCombo(modeCombo_,
                       {
                           "bullet.motion.mode.expression",
                           "bullet.motion.mode.latex"
                       },
                       {"Expression", "LaTeX"});
        slotRow->addWidget(modeCombo_);
        layout->addLayout(slotRow);

        auto *presetRow = new QHBoxLayout();
        presetRow->setContentsMargins(0, 0, 0, 0);
        presetRow->setSpacing(4);
        presetCombo_ = new QComboBox(content);
        presetCombo_->setObjectName(QStringLiteral("bulletMotionPresetCombo"));
        QStringList presetKeys;
        QStringList presetFallbacks;
        for (const Preset &preset: kPresets)
        {
            presetKeys << QString::fromLatin1(preset.key);
            presetFallbacks << QString::fromLatin1(preset.fallback);
        }
        ui_->bindCombo(presetCombo_, presetKeys, presetFallbacks);
        presetRow->addWidget(presetCombo_, 1);
        presetButton_ = new QPushButton(content);
        presetButton_->setObjectName(QStringLiteral("bulletMotionPresetButton"));
        ui_->bind(presetButton_, "bullet.motion.loadPreset",
                  "Load preset");
        presetRow->addWidget(presetButton_);
        layout->addLayout(presetRow);
        connect(presetButton_, &QPushButton::clicked, this, [this]() { loadPreset(presetCombo_->currentIndex()); });

        editor_ = new QPlainTextEdit(content);
        editor_->setObjectName(QStringLiteral("bulletMotionExpression"));
        editor_->setMinimumHeight(78);
        editor_->setMaximumHeight(150);
        editor_->setTabChangesFocus(true);
        editor_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        editor_->setPlaceholderText(QStringLiteral("4 + sin(t * 0.05) * 2"));
        layout->addWidget(editor_);

        statusLabel_ = new QLabel(content);
        statusLabel_->setObjectName(QStringLiteral("bulletMotionStatus"));
        statusLabel_->setWordWrap(true);
        statusLabel_->setTextFormat(Qt::PlainText);
        layout->addWidget(statusLabel_);

        // ---- Reference panel -------------------------------------------------
        referenceTabs_ = new QTabWidget(content);
        referenceTabs_->setMaximumHeight(150);
        auto *variables = new QListWidget(referenceTabs_);
        variables->setObjectName(QStringLiteral("bulletMathVariables"));
        for (const std::string &name: mathexpr::knownVariables()) { variables->addItem(QString::fromStdString(name)); }
        auto *functions = new QListWidget(referenceTabs_);
        functions->setObjectName(QStringLiteral("bulletMathFunctions"));
        for (const std::string &name: mathexpr::knownFunctions()) { functions->addItem(QString::fromStdString(name)); }
        referenceTabs_->addTab(variables, QString());
        referenceTabs_->addTab(functions, QString());
        referenceTabs_->setTabText(0, ui_->tr("bullet.motion.variables", "Variables"));
        referenceTabs_->setTabText(1, ui_->tr("bullet.motion.functions", "Functions"));
        connect(variables, &QListWidget::itemClicked, this, [this](QListWidgetItem *item)
        {
            if (item != nullptr && editor_ != nullptr)
            {
                editor_->setFocus();
                editor_->insertPlainText(item->text());
            }
        });
        connect(functions, &QListWidget::itemClicked, this, [this](QListWidgetItem *item)
        {
            if (item == nullptr || editor_ == nullptr) return;
            editor_->setFocus();
            insertReference(item->text(), true);
        });
        layout->addWidget(referenceTabs_);

        // ---- Curve plot ------------------------------------------------------
        auto *plotHeader = new QHBoxLayout();
        plotHeader->setContentsMargins(0, 0, 0, 0);
        plotHeader->setSpacing(6);
        plotHeader->addWidget(makeLabel("bullet.motion.curve", "Sampled curve"), 1);
        ticksSpin_ = new QSpinBox(content);
        ticksSpin_->setObjectName(QStringLiteral("bulletMotionTicks"));
        ticksSpin_->setRange(2, 20000);
        ticksSpin_->setValue(240);
        ticksSpin_->setSuffix(ui_->tr("bullet.common.ticksSuffix", " ticks"));
        ticksSpin_->setToolTip(ui_->tr("bullet.motion.ticksHint",
                                       "Number of ticks sampled for the curve plot"));
        plotHeader->addWidget(ticksSpin_);
        layout->addLayout(plotHeader);

        plot_ = new CurvePlot(content);
        plot_->setEmptyText(ui_->tr("bullet.motion.plotEmpty",
                                    "Type an expression to see its curve."));
        plot_->setTheme(host_->theme);
        layout->addWidget(plot_);
        connect(ticksSpin_, &QSpinBox::valueChanged, this, [this](int) { updateValidation(); });

        // ---- C++ output ------------------------------------------------------
        layout->addWidget(makeLabel("bullet.motion.cppOutput", "Generated C++"));
        cppOutput_ = new QPlainTextEdit(content);
        cppOutput_->setObjectName(QStringLiteral("bulletMotionCpp"));
        cppOutput_->setReadOnly(true);
        cppOutput_->setMinimumHeight(54);
        cppOutput_->setMaximumHeight(90);
        cppOutput_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        layout->addWidget(cppOutput_);

        // ---- Buttons ---------------------------------------------------------
        auto *buttons = new QHBoxLayout();
        buttons->setContentsMargins(0, 2, 0, 0);
        buttons->setSpacing(4);
        applyButton_ = new QPushButton(content);
        applyButton_->setObjectName(QStringLiteral("bulletMotionApply"));
        ui_->bind(applyButton_, "bullet.motion.apply", "Apply");
        revertButton_ = new QPushButton(content);
        revertButton_->setObjectName(QStringLiteral("bulletMotionRevert"));
        ui_->bind(revertButton_, "bullet.motion.revert", "Revert");
        selfTestButton_ = new QPushButton(content);
        selfTestButton_->setObjectName(QStringLiteral("bulletMotionSelfTest"));
        ui_->bind(selfTestButton_, "bullet.motion.selfTest",
                  "Run self-test");
        buttons->addWidget(applyButton_);
        buttons->addWidget(revertButton_);
        buttons->addStretch(1);
        buttons->addWidget(selfTestButton_);
        layout->addLayout(buttons);
        connect(applyButton_, &QPushButton::clicked, this, &MathMotionEditor::apply);
        connect(revertButton_, &QPushButton::clicked, this, &MathMotionEditor::revert);
        connect(selfTestButton_, &QPushButton::clicked, this, &MathMotionEditor::runSelfTest);

        hintLabel_ = new QLabel(content);
        hintLabel_->setWordWrap(true);
        ui_->bind(hintLabel_, "bullet.motion.hint",
                  "Variables: t, tick, speed, angle, x, y, playerX, playerY, size, "
                  "count. LaTeX slots are lowered to the same expressions by the "
                  "math engine; Apply stores all six slots in the document.");
        layout->addWidget(hintLabel_);
        layout->addStretch(1);

        connect(slotCombo_, &QComboBox::currentIndexChanged, this,
                &MathMotionEditor::onSlotChanged);
        connect(modeCombo_, &QComboBox::currentIndexChanged, this,
                &MathMotionEditor::onModeChanged);
        connect(editor_, &QPlainTextEdit::textChanged, this, &MathMotionEditor::onTextChanged);
    }

    void MathMotionEditor::loadDocument() { refreshFromDocument(); }

    void MathMotionEditor::refreshFromDocument()
    {
        BulletMotion *motion = document_();
        const QSignalBlocker slotBlocker(slotCombo_);
        const QSignalBlocker modeBlocker(modeCombo_);
        const QSignalBlocker kindBlocker(kindCombo_);

        if (motion == nullptr)
        {
            nameEdit_->setText(vstg::data::LocalizedText{});
            kindCombo_->setCurrentIndex(0);
            idLabel_->setText(ui_->tr("bullet.common.noDocument", "(no document)"));
            usageLabel_->clear();
            for (SlotBuffer &buffer: slots_) buffer = SlotBuffer{};
            activeSlot_ = SlotSpeed;
            slotCombo_->setCurrentIndex(activeSlot_);
            modeCombo_->setCurrentIndex(0);
            editor_->setPlainText(QString());
            editor_->setEnabled(false);
            applyButton_->setEnabled(false);
            revertButton_->setEnabled(false);
            valid_ = false;
            errorText_.clear();
            loweredText_.clear();
            cppText_.clear();
            statusLabel_->setStyleSheet(QString());
            statusLabel_->setText(ui_->tr("bullet.common.noDocument",
                                          "(no document selected)"));
            plot_->setInvalidMessage(statusLabel_->text());
            cppOutput_->setPlainText(QString());
            return;
        }

        editor_->setEnabled(true);
        applyButton_->setEnabled(true);
        revertButton_->setEnabled(true);

        nameEdit_->setText(motion->name);
        for (size_t index = 0; index < kKinds.size(); ++index)
        {
            if (kKinds[index].kind == motion->kind)
            {
                kindCombo_->setCurrentIndex(static_cast<int>(index));
                break;
            }
        }
        idLabel_->setText(QString::fromStdString(motion->id));
        usageLabel_->setText(usageSummary(*host_, vstg::data::DocumentType::BulletMotion,
                                          QString::fromStdString(motion->id)));

        for (int slot = 0; slot < SlotCount; ++slot)
        {
            slots_[static_cast<size_t>(slot)].text = expressionForSlot(*motion, slot);
            slots_[static_cast<size_t>(slot)].latex = false;
        }
        activeSlot_ = SlotSpeed;
        // The document stores one LaTeX source; associate it with the slot whose
        // expression is exactly its lowered form ("when latexSource matches").
        if (!motion->latexSource.empty())
        {
            std::string error;
            const QString lowered = QString::fromStdString(
                mathexpr::latexToExpression(motion->latexSource, &error));
            if (error.empty() && !lowered.trimmed().isEmpty())
            {
                for (int slot = 0; slot < SlotCount; ++slot)
                {
                    if (normalizedExpression(slots_[static_cast<size_t>(slot)].text) ==
                        normalizedExpression(lowered))
                    {
                        slots_[static_cast<size_t>(slot)].text =
                                QString::fromStdString(motion->latexSource);
                        slots_[static_cast<size_t>(slot)].latex = true;
                        activeSlot_ = slot;
                        break;
                    }
                }
            }
        }
        slotCombo_->setCurrentIndex(activeSlot_);
        loadActiveSlot();
    }

    void MathMotionEditor::loadActiveSlot()
    {
        const SlotBuffer &buffer = slots_[static_cast<size_t>(activeSlot_)];
        {
            const QSignalBlocker blocker(modeCombo_);
            modeCombo_->setCurrentIndex(buffer.latex ? 1 : 0);
        }
        {
            const QSignalBlocker blocker(editor_);
            editor_->setPlainText(buffer.text);
        }
        updateValidation();
    }

    void MathMotionEditor::storeActiveSlot()
    {
        if (activeSlot_ < 0 || activeSlot_ >= SlotCount || editor_ == nullptr) return;
        slots_[static_cast<size_t>(activeSlot_)].text = editor_->toPlainText();
    }

    void MathMotionEditor::onSlotChanged(int index)
    {
        if (index < 0 || index >= SlotCount || index == activeSlot_) return;
        storeActiveSlot();
        activeSlot_ = index;
        loadActiveSlot();
    }

    void MathMotionEditor::onModeChanged(int index)
    {
        if (editor_ == nullptr) return;
        const bool latex = index == 1;
        SlotBuffer &buffer = slots_[static_cast<size_t>(activeSlot_)];
        if (buffer.latex == latex) return;
        const QString current = editor_->toPlainText();
        if (!latex)
        {
            // LaTeX -> expression: lower the current source so the plain slot is
            // immediately usable by the engine.
            std::string error;
            const QString lowered = QString::fromStdString(
                mathexpr::latexToExpression(current.trimmed().toStdString(), &error));
            buffer.text = error.empty() ? lowered : current;
        } else { buffer.text = current; }
        buffer.latex = latex;
        {
            const QSignalBlocker blocker(editor_);
            editor_->setPlainText(buffer.text);
        }
        updateValidation();
    }

    void MathMotionEditor::onTextChanged()
    {
        if (editor_ == nullptr) return;
        slots_[static_cast<size_t>(activeSlot_)].text = editor_->toPlainText();
        updateValidation();
    }

    void MathMotionEditor::updateValidation()
    {
        if (editor_ == nullptr) return;
        const SlotBuffer &buffer = slots_[static_cast<size_t>(activeSlot_)];
        const QString source = editor_->toPlainText();
        const bool empty = source.trimmed().isEmpty();
        QString error;
        QString lowered;
        Expression expression;
        valid_ = compileBuffer(source, buffer.latex, &error, &lowered, &expression);
        errorText_ = error;
        loweredText_ = lowered;

        if (!valid_)
        {
            statusLabel_->setStyleSheet(QStringLiteral("color: #e05a5a;"));
            statusLabel_->setText(
                ui_->tr("bullet.motion.parseError", "Parse error: %1").arg(error));
            cppOutput_->setPlainText(QStringLiteral("0.0"));
            plot_->setInvalidMessage(
                ui_->tr("bullet.motion.invalidPlot", "Expression is invalid."));
            cppText_.clear();
            updateOutputs();
            return;
        }

        cppText_ = empty ? QStringLiteral("0.0") : QString::fromStdString(expression.toCpp());
        statusLabel_->setStyleSheet(QStringLiteral("color: #6fbf7f;"));
        if (empty)
        {
            statusLabel_->setText(ui_->tr("bullet.motion.emptyExpression",
                                          "Empty expression — neutral (no effect)."));
            plot_->setEmptyText(ui_->tr("bullet.motion.plotEmpty",
                                        "Type an expression to see its curve."));
            plot_->setCurve({}, 0, sampledTicks());
        } else if (buffer.latex)
        {
            statusLabel_->setText(
                ui_->tr("bullet.motion.latexOk", "LaTeX recognised → %1")
                .arg(lowered));
            samplePlot(expression);
        } else
        {
            statusLabel_->setText(ui_->tr("bullet.motion.expressionOk",
                                          "Expression valid."));
            samplePlot(expression);
        }
        updateOutputs();
    }

    void MathMotionEditor::samplePlot(const Expression &expression)
    {
        const int ticks = sampledTicks();
        QVector<QPointF> samples;
        samples.reserve(ticks + 1);
        EvalContext context;
        // A plausible in-flight context so slots that read the other variables
        // (e.g. atan2(playerY - y, playerX - x)) plot something meaningful.
        context.speed = 3.0;
        context.angle = 90.0;
        context.x = 480.0;
        context.y = 200.0;
        context.playerX = 480.0;
        context.playerY = 640.0;
        context.size = 12.0;
        context.count = 1.0;
        for (int tick = 0; tick <= ticks; ++tick)
        {
            context.t = tick;
            context.tick = tick;
            const double value = expression.evaluate(context);
            samples.append(QPointF(tick, std::isfinite(value) ? value : 0.0));
        }
        plot_->setCurve(samples, 0, ticks);
    }

    void MathMotionEditor::updateOutputs()
    {
        if (cppOutput_ != nullptr) cppOutput_->setPlainText(cppText_);
        if (plot_ != nullptr)
        {
            const QString mode = slots_[static_cast<size_t>(activeSlot_)].latex
                                     ? ui_->tr("bullet.motion.mode.latex", "LaTeX")
                                     : ui_->tr("bullet.motion.mode.expression",
                                               "Expression");
            plot_->setTitle(QStringLiteral("%1  —  %2").arg(slotLabel(activeSlot_), mode));
        }
    }

    void MathMotionEditor::apply()
    {
        BulletMotion *motion = document_();
        if (motion == nullptr) return;

        // Validate every slot before writing anything so a typo cannot corrupt the
        // other five expressions.
        std::array<QString, SlotCount> lowered;
        for (int slot = 0; slot < SlotCount; ++slot)
        {
            const SlotBuffer &buffer = slots_[static_cast<size_t>(slot)];
            QString error;
            QString plain;
            if (!compileBuffer(buffer.text, buffer.latex, &error, &plain, nullptr))
            {
                QMessageBox::warning(
                    this, ui_->tr("bullet.motion.applyTitle", "Cannot apply expressions"),
                    ui_->tr("bullet.motion.slotInvalid",
                            "Slot \"%1\" is invalid:\n%2")
                    .arg(slotLabel(slot), error));
                return;
            }
            lowered[static_cast<size_t>(slot)] = plain;
        }
        for (int slot = 0; slot < SlotCount; ++slot)
        {
            setExpressionForSlot(*motion, slot, lowered[static_cast<size_t>(slot)].toStdString());
        }
        // Preserve the LaTeX authoring source when the active slot is LaTeX-authored.
        const SlotBuffer &active = slots_[static_cast<size_t>(activeSlot_)];
        if (active.latex && !lowered[static_cast<size_t>(activeSlot_)].isEmpty())
        {
            motion->latexSource = active.text.trimmed().toStdString();
        } else { motion->latexSource.clear(); }
        host_->notifyEdited();
        emit documentChanged();
        host_->showStatus(ui_->tr("bullet.motion.applied",
                                  "Motion expressions applied to the document."));
    }

    void MathMotionEditor::revert()
    {
        refreshFromDocument();
        host_->showStatus(ui_->tr("bullet.motion.reverted",
                                  "Reverted to the document's expressions."));
    }

    void MathMotionEditor::insertReference(const QString &text, bool opensCall)
    {
        if (editor_ == nullptr) return;
        QTextCursor cursor = editor_->textCursor();
        if (opensCall)
        {
            // Functions are inserted as `name(|)` with the caret inside the call.
            cursor.insertText(text + QLatin1Char('('));
            cursor.insertText(QStringLiteral(")"));
            cursor.movePosition(QTextCursor::Left);
        } else { cursor.insertText(text); }
        editor_->setTextCursor(cursor);
        editor_->setFocus();
    }

    void MathMotionEditor::loadPreset(int index)
    {
        if (index < 0 || index >= static_cast<int>(kPresets.size())) return;
        storeActiveSlot();
        const Preset &preset = kPresets[static_cast<size_t>(index)];
        for (int slot = 0; slot < SlotCount; ++slot)
        {
            slots_[static_cast<size_t>(slot)].text =
                    QString::fromLatin1(preset.expressions[static_cast<size_t>(slot)]);
            slots_[static_cast<size_t>(slot)].latex = false;
        }
        loadActiveSlot();
        host_->showStatus(ui_->tr("bullet.motion.presetLoaded",
                                  "Preset \"%1\" loaded — press Apply to store it.")
            .arg(ui_->tr(QString::fromLatin1(preset.key),
                         QString::fromLatin1(preset.fallback))));
    }

    void MathMotionEditor::runSelfTest()
    {
        const std::vector<std::string> failures = mathexpr::selfTest();
        if (failures.empty())
        {
            QMessageBox::information(
                this, ui_->tr("bullet.motion.selfTestTitle", "Math self-test"),
                ui_->tr("bullet.motion.selfTestPassed",
                        "mathexpr self-test passed: every parser, LaTeX lowering and "
                        "evaluation case is green."));
            return;
        }
        QString detail;
        for (const std::string &failure: failures) { detail += QString::fromStdString(failure) + QLatin1Char('\n'); }
        if (detail.size() > 4000) detail.truncate(4000);
        QMessageBox::warning(
            this, ui_->tr("bullet.motion.selfTestTitle", "Math self-test"),
            ui_->tr("bullet.motion.selfTestFailed", "mathexpr reported failures:\n%1")
            .arg(detail));
    }

    void MathMotionEditor::retranslate()
    {
        if (ui_ == nullptr) return;
        ui_->retranslate();
        if (referenceTabs_ != nullptr)
        {
            referenceTabs_->setTabText(0,
                                       ui_->tr("bullet.motion.variables", "Variables"));
            referenceTabs_->setTabText(1,
                                       ui_->tr("bullet.motion.functions", "Functions"));
        }
        if (ticksSpin_ != nullptr) { ticksSpin_->setSuffix(ui_->tr("bullet.common.ticksSuffix", " ticks")); }
        if (plot_ != nullptr)
        {
            plot_->setEmptyText(ui_->tr("bullet.motion.plotEmpty",
                                        "Type an expression to see its curve."));
        }
        updateValidation();
    }
} // namespace vstg::designer::bullet
