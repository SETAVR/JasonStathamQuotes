#ifndef QUOTE_FORMATS_H
#define QUOTE_FORMATS_H
#include <QByteArray>
#include <QStringList>

namespace QuoteFormats {
bool parse(const QByteArray &data, const QString &format, QStringList &quotes, QString *error = nullptr);
}
#endif
