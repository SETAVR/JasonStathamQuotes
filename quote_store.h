#ifndef QUOTE_STORE_H
#define QUOTE_STORE_H

#include <QStringList>

// Хранилище SQLite: миграция старого JSON и транзакционная запись списка.
class QuoteStore
{
public:
    static QString filePath();
    static QString legacyFilePath();
    // Новая база получает JSON-сохранение или исходный список. Ошибка не меняет список.
    static bool load(QStringList &quotes, QString *error = nullptr);
    static bool save(const QStringList &quotes, QString *error = nullptr);
};

#endif
