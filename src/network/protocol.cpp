#include "protocol.h"
#include <QJsonDocument>

// Одна строка JSON подходит и для датаграммы UDP, и для сообщения TCP.
QByteArray Protocol::encode(const QJsonObject &packet)
{
    return QJsonDocument(packet).toJson(QJsonDocument::Compact);
}

// Проверяем размер, тип и обязательные поля до передачи пакета обработчику.
bool Protocol::decode(const QByteArray &data, QJsonObject *packet, QString *error)
{
    auto fail = [error](const QString &text) { if (error) *error = text; return false; };
    if (data.isEmpty()) return fail(QStringLiteral("Пустая датаграмма"));
    if (data.size() > MAX_DATAGRAM_BYTES)
        return fail(QStringLiteral("Датаграмма больше %1 байт").arg(MAX_DATAGRAM_BYTES));
    QJsonParseError parseError;
    const auto doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return fail(QStringLiteral("Ошибка JSON: %1").arg(parseError.errorString()));
    if (!doc.isObject()) return fail(QStringLiteral("Ожидался JSON-объект"));
    const auto obj = doc.object();
    auto hasText = [&obj](const char *key) {
        return obj[key].isString() && !obj[key].toString().trimmed().isEmpty();
    };
    if (!hasText("type") || !hasText("id"))
        return fail(QStringLiteral("Нужны непустые строковые поля type и id"));
    const auto type = obj["type"].toString();
    if (type != "hello" && type != "hello_ack" && type != "msg" && type != "ack" && type != "bye")
        return fail(QStringLiteral("Неизвестный тип пакета: %1").arg(type));
    if (type == "hello" || type == "hello_ack" || type == "msg") {
        // Проверяем диапазон и целую часть до преобразования номера порта в quint16.
        const double port = obj["port"].toDouble(-1);
        if (!hasText("name") || !obj["port"].isDouble() || port < 1 || port > MAX_CHAT_PORT
            || port != int(port) || port == DISCOVERY_PORT)
            return fail(QStringLiteral("Неверные имя или порт чата"));
    }
    if (type == "msg" && (!hasText("msgId") || !hasText("text") || !obj["ack"].isBool()))
        return fail(QStringLiteral("Неверные поля сообщения msgId, text или ack"));
    if (type == "ack" && !hasText("ackFor")) return fail(QStringLiteral("Нет ackFor"));
    if (type == "bye" && !hasText("name")) return fail(QStringLiteral("Нет имени отправителя"));
    if (packet) *packet = obj;
    return true;
}
