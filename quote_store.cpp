#include "quote_store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
bool fail(QString *error, const QString &text)
{
    if (error) *error = text;
    return false;
}
}

QString QuoteStore::filePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return dir.isEmpty() ? QString() : QDir(dir).filePath("quotes.json");
}

bool QuoteStore::load(QStringList &quotes, QString *error)
{
    const QString path = filePath();
    if (path.isEmpty()) return fail(error, QStringLiteral("Не удалось определить каталог данных."));
    if (!QFileInfo::exists(path)) return true;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return fail(error, file.errorString());
    const QByteArray bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) return fail(error, file.errorString());
    QJsonParseError parse;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &parse);
    if (parse.error != QJsonParseError::NoError) return fail(error, parse.errorString());
    if (!doc.isObject()) return fail(error, QStringLiteral("Неверный формат файла цитат."));
    const auto root = doc.object();
    if (!root["formatVersion"].isDouble() || root["formatVersion"].toDouble() != 1
        || !root["quotes"].isArray() || root["quotes"].toArray().isEmpty())
        return fail(error, QStringLiteral("Неверная версия или структура файла цитат."));
    QStringList loaded;
    for (const auto &value : root["quotes"].toArray()) {
        if (!value.isString()) return fail(error, QStringLiteral("Цитата должна быть строкой."));
        loaded.append(value.toString());
    }
    quotes = loaded;
    return true;
}

bool QuoteStore::save(const QStringList &quotes, QString *error)
{
    if (quotes.isEmpty()) return fail(error, QStringLiteral("Список цитат пуст."));
    const QString path = filePath();
    if (path.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath()))
        return fail(error, QStringLiteral("Не удалось создать каталог данных."));
    QJsonArray array;
    for (const auto &quote : quotes) array.append(quote);
    const QByteArray bytes = QJsonDocument(QJsonObject{{"formatVersion", 1}, {"quotes", array}})
        .toJson(QJsonDocument::Indented);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return fail(error, file.errorString());
    if (file.write(bytes) != bytes.size()) return fail(error, file.errorString());
    if (!file.commit()) return fail(error, file.errorString());
    return true;
}
