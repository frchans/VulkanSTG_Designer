#include "modules/bullet/ShapeEditor.hpp"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "framework/mathexpr/Expression.hpp"
#include "framework/widgets/PropertyGrid.hpp"
#include "modules/bullet/BulletEditorSupport.hpp"
#include "modules/bullet/LocalizedTextEdit.hpp"
#include "modules/bullet/TexturePicker.hpp"

namespace vstg::designer::bullet
{
    namespace
    {
        using vstg::data::BulletShape;
        using vstg::data::ShapeKind;

        struct KindInfo
        {
            ShapeKind kind;
            const char *key;
            const char *fallback;
        };

        constexpr std::array<KindInfo, 7> kKinds{
            {
                {ShapeKind::Texture, "bullet.shape.kind.texture", "Texture"},
                {ShapeKind::Circle, "bullet.shape.kind.circle", "Circle"},
                {ShapeKind::Ellipse, "bullet.shape.kind.ellipse", "Ellipse"},
                {ShapeKind::Polygon, "bullet.shape.kind.polygon", "Polygon"},
                {ShapeKind::Ring, "bullet.shape.kind.ring", "Ring"},
                {ShapeKind::Star, "bullet.shape.kind.star", "Star"},
                {ShapeKind::Capsule, "bullet.shape.kind.capsule", "Capsule"},
            }
        };

        int kindIndex(ShapeKind kind)
        {
            for (size_t i = 0; i < kKinds.size(); ++i) { if (kKinds[i].kind == kind) return static_cast<int>(i); }
            return 0;
        }
    } // namespace

    ShapeEditor::ShapeEditor(BulletEditorHost &host, DocumentAccessor document, QWidget *parent)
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

    ShapeEditor::~ShapeEditor() = default;

    void ShapeEditor::loadDocument() { rebuild(); }

    void ShapeEditor::retranslate()
    {
        if (ui_ != nullptr) ui_->retranslate();
        rebuild();
    }

    void ShapeEditor::rebuild()
    {
        if (grid_ == nullptr) return;
        grid_->clear();
        pointsTable_ = nullptr;
        generatorError_ = nullptr;
        BulletShape *shape = document_();
        grid_->setEnabledIf([this]() { return document_() != nullptr; });
        if (shape == nullptr)
        {
            grid_->addLabelRow(
                ui_->tr("bullet.common.document", "Document"),
                ui_->tr("bullet.common.noDocument", "(no document selected)"));
            grid_->addStretch();
            return;
        }

        const QString id = QString::fromStdString(shape->id);

        grid_->addSection(ui_->tr("bullet.common.sectionDocument", "Document"));
        auto *nameEdit = new LocalizedTextEdit(host_->i18n, grid_->contentWidget());
        nameEdit->setText(shape->name);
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
                           usageSummary(*host_, vstg::data::DocumentType::BulletShape, id));

        // ---- Shape -----------------------------------------------------------
        grid_->addSection(ui_->tr("bullet.shape.sectionShape", "Shape"));
        QStringList kindLabels;
        for (const KindInfo &info: kKinds)
        {
            kindLabels << ui_->tr(QString::fromLatin1(info.key), QString::fromLatin1(info.fallback));
        }
        grid_->addComboBox(ui_->tr("bullet.shape.kind", "Kind"), kindLabels,
                           kindIndex(shape->kind), [this](int index)
                           {
                               if (auto *target = document_())
                               {
                                   target->kind = kKinds[static_cast<size_t>(
                                       std::clamp(index, 0, static_cast<int>(kKinds.size()) - 1))].kind;
                                   host_->notifyEdited();
                                   rebuild();
                               }
                           });

        auto *texturePicker = new TexturePicker(*host_, grid_->contentWidget());
        texturePicker->setTexture(QString::fromStdString(shape->texture));
        connect(texturePicker, &TexturePicker::textureChanged, this, [this](const QString &texture)
        {
            if (auto *target = document_())
            {
                target->texture = texture.toStdString();
                host_->notifyEdited();
            }
        });
        grid_->addWidgetRow(ui_->tr("bullet.shape.texture", "Texture"), texturePicker);
        grid_->setRowVisible(texturePicker, shape->kind == ShapeKind::Texture);

        grid_->addColor(ui_->tr("bullet.shape.color", "Colour"),
                        toQColor(shape->color), [this](const QColor &color)
                        {
                            if (auto *target = document_())
                            {
                                target->color = fromQColor(color);
                                host_->notifyEdited();
                            }
                        });
        grid_->addDoubleSpinBox(ui_->tr("bullet.shape.radius", "Radius"),
                                shape->radius, 0.5, 512.0, 2,
                                [this](double value)
                                {
                                    if (auto *target = document_())
                                    {
                                        target->radius = static_cast<float>(value);
                                        host_->notifyEdited();
                                    }
                                });
        auto *innerRadiusSpin = grid_->addDoubleSpinBox(
            ui_->tr("bullet.shape.innerRadius", "Inner radius"), shape->innerRadius,
            0.0, 512.0, 2, [this](double value)
            {
                if (auto *target = document_())
                {
                    target->innerRadius = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        grid_->addDoubleSpinBox(
            ui_->tr("bullet.shape.outline", "Outline"), shape->outline, 0.0, 32.0, 2,
            [this](double value)
            {
                if (auto *target = document_())
                {
                    target->outline = static_cast<float>(value);
                    host_->notifyEdited();
                }
            });
        auto *sidesSpin = grid_->addSpinBox(
            ui_->tr("bullet.shape.sides", "Sides"), shape->sides, 3, 64,
            [this](int value)
            {
                if (auto *target = document_())
                {
                    target->sides = value;
                    host_->notifyEdited();
                }
            });
        grid_->addCheckBox(ui_->tr("bullet.shape.additive", "Additive blending"),
                           shape->additive, [this](bool checked)
                           {
                               if (auto *target = document_())
                               {
                                   target->additive = checked;
                                   host_->notifyEdited();
                               }
                           });
        // Kind-dependent rows: only the parameters that matter are shown.
        grid_->setRowVisible(innerRadiusSpin, shape->kind == ShapeKind::Ring ||
                                              shape->kind == ShapeKind::Star);
        grid_->setRowVisible(sidesSpin, shape->kind == ShapeKind::Polygon ||
                                        shape->kind == ShapeKind::Star);

        // ---- Hull ------------------------------------------------------------
        grid_->addSection(ui_->tr("bullet.shape.sectionHull", "Polygon hull"));
        auto *expression = new QLineEdit(grid_->contentWidget());
        expression->setText(QString::fromStdString(shape->generatorExpression));
        expression->setPlaceholderText(QStringLiteral("1.0"));
        grid_->addWidgetRow(
            ui_->tr("bullet.shape.generatorExpression", "Generator expression"),
            expression);
        grid_->addLabelRow(
            ui_->tr("bullet.shape.generatorHint", "How it works"),
            ui_->tr("bullet.shape.generatorHintText",
                    "Evaluated once per hull point over t = 0..1; the result is the "
                    "point's radius on a unit circle. Variables: t, tick, count, pi."));
        auto *buttonRow = new QWidget(grid_->contentWidget());
        auto *buttonLayout = new QHBoxLayout(buttonRow);
        buttonLayout->setContentsMargins(0, 0, 0, 0);
        buttonLayout->setSpacing(4);
        auto *generateButton = new QPushButton(
            ui_->tr("bullet.shape.generate", "Generate points"), buttonRow);
        auto *regularButton = new QPushButton(
            ui_->tr("bullet.shape.regular", "Regular polygon"), buttonRow);
        auto *addPointButton = new QPushButton(
            ui_->tr("bullet.shape.addPoint", "Add point"), buttonRow);
        auto *removePointButton = new QPushButton(
            ui_->tr("bullet.shape.removePoint", "Remove point"), buttonRow);
        buttonLayout->addWidget(generateButton);
        buttonLayout->addWidget(regularButton);
        buttonLayout->addStretch(1);
        buttonLayout->addWidget(addPointButton);
        buttonLayout->addWidget(removePointButton);
        grid_->addWidgetRow(QString(), buttonRow);

        generatorError_ = grid_->addLabelRow(QString(), QString());
        generatorError_->setStyleSheet(QStringLiteral("color: #e05a5a;"));
        generatorError_->setWordWrap(true);

        pointsTable_ = new QTableWidget(grid_->contentWidget());
        pointsTable_->setObjectName(QStringLiteral("bulletShapePoints"));
        pointsTable_->setColumnCount(2);
        pointsTable_->setHorizontalHeaderLabels(
            {
                ui_->tr("bullet.shape.pointX", "X"),
                ui_->tr("bullet.shape.pointY", "Y")
            });
        pointsTable_->horizontalHeader()->setStretchLastSection(true);
        pointsTable_->verticalHeader()->setVisible(false);
        pointsTable_->setMinimumHeight(120);
        pointsTable_->setMaximumHeight(220);
        grid_->addWidgetRow(ui_->tr("bullet.shape.points", "Points"), pointsTable_);
        fillPointsTable();

        connect(generateButton, &QPushButton::clicked, this, [this, expression]()
        {
            generateHullFromExpression(expression->text());
        });
        connect(regularButton, &QPushButton::clicked, this, [this]() { resetToRegularPolygon(); });
        connect(addPointButton, &QPushButton::clicked, this, [this]()
        {
            if (auto *target = document_())
            {
                target->points.push_back(vstg::Vec2f{0.0f, 0.0f});
                fillPointsTable();
                host_->notifyEdited();
            }
        });
        connect(removePointButton, &QPushButton::clicked, this, [this]()
        {
            if (auto *target = document_())
            {
                const int row = pointsTable_ != nullptr ? pointsTable_->currentRow() : -1;
                if (row >= 0 && row < static_cast<int>(target->points.size()))
                {
                    target->points.erase(target->points.begin() + row);
                    fillPointsTable();
                    host_->notifyEdited();
                }
            }
        });
        connect(pointsTable_, &QTableWidget::cellChanged, this, [this](int, int)
        {
            if (loadingTable_) return;
            writePointsFromTable();
        });

        // Generator expression edits are committed only when Generate is pressed,
        // so store the typed text immediately as the document's hint value.
        connect(expression, &QLineEdit::textEdited, this, [this](const QString &text)
        {
            if (auto *target = document_())
            {
                target->generatorExpression = text.toStdString();
                host_->notifyEdited();
            }
        });
        grid_->addStretch();
    }

    void ShapeEditor::fillPointsTable()
    {
        if (pointsTable_ == nullptr) return;
        BulletShape *shape = document_();
        loadingTable_ = true;
        pointsTable_->setRowCount(shape != nullptr ? static_cast<int>(shape->points.size()) : 0);
        if (shape != nullptr)
        {
            for (int row = 0; row < static_cast<int>(shape->points.size()); ++row)
            {
                const vstg::Vec2f &point = shape->points[static_cast<size_t>(row)];
                pointsTable_->setItem(row, 0, new QTableWidgetItem(QString::number(point.x, 'f', 4)));
                pointsTable_->setItem(row, 1, new QTableWidgetItem(QString::number(point.y, 'f', 4)));
            }
        }
        loadingTable_ = false;
    }

    void ShapeEditor::writePointsFromTable()
    {
        BulletShape *shape = document_();
        if (shape == nullptr || pointsTable_ == nullptr) return;
        std::vector<vstg::Vec2f> points;
        points.reserve(static_cast<size_t>(pointsTable_->rowCount()));
        for (int row = 0; row < pointsTable_->rowCount(); ++row)
        {
            const QTableWidgetItem *xItem = pointsTable_->item(row, 0);
            const QTableWidgetItem *yItem = pointsTable_->item(row, 1);
            const double x = xItem != nullptr ? xItem->text().toDouble() : 0.0;
            const double y = yItem != nullptr ? yItem->text().toDouble() : 0.0;
            points.push_back(vstg::Vec2f{static_cast<float>(x), static_cast<float>(y)});
        }
        shape->points = std::move(points);
        host_->notifyEdited();
    }

    void ShapeEditor::generateHullFromExpression(const QString &expression)
    {
        BulletShape *shape = document_();
        if (shape == nullptr) return;
        std::string error;
        const mathexpr::Expression parsed =
                mathexpr::Expression::compile(expression.trimmed().toStdString(), &error);
        if (!parsed.valid())
        {
            if (generatorError_ != nullptr)
            {
                generatorError_->setText(
                    ui_->tr("bullet.shape.generatorError", "Invalid expression: %1")
                    .arg(QString::fromStdString(error.empty() ? parsed.error() : error)));
            }
            return;
        }
        if (generatorError_ != nullptr) generatorError_->clear();
        const int samples = std::clamp(shape->sides, 3, 64);
        std::vector<vstg::Vec2f> points;
        points.reserve(static_cast<size_t>(samples));
        mathexpr::EvalContext context;
        context.speed = static_cast<double>(shape->radius);
        context.size = static_cast<double>(shape->radius);
        context.count = samples;
        for (int index = 0; index < samples; ++index)
        {
            const double t = static_cast<double>(index) / static_cast<double>(samples);
            const double angle = -1.5707963267948966 + t * 6.283185307179586;
            context.t = t;
            context.tick = index;
            const double radius = parsed.evaluate(context);
            if (!std::isfinite(radius)) continue;
            const double clamped = std::clamp(radius, -4.0, 4.0);
            points.push_back(vstg::Vec2f{
                static_cast<float>(std::cos(angle) * clamped),
                static_cast<float>(std::sin(angle) * clamped)
            });
        }
        shape->points = std::move(points);
        fillPointsTable();
        host_->notifyEdited();
        host_->showStatus(
            ui_->tr("bullet.shape.generated", "Generated %1 hull point(s).")
            .arg(static_cast<int>(shape->points.size())));
    }

    void ShapeEditor::resetToRegularPolygon()
    {
        BulletShape *shape = document_();
        if (shape == nullptr) return;
        const int sides = std::clamp(shape->sides, 3, 64);
        std::vector<vstg::Vec2f> points;
        points.reserve(static_cast<size_t>(sides));
        for (int index = 0; index < sides; ++index)
        {
            const double angle = -1.5707963267948966 +
                                 6.283185307179586 * static_cast<double>(index) /
                                 static_cast<double>(sides);
            points.push_back(vstg::Vec2f{
                static_cast<float>(std::cos(angle)),
                static_cast<float>(std::sin(angle))
            });
        }
        shape->points = std::move(points);
        fillPointsTable();
        host_->notifyEdited();
    }
} // namespace vstg::designer::bullet
