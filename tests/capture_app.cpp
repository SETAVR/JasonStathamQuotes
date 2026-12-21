/**************************************************************************
 * Снимок окна в отдельном тестовом профиле для проверки сборки.
 *************************************************************************/
#include "mainwindow.h"
#include <QApplication>
#include <QStandardPaths>
#include <QTimer>
#include <QDir>
#include <QDebug>
#include <QSysInfo>
#include "udp_dialog.h"
#include <QSpinBox>
#include <QPushButton>
#include <QUdpSocket>
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("QuotesTests");
    QCoreApplication::setApplicationName("Capture_" + QString::number(QCoreApplication::applicationPid()));
    QStandardPaths::setTestModeEnabled(true);
    MainWindow window; window.show();
    qInfo() << "Platform:" << QGuiApplication::platformName() << "OS:" << QSysInfo::prettyProductName();
    // Даём окну время отрисовать элементы до захвата изображения.
    QTimer::singleShot(1000, &window, [&] {
        const QString path = qEnvironmentVariable("QUOTES_SCREENSHOT");
        bool ok = !path.isEmpty() && window.grab().save(path);
        const auto udpPath = qEnvironmentVariable("QUOTES_UDP_SCREENSHOT");
        if (!udpPath.isEmpty()) {
            UdpDialog dialog(QStringLiteral("Если закрыть глаза, становится темно."), &window);
            QUdpSocket picker; picker.bind(QHostAddress::AnyIPv4, 0); const auto port = picker.localPort(); picker.close();
            dialog.findChild<QSpinBox *>("udpPort")->setValue(port);
            dialog.show(); dialog.findChild<QPushButton *>("udpStart")->click();
            QCoreApplication::processEvents(); ok = dialog.grab().save(udpPath) && ok;
        }
        window.close();
        app.exit(ok ? 0 : 1);
    });
    const int result = app.exec();
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).removeRecursively();
    return result;
}
