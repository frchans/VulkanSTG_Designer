#include "framework/theme/ThemeManager.hpp"

#include <QApplication>
#include <QFile>
#include <QPalette>
#include <QStyleFactory>

namespace vstg::designer
{
    namespace
    {
        struct Palette
        {
            QColor window;
            QColor surface;
            QColor surfaceAlt;
            QColor border;
            QColor text;
            QColor textDim;
            QColor accent;
            QColor accentAlt;
            QColor warning;
            QColor error;
            QColor success;
            QColor track;
            QColor trackAlt;
            QColor playhead;
            QColor selection;
            QColor gridMajor;
            QColor gridMinor;
        };

        // Neutral dark gray, Aseprite/Zed-like: no near-black, no pure white, no bright
        // outlines. Surfaces rise in small steps so docks read as one shell instead of
        // hard black gaps, and the selection/accent colours stay muted.
        Palette darkPalette()
        {
            return {
                QColor(0x2b, 0x2c, 0x2f), // window
                QColor(0x30, 0x31, 0x34), // surface
                QColor(0x37, 0x39, 0x3d), // surfaceAlt (raised)
                QColor(0x3f, 0x41, 0x46), // border (very low contrast)
                QColor(0xd9, 0xda, 0xdd), // text
                QColor(0x9a, 0x9c, 0xa3), // textDim
                QColor(0x5b, 0x9d, 0xd9), // accent (muted blue)
                QColor(0x9a, 0x86, 0xc8), // accentAlt (muted violet)
                QColor(0xd8, 0xb2, 0x6a), // warning (muted amber)
                QColor(0xd7, 0x7a, 0x7a), // error (muted red)
                QColor(0x7f, 0xb9, 0x8a), // success (muted green)
                QColor(0x2e, 0x2f, 0x32), // track
                QColor(0x34, 0x36, 0x3a), // trackAlt
                QColor(0xc8, 0x89, 0xa8), // playhead (muted pink)
                QColor(0x3d, 0x4d, 0x5f), // selection (muted slate blue)
                QColor(0x3a, 0x3c, 0x40), // gridMajor
                QColor(0x31, 0x33, 0x37), // gridMinor
            };
        }

        // Softened light theme: warm-neutral off-whites, low-contrast separators and a
        // muted selection, matching the dark theme's structure role for role.
        Palette lightPalette()
        {
            return {
                QColor(0xe9, 0xea, 0xec), // window
                QColor(0xf5, 0xf5, 0xf7), // surface
                QColor(0xe6, 0xe7, 0xea), // surfaceAlt (raised)
                QColor(0xcf, 0xd1, 0xd5), // border (very low contrast)
                QColor(0x2c, 0x2d, 0x30), // text
                QColor(0x6b, 0x6d, 0x73), // textDim
                QColor(0x3f, 0x7f, 0xb8), // accent (muted blue)
                QColor(0x7a, 0x5f, 0xa8), // accentAlt (muted violet)
                QColor(0x9a, 0x6f, 0x1f), // warning (muted amber)
                QColor(0xb0, 0x4a, 0x4a), // error (muted red)
                QColor(0x3c, 0x86, 0x59), // success (muted green)
                QColor(0xdc, 0xdd, 0xe0), // track
                QColor(0xd3, 0xd4, 0xd8), // trackAlt
                QColor(0xa6, 0x5a, 0x80), // playhead (muted pink)
                QColor(0xb9, 0xcb, 0xdb), // selection (muted slate blue)
                QColor(0xd2, 0xd3, 0xd7), // gridMajor
                QColor(0xe1, 0xe2, 0xe5), // gridMinor
            };
        }

        QColor toColor(const Palette &palette, ThemeColorRole role)
        {
            switch (role)
            {
                case ThemeColorRole::Window: return palette.window;
                case ThemeColorRole::Surface: return palette.surface;
                case ThemeColorRole::SurfaceAlt: return palette.surfaceAlt;
                case ThemeColorRole::Border: return palette.border;
                case ThemeColorRole::Text: return palette.text;
                case ThemeColorRole::TextDim: return palette.textDim;
                case ThemeColorRole::Accent: return palette.accent;
                case ThemeColorRole::AccentAlt: return palette.accentAlt;
                case ThemeColorRole::Warning: return palette.warning;
                case ThemeColorRole::Error: return palette.error;
                case ThemeColorRole::Success: return palette.success;
                case ThemeColorRole::Track: return palette.track;
                case ThemeColorRole::TrackAlt: return palette.trackAlt;
                case ThemeColorRole::Playhead: return palette.playhead;
                case ThemeColorRole::Selection: return palette.selection;
                case ThemeColorRole::GridMajor: return palette.gridMajor;
                case ThemeColorRole::GridMinor: return palette.gridMinor;
            }
            return palette.text;
        }

        QPalette buildQtPalette(const Palette &palette)
        {
            QPalette result;
            result.setColor(QPalette::Window, palette.window);
            result.setColor(QPalette::WindowText, palette.text);
            result.setColor(QPalette::Base, palette.surface);
            result.setColor(QPalette::AlternateBase, palette.surfaceAlt);
            result.setColor(QPalette::ToolTipBase, palette.surfaceAlt);
            result.setColor(QPalette::ToolTipText, palette.text);
            result.setColor(QPalette::Text, palette.text);
            result.setColor(QPalette::Button, palette.surfaceAlt);
            result.setColor(QPalette::ButtonText, palette.text);
            // Never pure white: the shell stays low contrast in both themes.
            result.setColor(QPalette::BrightText, palette.text);
            result.setColor(QPalette::Link, palette.accent);
            // The palette highlight stays the muted accent; QSS overrides item-view
            // selection colours with the even more muted Selection role.
            result.setColor(QPalette::Highlight, palette.accent);
            result.setColor(QPalette::HighlightedText, palette.text);
            result.setColor(QPalette::PlaceholderText, palette.textDim);
            // Neutral bevel roles: keep Fusion from drawing bright 3D outlines.
            result.setColor(QPalette::Light, palette.border);
            result.setColor(QPalette::Midlight, palette.surfaceAlt);
            result.setColor(QPalette::Mid, palette.surfaceAlt);
            result.setColor(QPalette::Dark, palette.track);
            result.setColor(QPalette::Shadow, palette.window);
            result.setColor(QPalette::Disabled, QPalette::Text, palette.textDim.darker(115));
            result.setColor(QPalette::Disabled, QPalette::WindowText, palette.textDim.darker(115));
            result.setColor(QPalette::Disabled, QPalette::ButtonText, palette.textDim.darker(115));
            return result;
        }
    } // namespace

    ThemeManager::ThemeManager(QObject *parent) : QObject(parent), theme_(QStringLiteral("dark")) {}

    void ThemeManager::apply(QApplication &app, const QString &themeName)
    {
        theme_ = themeName == QStringLiteral("light") ? QStringLiteral("light") : QStringLiteral("dark");
        const Palette palette = theme_ == QStringLiteral("light") ? lightPalette() : darkPalette();

        app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
        app.setPalette(buildQtPalette(palette));

        QFile qss(QStringLiteral(":/themes/%1.qss").arg(theme_));
        if (qss.open(QIODevice::ReadOnly)) { app.setStyleSheet(QString::fromUtf8(qss.readAll())); }
        emit themeChanged(theme_);
    }

    QColor ThemeManager::color(ThemeColorRole role) const
    {
        return toColor(theme_ == QStringLiteral("light") ? lightPalette() : darkPalette(), role);
    }

    QColor ThemeManager::withAlpha(ThemeColorRole role, int alpha) const
    {
        QColor result = color(role);
        result.setAlpha(alpha);
        return result;
    }
} // namespace vstg::designer
