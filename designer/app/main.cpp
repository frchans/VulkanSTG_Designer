// VulkanSTG Designer entry point.
#include <QApplication>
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
