#ifndef QUOTE_FORMATS_H
#define QUOTE_FORMATS_H
#include <QByteArray>
#include <QStringList>

namespace QuoteFormats {
// Обменные форматы библиотеки: разбор и атомарный экспорт полного списка.
bool parse(const QByteArray &data, const QString &format, QStringList &quotes, QString *error = nullptr);
bool save(const QString &path, const QString &format, const QStringList &quotes, QString *error = nullptr);
}
#endif
