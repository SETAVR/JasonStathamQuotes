#include "app_log.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTextStream>
#include <QStringConverter>
#include <QDebug>

// Журнал лежит рядом с базой цитат в каталоге данных текущего пользователя.
QString AppLog::filePath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("actions.log");
}
// Записываем время и действие в UTF-8. Файл закрывается при выходе из функции.
void AppLog::write(const QString &message)
{
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QFile file(filePath());
    // Режим Append сохраняет историю предыдущих запусков.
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
