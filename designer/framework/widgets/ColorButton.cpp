#include "framework/widgets/ColorButton.hpp"

#include <QColorDialog>
#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QSizePolicy>

namespace vstg::designer
{
    ColorButton::ColorButton(QWidget *parent) : QPushButton(parent) { init(); }

    ColorButton::ColorButton(const QColor &color, QWidget *parent) : ColorButton(parent) { setColor(color); }

    ColorButton::~ColorButton() = default;

    void ColorButton::init()
    {
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(24);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFocusPolicy(Qt::StrongFocus);
        connect(this, &QPushButton::clicked, this, &ColorButton::chooseColor);
        updateTooltip();
    }

    void ColorButton::setColor(const QColor &color)
    {
        color_ = color.isValid() ? color : QColor(Qt::white);
        if (!alphaEnabled_) { color_.setAlpha(255); }
        updateTooltip();
        update();
    }

    QString ColorButton::hexText() const
    {
        if (color_.alpha() < 255) { return color_.name(QColor::HexArgb).toUpper(); }
        return color_.name(QColor::HexRgb).toUpper();
    }

    void ColorButton::setAlphaEnabled(bool enabled)
    {
        if (alphaEnabled_ == enabled) { return; }
        alphaEnabled_ = enabled;
        if (!alphaEnabled_ && color_.alpha() < 255)
        {
            color_.setAlpha(255);
            updateTooltip();
        }
        update();
    }

    void ColorButton::updateTooltip() { setToolTip(tr("Colour %1").arg(hexText())); }

    void ColorButton::chooseColor()
    {
        if (!isEnabled()) { return; }
        QColorDialog::ColorDialogOptions options;
        if (alphaEnabled_) { options |= QColorDialog::ShowAlphaChannel; }
        QColor picked = QColorDialog::getColor(color_, this, tr("Select Colour"), options);
        if (!picked.isValid()) { return; }
        if (!alphaEnabled_) { picked.setAlpha(255); }
        if (picked == color_) { return; }
        setColor(picked);
        emit colorChanged(color_);
    }

    void ColorButton::paintEvent(QPaintEvent *event)
    {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QRectF bounds = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

        QColor background = palette().color(QPalette::Button);
        if (!isEnabled()) { background = background.darker(105); } else if (isDown())
        {
            background = background.darker(112);
        } else if (underMouse()) { background = background.lighter(108); }
        QColor border = background.darker(135);
        if (hasFocus()) { border = palette().color(QPalette::Highlight); }

        painter.setPen(QPen(border, hasFocus() ? 2.0 : 1.0));
        painter.setBrush(background);
        painter.drawRoundedRect(bounds.adjusted(1.0, 1.0, -1.0, -1.0), 4.0, 4.0);

        // Colour swatch (checkerboard underneath when translucent).
        const int margin = 5;
        const int swatchSize = qBound(10, height() - 2 * margin, 22);
        const QRectF swatch(bounds.left() + margin, (bounds.height() - swatchSize) / 2.0,
                            swatchSize, swatchSize);
        QPainterPath swatchClip;
        swatchClip.addRoundedRect(swatch, 3.0, 3.0);
        painter.save();
        painter.setClipPath(swatchClip);
        if (color_.alpha() < 255)
        {
            constexpr int cell = 5;
            for (int y = 0; y < swatchSize + cell; y += cell)
            {
                for (int x = 0; x < swatchSize + cell; x += cell)
                {
                    const bool light = ((x / cell) + (y / cell)) % 2 == 0;
                    painter.fillRect(QRectF(swatch.left() + x, swatch.top() + y, cell, cell),
                                     light ? QColor(0xcf, 0xcf, 0xcf) : QColor(0x8a, 0x8a, 0x8a));
                }
            }
        }
        painter.fillRect(swatch, color_);
        painter.restore();
        painter.setPen(QPen(border, 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(swatch, 3.0, 3.0);

        // Hex text.
        const QRect textRect(static_cast<int>(swatch.right()) + 8, 2,
                             qMax(0, width() - static_cast<int>(swatch.right()) - 14), height() - 4);
        const QColor textColor = isEnabled()
                                     ? palette().color(QPalette::ButtonText)
                                     : palette().color(QPalette::Disabled, QPalette::ButtonText);
        painter.setPen(textColor);
        const QString text = QFontMetrics(font()).elidedText(hexText(), Qt::ElideRight,
                                                             textRect.width());
        painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text);
    }
} // namespace vstg::designer
