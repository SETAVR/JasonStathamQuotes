#include "quote_loader.h"

#include <QFile>
#include <QFileInfo>
#include <QStringConverter>
#include <QTextStream>
#include <QThread>

void QuoteLoader::load(const QString &path)
{
    if (QThread::currentThread()->isInterruptionRequested()) return;
    if (!QFileInfo(path).isFile()) {
        emit errorOccurred(QStringLiteral("Не удалось найти текстовый файл: %1").arg(path));
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        emit errorOccurred(QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return;
    }
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    QStringList quotes;
    while (!stream.atEnd()) {
        if (QThread::currentThread()->isInterruptionRequested()) return;
        const QString quote = stream.readLine().trimmed();
        if (!quote.isEmpty()) quotes.append(quote);
    }
    if (stream.status() != QTextStream::Ok || file.error() != QFileDevice::NoError) {
        emit errorOccurred(QStringLiteral("Не удалось прочитать файл цитат."));
        return;
    }
    if (!QThread::currentThread()->isInterruptionRequested()) emit loaded(quotes);
}
