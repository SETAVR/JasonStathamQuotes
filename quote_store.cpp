#include "quote_store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>
#include <QVariant>

namespace {
bool fail(QString *error, const QString &text)
{
    if (error) *error = text;
    return false;
}

class Connection
{
    Q_DISABLE_COPY(Connection)
public:
    Connection() = default;
    ~Connection()
    {
        if (!db.isValid()) return;
        db.close();
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(name);
    }
    bool open(QString *error)
    {
        if (!QSqlDatabase::isDriverAvailable("QSQLITE"))
            return fail(error, QStringLiteral("Драйвер QSQLITE недоступен."));
        const QString path = QuoteStore::filePath();
        if (path.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath()))
            return fail(error, QStringLiteral("Не удалось создать каталог данных."));
        name = "quotes-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
        db = QSqlDatabase::addDatabase("QSQLITE", name);
        db.setDatabaseName(path);
        db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=1000");
        if (!db.open()) return fail(error, db.lastError().text());
        return true;
    }
    QSqlDatabase db;
private:
    QString name;
};

bool schemaState(const QSqlDatabase &db, bool &initialize, QString *error)
{
    QSqlQuery query(db);
    if (!query.exec("PRAGMA user_version") || !query.next()) return fail(error, query.lastError().text());
    const int version = query.value(0).toInt();
    if (version == 1) { initialize = false; return true; }
    if (version != 0) return fail(error, QStringLiteral("Неподдерживаемая версия базы цитат."));
    if (!query.exec("SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'")
        || !query.next()) return fail(error, query.lastError().text());
    if (query.value(0).toInt() != 0) return fail(error, QStringLiteral("Неизвестная структура базы цитат."));
    initialize = true;
    return true;
}

bool readLegacy(QStringList &quotes, QString *error)
{
    const QString path = QuoteStore::legacyFilePath();
    if (!QFileInfo::exists(path)) return true;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return fail(error, file.errorString());
    const QByteArray bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) return fail(error, file.errorString());
    QJsonParseError parse;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &parse);
    if (parse.error != QJsonParseError::NoError) return fail(error, parse.errorString());
    if (!doc.isObject()) return fail(error, QStringLiteral("Неверный формат прежнего JSON-сохранения."));
    const auto root = doc.object();
    if (!root["formatVersion"].isDouble() || root["formatVersion"].toDouble() != 1
        || !root["quotes"].isArray() || root["quotes"].toArray().isEmpty())
        return fail(error, QStringLiteral("Неверная версия или структура прежнего JSON-сохранения."));
    QStringList loaded;
    for (const auto &value : root["quotes"].toArray()) {
        if (!value.isString()) return fail(error, QStringLiteral("Цитата должна быть строкой."));
        loaded.append(value.toString());
    }
    quotes = loaded;
    return true;
}

bool writeQuotes(QSqlDatabase &db, const QStringList &quotes, bool initialize, QString *error)
{
    if (quotes.isEmpty()) return fail(error, QStringLiteral("Список цитат пуст."));
    if (!db.transaction()) return fail(error, db.lastError().text());
    auto rollback = [&](QString message) {
        if (!db.rollback()) message += QStringLiteral("; ошибка отката: %1").arg(db.lastError().text());
        return fail(error, message);
    };
    QSqlQuery query(db);
    if (initialize && !query.exec("CREATE TABLE quotes(position INTEGER PRIMARY KEY CHECK(position>=0), text TEXT NOT NULL)"))
        return rollback(query.lastError().text());
    if (!query.exec("DELETE FROM quotes")) return rollback(query.lastError().text());
    if (!query.prepare("INSERT INTO quotes(position,text) VALUES(?,?)")) return rollback(query.lastError().text());
    for (int i = 0; i < quotes.size(); ++i) {
        query.bindValue(0, i);
        query.bindValue(1, quotes.at(i).isNull() ? QStringLiteral("") : quotes.at(i));
        if (!query.exec()) return rollback(query.lastError().text());
    }
    query.finish();
    if (initialize && !query.exec("PRAGMA user_version=1")) return rollback(query.lastError().text());
    if (!db.commit()) return rollback(db.lastError().text());
    return true;
}
}

QString QuoteStore::filePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return dir.isEmpty() ? QString() : QDir(dir).filePath("quotes.db");
}

QString QuoteStore::legacyFilePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return dir.isEmpty() ? QString() : QDir(dir).filePath("quotes.json");
}

bool QuoteStore::load(QStringList &quotes, QString *error)
{
    Connection connection;
    if (!connection.open(error)) return false;
    bool initialize;
    if (!schemaState(connection.db, initialize, error)) return false;
    if (initialize) {
        QStringList initial = quotes;
        if (!readLegacy(initial, error) || !writeQuotes(connection.db, initial, true, error)) return false;
        quotes = initial;
        return true;
    }
    QSqlQuery query(connection.db);
    if (!query.exec("SELECT position,text,typeof(text) FROM quotes ORDER BY position"))
        return fail(error, query.lastError().text());
    QStringList loaded;
    while (query.next()) {
        if (query.value(0).toLongLong() != loaded.size() || query.value(2).toString() != "text")
            return fail(error, QStringLiteral("Повреждены данные цитат."));
        loaded.append(query.value(1).toString());
    }
    if (query.lastError().isValid()) return fail(error, query.lastError().text());
    if (loaded.isEmpty()) return fail(error, QStringLiteral("Сохранённый список цитат пуст."));
    quotes = loaded;
    return true;
}

bool QuoteStore::save(const QStringList &quotes, QString *error)
{
    if (quotes.isEmpty()) return fail(error, QStringLiteral("Список цитат пуст."));
    Connection connection;
    if (!connection.open(error)) return false;
    bool initialize;
    if (!schemaState(connection.db, initialize, error)) return false;
    return writeQuotes(connection.db, quotes, initialize, error);
}
