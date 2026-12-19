#include "app_log.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTextStream>
#include <QStringConverter>
#include <QDebug>

QString AppLog::filePath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("actions.log");
}
// Файл закрывается автоматически; сами цитаты в журнал не записываются.
void AppLog::write(const QString &message)
{
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QFile file(filePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        qWarning() << "Cannot open action log:" << file.errorString();
        return;
    }
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << QDateTime::currentDateTime().toString(Qt::ISODate) << " " << message << '\n';
    stream.flush();
    if (stream.status() != QTextStream::Ok) qWarning() << "Cannot write action log";
}
