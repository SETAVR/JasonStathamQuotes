#include "quote_loader.h"
#include "quote_formats.h"

#include <QFile>
#include <QFileInfo>
#include <QStringConverter>
#include <QTextStream>
#include <QThread>

// Чтение UTF-8 файла с проверкой отмены между строками.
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
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == "json" || suffix == "xml") {
        // Разбору JSON и XML нужен документ целиком, включая переносы внутри цитат.
        const QByteArray data = file.readAll();
        if (file.error() != QFileDevice::NoError) emit errorOccurred(file.errorString());
        else loadData(data, suffix);
        return;
    }
    stream.setEncoding(QStringConverter::Utf8);
    QStringList quotes;
    // Для TXT одна непустая строка соответствует одной цитате.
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

// Файл и ответ HTTP проходят одну и ту же проверку структуры JSON или XML.
void QuoteLoader::loadData(const QByteArray &data, const QString &format)
{
    if (QThread::currentThread()->isInterruptionRequested()) return;
    QStringList quotes; QString error;
    // Разбор может занять время. Перед отправкой результата ещё раз проверим отмену.
    const bool ok = QuoteFormats::parse(data, format, quotes, &error);
    if (QThread::currentThread()->isInterruptionRequested()) return;
    if (ok) emit loaded(quotes); else emit errorOccurred(error);
}
