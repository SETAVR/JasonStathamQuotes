/**************************************************************************
 * Чтение и запись библиотеки цитат в форматах JSON и XML.
 *************************************************************************/
#ifndef QUOTE_FORMATS_H
#define QUOTE_FORMATS_H
#include <QByteArray>
#include <QStringList>

namespace QuoteFormats {
// При ошибке разбора выходной список сохраняет прежнее содержимое.
bool parse(const QByteArray &data, const QString &format, QStringList &quotes, QString *error = nullptr);
// Записываем весь список, включая повторы и пустые строки.
bool save(const QString &path, const QString &format, const QStringList &quotes, QString *error = nullptr);
}
#endif
