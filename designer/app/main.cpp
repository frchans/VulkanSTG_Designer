// VulkanSTG Designer entry point.
#include <QApplication>
#include <QIcon>
#include <QMessageBox>

#include "app/DesignerApplication.hpp"

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("VulkanSTG"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("vulkanstg.local"));
    QCoreApplication::setApplicationName(QStringLiteral("VulkanSTG_Designer"));
#ifdef VSTG_DESIGNER_VERSION
    QApplication::setApplicationVersion(QString::fromUtf8(VSTG_DESIGNER_VERSION));
#else
    QApplication::setApplicationVersion(QStringLiteral("2.0.0"));
#endif
    QApplication::setApplicationDisplayName(QStringLiteral("VulkanSTG Designer"));
    QApplication::setDesktopFileName(QStringLiteral("VulkanSTG_Designer"));
    // The launcher hides while the main window is shown (and vice versa), so Qt
    // must not quit just because the last visible window was hidden. Quitting is
    // explicit: DesignerApplication::requestQuit() / automation --exit-after.
    app.setQuitOnLastWindowClosed(false);
    // Window/taskbar icon. The same artwork is compiled into the Windows .exe
    // (designer/resources/app.rc.in); replace resources/icons/app.png|app.ico to
    // rebrand, see docs/OPERATION_MANUAL.md "应用程序与游戏图标".
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));

    vstg::designer::DesignerApplication::prepareVulkanEnvironment();

    vstg::designer::DesignerApplication designer(app);
    QString error;
    if (!designer.initialize(&error))
    {
        QMessageBox::critical(nullptr, QObject::tr("VulkanSTG Designer"),
                              error.isEmpty()
                                  ? QObject::tr("Failed to start the Designer.")
                                  : error);
        return 1;
    }
    designer.start();
    const int exitCode = app.exec();
    designer.shutdown();
    return exitCode;
}
