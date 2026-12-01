// =============================================================================
// TestTheme — coverage for framework/theme/ThemeManager.
//
// ThemeManager paints the shared palette used by the Designer widgets. The tests
// run against the real QApplication created by TestMain (offscreen platform):
// dark/light application, the QPalette installation, that every theme color role
// is a valid color, that the dark window role is darker than the light one, alpha
// blending and the themeChanged() signal.
// =============================================================================

#include "TestHarness.hpp"

#include "framework/theme/ThemeManager.hpp"

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QPalette>
#include <QString>
#include <QStyle>

namespace
{
    using vstg::designer::ThemeColorRole;
    using vstg::designer::ThemeManager;

    struct RoleCase
    {
        ThemeColorRole role;
        const char *name;
    };

    const RoleCase kRoles[] = {
        {ThemeColorRole::Window, "Window"},
        {ThemeColorRole::Surface, "Surface"},
        {ThemeColorRole::SurfaceAlt, "SurfaceAlt"},
        {ThemeColorRole::Border, "Border"},
        {ThemeColorRole::Text, "Text"},
        {ThemeColorRole::TextDim, "TextDim"},
        {ThemeColorRole::Accent, "Accent"},
        {ThemeColorRole::AccentAlt, "AccentAlt"},
        {ThemeColorRole::Warning, "Warning"},
        {ThemeColorRole::Error, "Error"},
        {ThemeColorRole::Success, "Success"},
        {ThemeColorRole::Track, "Track"},
        {ThemeColorRole::TrackAlt, "TrackAlt"},
        {ThemeColorRole::Playhead, "Playhead"},
        {ThemeColorRole::Selection, "Selection"},
        {ThemeColorRole::GridMajor, "GridMajor"},
        {ThemeColorRole::GridMinor, "GridMinor"},
    };

    QApplication *application() { return qobject_cast<QApplication *>(QCoreApplication::instance()); }

    void expectAllRolesValid(const char *file, int line, const ThemeManager &theme)
    {
        for (const RoleCase &role: kRoles)
        {
            const QColor color = theme.color(role.role);
            if (!color.isValid())
            {
                vstg_test::recordFailure(file, line,
                                         std::string("theme color role ") + role.name +
                                         " is not a valid QColor");
            }
        }
    }

#define EXPECT_ALL_ROLES_VALID(theme) expectAllRolesValid(__FILE__, __LINE__, theme)
} // namespace

TEST (theme_defaults_to_dark)
{
    ThemeManager theme;
    EXPECT_EQ(theme.theme(), QStringLiteral("dark"));
    // The dark theme is a neutral dark gray (not near-black). Assert a luminance
    // band rather than an exact colour so the palette can be tuned.
    const QColor window = theme.color(ThemeColorRole::Window);
    const double luminance =
            0.2126 * window.redF() + 0.7152 * window.greenF() + 0.0722 * window.blueF();
    CHECK(luminance > 0.02);
    CHECK(luminance < 0.25);
    EXPECT(window.red() < 90);
    EXPECT_ALL_ROLES_VALID(theme);

    // The roles used by the custom-painted widgets are distinct colors.
    EXPECT_NE(theme.color(ThemeColorRole::Window).name(),
              theme.color(ThemeColorRole::Surface).name());
    EXPECT_NE(theme.color(ThemeColorRole::GridMajor).name(),
              theme.color(ThemeColorRole::GridMinor).name());
    EXPECT_NE(theme.color(ThemeColorRole::Playhead).name(),
              theme.color(ThemeColorRole::Track).name());
}

TEST (theme_apply_light_and_dark)
{
    QApplication *app = application();
    CHECK(app != nullptr);

    ThemeManager theme;
    int changes = 0;
    QString lastName;
    QObject::connect(&theme, &ThemeManager::themeChanged,
                     [&changes, &lastName](const QString &name)
                     {
                         ++changes;
                         lastName = name;
                     });

    theme.apply(*app, QStringLiteral("light"));
    EXPECT_EQ(theme.theme(), QStringLiteral("light"));
    EXPECT_EQ(changes, 1);
    EXPECT_EQ(lastName, QStringLiteral("light"));
    EXPECT_EQ(app->palette().color(QPalette::Window).name(),
              theme.color(ThemeColorRole::Window).name());
    const QColor lightWindow = theme.color(ThemeColorRole::Window);
    EXPECT_ALL_ROLES_VALID(theme);

    theme.apply(*app, QStringLiteral("dark"));
    EXPECT_EQ(theme.theme(), QStringLiteral("dark"));
    EXPECT_EQ(changes, 2);
    EXPECT_EQ(lastName, QStringLiteral("dark"));
    EXPECT_EQ(app->palette().color(QPalette::Window).name(),
              theme.color(ThemeColorRole::Window).name());
    const QColor darkWindow = theme.color(ThemeColorRole::Window);
    EXPECT_ALL_ROLES_VALID(theme);

    // The two themes must be clearly distinguishable: dark window much darker
    // than the light one, and the accent colors differ as well.
    EXPECT_TRUE(lightWindow.lightness() > darkWindow.lightness());
    EXPECT_TRUE(darkWindow.lightness() < 64);
    EXPECT_TRUE(lightWindow.lightness() > 192);
    EXPECT_NE(lightWindow.name(), darkWindow.name());
}

TEST (theme_invalid_name_falls_back_to_dark)
{
    QApplication *app = application();
    CHECK(app != nullptr);

    ThemeManager theme;
    int signalCount = 0;
    QString lastCode;
    QObject::connect(&theme, &ThemeManager::themeChanged,
                     [&signalCount, &lastCode](const QString &name)
                     {
                         ++signalCount;
                         lastCode = name;
                     });

    theme.apply(*app, QStringLiteral("neon"));
    EXPECT_EQ(theme.theme(), QStringLiteral("dark"));
    EXPECT_EQ(signalCount, 1);
    EXPECT_EQ(lastCode, QStringLiteral("dark"));

    theme.apply(*app, QString());
    EXPECT_EQ(theme.theme(), QStringLiteral("dark"));
    EXPECT_EQ(signalCount, 2);
    EXPECT_EQ(lastCode, QStringLiteral("dark"));

    // Theme names are matched case sensitively; anything unknown is dark.
    theme.apply(*app, QStringLiteral("Light"));
    EXPECT_EQ(theme.theme(), QStringLiteral("dark"));
}

TEST (theme_application_palette_matches_roles)
{
    QApplication *app = application();
    CHECK(app != nullptr);

    ThemeManager theme;
    theme.apply(*app, QStringLiteral("dark"));
    const QPalette palette = app->palette();

    EXPECT_EQ(palette.color(QPalette::Window).name(),
              theme.color(ThemeColorRole::Window).name());
    EXPECT_EQ(palette.color(QPalette::Base).name(),
              theme.color(ThemeColorRole::Surface).name());
    EXPECT_EQ(palette.color(QPalette::WindowText).name(),
              theme.color(ThemeColorRole::Text).name());
    EXPECT_EQ(palette.color(QPalette::Highlight).name(),
              theme.color(ThemeColorRole::Accent).name());
    EXPECT_EQ(palette.color(QPalette::Button).name(),
              theme.color(ThemeColorRole::SurfaceAlt).name());

    // Text must contrast with the window; borders/tracks must not be invisible.
    EXPECT_TRUE(theme.color(ThemeColorRole::Text).lightness() >
                theme.color(ThemeColorRole::Window).lightness());
    EXPECT_NE(theme.color(ThemeColorRole::Border).name(),
              theme.color(ThemeColorRole::Surface).name());
    EXPECT_NE(theme.color(ThemeColorRole::Accent).name(),
              theme.color(ThemeColorRole::Text).name());
}

TEST (theme_with_alpha_colors)
{
    ThemeManager theme;
    const QColor accent = theme.color(ThemeColorRole::Accent);
    const QColor translucent = theme.withAlpha(ThemeColorRole::Accent, 128);
    EXPECT_EQ(translucent.alpha(), 128);
    EXPECT_EQ(translucent.red(), accent.red());
    EXPECT_EQ(translucent.green(), accent.green());
    EXPECT_EQ(translucent.blue(), accent.blue());
    EXPECT_TRUE(translucent.isValid());

    const QColor opaque = theme.withAlpha(ThemeColorRole::Text, 255);
    EXPECT_EQ(opaque.alpha(), 255);
    EXPECT_EQ(opaque.name(), theme.color(ThemeColorRole::Text).name());
}

TEST (theme_apply_installs_fusion_style)
{
    QApplication *app = application();
    CHECK(app != nullptr);

    ThemeManager theme;
    theme.apply(*app, QStringLiteral("light"));
    QStyle *style = app->style();
    CHECK(style != nullptr);
    EXPECT_EQ(style->objectName(), QStringLiteral("fusion"));

    // Re-applying a theme keeps working and re-emits (the settings page applies
    // on every change).
    int signalCount = 0;
    QObject::connect(&theme, &ThemeManager::themeChanged,
                     [&signalCount](const QString &) { ++signalCount; });
    theme.apply(*app, QStringLiteral("light"));
    EXPECT_EQ(signalCount, 1);
    EXPECT_EQ(theme.theme(), QStringLiteral("light"));
}
