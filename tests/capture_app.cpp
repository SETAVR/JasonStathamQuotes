#include "mainwindow.h"
#include <QApplication>
#include <QStandardPaths>
#include <QTimer>
#include <QDir>
#include <QDebug>
#include <QSysInfo>
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("QuotesTests");
    QCoreApplication::setApplicationName("Capture_" + QString::number(QCoreApplication::applicationPid()));
    QStandardPaths::setTestModeEnabled(true);
    MainWindow window; window.show();
    qInfo() << "Platform:" << QGuiApplication::platformName() << "OS:" << QSysInfo::prettyProductName();
    QTimer::singleShot(1000, &window, [&] {
        const QString path = qEnvironmentVariable("QUOTES_SCREENSHOT");
        const bool ok = !path.isEmpty() && window.grab().save(path);
        window.close();
        app.exit(ok ? 0 : 1);
    });
    const int result = app.exec();
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).removeRecursively();
    return result;
}
