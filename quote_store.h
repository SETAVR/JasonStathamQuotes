#ifndef QUOTE_STORE_H
#define QUOTE_STORE_H

#include <QStringList>

class QuoteStore
{
public:
    static QString filePath();
    // При отсутствии файла список остаётся исходным. Ошибка не меняет список.
    static bool load(QStringList &quotes, QString *error = nullptr);
    static bool save(const QStringList &quotes, QString *error = nullptr);
};

#endif
