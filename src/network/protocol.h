/**************************************************************************
 * Правила упаковки и проверки сообщений UDP.
 *************************************************************************/
#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QByteArray>
#include <QJsonObject>
#include <QString>

namespace Protocol {
constexpr quint16 DEFAULT_CHAT_PORT = 45454;
constexpr quint16 DISCOVERY_PORT = 45455;
constexpr int MAX_NAME_LENGTH = 40;
constexpr int MAX_CHAT_PORT = 65535;
constexpr int MESSAGE_ID_LENGTH = 8;
constexpr int MAX_DATAGRAM_BYTES = 1400;
// Компактный JSON уменьшает размер сетевого пакета.
QByteArray encode(const QJsonObject &packet);
// Заполняем packet только после проверки обязательных полей.
bool decode(const QByteArray &data, QJsonObject *packet, QString *error);
}
#endif
