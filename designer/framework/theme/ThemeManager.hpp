#pragma once

// =============================================================================
// ThemeManager — dark/light designer themes plus the shared palette used by
// custom-painted widgets (timeline, canvas overlays, curve editor).
// =============================================================================

#include <QColor>
#include <QObject>
#include <QString>

class QApplication;

namespace vstg::designer
{
    enum class ThemeColorRole
    {
        Window,
        Surface,
        SurfaceAlt,
        Border,
        Text,
        TextDim,
        Accent,
        AccentAlt,
        Warning,
        Error,
        Success,
        Track,
        TrackAlt,
        Playhead,
        Selection,
        GridMajor,
        GridMinor,
    };

    class ThemeManager : public QObject
    {
        Q_OBJECT

    public:
        explicit ThemeManager(QObject *parent = nullptr);

        void apply(QApplication &app, const QString &themeName);

        [[nodiscard]] QString theme() const { return theme_; }

        [[nodiscard]] QColor color(ThemeColorRole role) const;

        [[nodiscard]] QColor withAlpha(ThemeColorRole role, int alpha) const;

        signals:


        void themeChanged(const QString &themeName);

    private:
        QString theme_;
    };
} // namespace vstg::designer
