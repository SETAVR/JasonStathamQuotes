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
constexpr int BUSY_TIMEOUT_MS = 1000;
constexpr int SCHEMA_VERSION = 1;
constexpr int LEGACY_FORMAT_VERSION = 1;
bool fail(QString *error, const QString &text)
{
    if (error) *error = text;
    return false;
}

/**************************************************************************
 * Connection управляет временем жизни одного соединения SQLite.
 *************************************************************************/
class Connection
{
    Q_DISABLE_COPY(Connection)
public:
    Connection() = default;
    // Закрываем соединение и при обычном выходе, и при раннем возврате из-за ошибки.
    ~Connection()
    {
        if (!m_database.isValid()) return;
        m_database.close();
        // Сбрасываем последнюю ссылку перед удалением именованного соединения из Qt.
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_name);
    }
    // Создаём каталог при первом запуске и ограничиваем ожидание занятой базы.
    bool open(QString *error)
    {
        if (!QSqlDatabase::isDriverAvailable("QSQLITE"))
            return fail(error, QStringLiteral("Драйвер QSQLITE недоступен."));
        const QString path = QuoteStore::filePath();
        if (path.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath()))
            return fail(error, QStringLiteral("Не удалось создать каталог данных."));
        // Уникальное имя исключает конфликт с другим открытым соединением Qt.
        m_name = "quotes-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_database = QSqlDatabase::addDatabase("QSQLITE", m_name);
        m_database.setDatabaseName(path);
        m_database.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=%1").arg(BUSY_TIMEOUT_MS));
        if (!m_database.open()) return fail(error, m_database.lastError().text());
        return true;
    }
    QSqlDatabase m_database;
private:
    QString m_name;
};

// Не перезаписываем неизвестную схему базы данных.
bool schemaState(const QSqlDatabase &db, bool &initialize, QString *error)
{
    QSqlQuery query(db);
    if (!query.exec("PRAGMA user_version") || !query.next()) return fail(error, query.lastError().text());
    const int version = query.value(0).toInt();
    if (version == SCHEMA_VERSION) { initialize = false; return true; }
    if (version != 0) return fail(error, QStringLiteral("Неподдерживаемая версия базы цитат."));
    // Нулевая версия бывает и у чужих баз. Инициализируем только пустую базу.
    if (!query.exec("SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'")
        || !query.next()) return fail(error, query.lastError().text());
    if (query.value(0).toInt() != 0) return fail(error, QStringLiteral("Неизвестная структура базы цитат."));
    initialize = true;
    return true;
}

// Старый JSON читается только при инициализации новой базы.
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
    if (!root["formatVersion"].isDouble() || root["formatVersion"].toDouble() != LEGACY_FORMAT_VERSION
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

// Записываем список целиком. При любой ошибке отменяем транзакцию.
bool writeQuotes(QSqlDatabase &db, const QStringList &quotes, bool initialize, QString *error)
{
    if (!db.transaction()) return fail(error, db.lastError().text());
    auto rollback = [&](QString message) {
        if (!db.rollback()) message += QStringLiteral("; ошибка отката: %1").arg(db.lastError().text());
        return fail(error, message);
    };
    QSqlQuery query(db);
    if (initialize && !query.exec("CREATE TABLE quotes(position INTEGER PRIMARY KEY CHECK(position>=0), text TEXT NOT NULL)"))
        return rollback(query.lastError().text());
    // Удаление и вставки входят в одну транзакцию. При сбое вернётся прежний список.
    if (!query.exec("DELETE FROM quotes")) return rollback(query.lastError().text());
    if (!query.prepare("INSERT INTO quotes(position,text) VALUES(?,?)")) return rollback(query.lastError().text());
    for (int i = 0; i < quotes.size(); ++i) {
        // Позиция сохраняет порядок, даже если несколько цитат имеют один текст.
        query.bindValue(0, i);
        // Для поля NOT NULL заменяем отсутствующее значение QString пустой строкой.
        query.bindValue(1, quotes.at(i).isNull() ? QStringLiteral("") : quotes.at(i));
        if (!query.exec()) return rollback(query.lastError().text());
    }
    query.finish();
    if (initialize && !query.exec(QStringLiteral("PRAGMA user_version=%1").arg(SCHEMA_VERSION))) return rollback(query.lastError().text());
    if (!db.commit()) return rollback(db.lastError().text());
    return true;
}
}

// База хранится в профиле пользователя и доступна для записи независимо от пути к EXE.
QString QuoteStore::filePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return dir.isEmpty() ? QString() : QDir(dir).filePath("quotes.db");
}

// Путь прежнего сохранения нужен при первом переносе библиотеки в SQLite.
QString QuoteStore::legacyFilePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return dir.isEmpty() ? QString() : QDir(dir).filePath("quotes.json");
}

// При ошибке входной список остаётся прежним.
bool QuoteStore::load(QStringList &quotes, QString *error)
{
    Connection connection;
    if (!connection.open(error)) return false;
    bool initialize;
    if (!schemaState(connection.m_database, initialize, error)) return false;
    if (initialize) {
        // Если сохранения ещё нет, в новую базу попадут исходные цитаты.
        QStringList initial = quotes;
        if (!readLegacy(initial, error) || !writeQuotes(connection.m_database, initial, true, error)) return false;
        quotes = initial;
        return true;
    }
    QSqlQuery query(connection.m_database);
    if (!query.exec("SELECT position,text,typeof(text) FROM quotes ORDER BY position"))
        return fail(error, query.lastError().text());
    QStringList loaded;
    while (query.next()) {
        // Ожидаем непрерывные позиции от нуля и текст в каждой строке.
        if (query.value(0).toLongLong() != loaded.size() || query.value(2).toString() != "text")
            return fail(error, QStringLiteral("Повреждены данные цитат."));
        loaded.append(query.value(1).toString());
    }
    if (query.lastError().isValid()) return fail(error, query.lastError().text());
    quotes = loaded;
    return true;
}

// Перед записью проверяем схему, чтобы не заменить данные из другой версии базы.
bool QuoteStore::save(const QStringList &quotes, QString *error)
{
    Connection connection;
    if (!connection.open(error)) return false;
    bool initialize;
    if (!schemaState(connection.m_database, initialize, error)) return false;
    return writeQuotes(connection.m_database, quotes, initialize, error);
}
