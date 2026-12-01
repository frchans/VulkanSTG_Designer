#pragma once

// =============================================================================
// ColorButton — compact colour swatch button used by inspector panels.
//
// The button paints a rounded colour swatch (with an alpha checkerboard when
// needed) followed by the hex value, and opens a QColorDialog on click.
//
//   * setColor() is silent: inspectors can refresh a row without triggering the
//     editing callback again (no feedback loops).
//   * Only the interactive picker emits colorChanged().
//   * The widget is palette-driven, so it follows the active designer theme.
// =============================================================================

#include <QColor>
#include <QPushButton>
#include <QString>

class QPaintEvent;

namespace vstg::designer
{
    class ColorButton : public QPushButton
    {
        Q_OBJECT

    public:
        explicit ColorButton(QWidget *parent = nullptr);

        explicit ColorButton(const QColor &color, QWidget *parent = nullptr);

        ~ColorButton() override;

        // Current colour (alpha preserved).
        [[nodiscard]] QColor color() const { return color_; }

        // Changes the swatch without emitting colorChanged().
        void setColor(const QColor &color);

        // "#RRGGBB", or "#AARRGGBB" when the colour is translucent.
        [[nodiscard]] QString hexText() const;

        // Whether the picker offers an alpha channel (default: true). Disabling
        // alpha forces the current colour opaque.
        [[nodiscard]] bool isAlphaEnabled() const { return alphaEnabled_; }

        void setAlphaEnabled(bool enabled);

        signals:


        void colorChanged(const QColor &color);

    public
        slots:
        // Opens the modal colour picker. Normally triggered by clicking the button.


        void chooseColor();

    protected:
        void paintEvent(QPaintEvent *event) override;

    private:
        void init();

        void updateTooltip();

        QColor color_{Qt::white};
        bool alphaEnabled_{true};
    };
} // namespace vstg::designer
