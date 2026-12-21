#include "udpchat.h"
#include "protocol.h"
#include <QNetworkInterface>
#include <QUdpSocket>
#include <QUuid>
#include <QTimer>

namespace {
constexpr int ACK_CHECK_INTERVAL_MS = 250;
constexpr int ACK_TIMEOUT_MS = 3000;
constexpr int RECENT_MESSAGES_LIMIT = 1024;
}

// Один таймер проверяет сроки подтверждения всех отправленных сообщений.
UdpChat::UdpChat(QObject *parent) : QObject(parent), m_ackTimer(new QTimer(this))
{
    m_clock.start();
    m_ackTimer->setInterval(ACK_CHECK_INTERVAL_MS);
    connect(m_ackTimer, &QTimer::timeout, this, [this] {
        const auto ids = m_pending.keys();
        for (const auto &id : ids) {
            if (m_clock.elapsed() - m_pending.value(id).m_started >= ACK_TIMEOUT_MS) {
                m_pending.remove(id);
                emit logLine(QStringLiteral("[TIMEOUT] нет подтверждения, код %1").arg(id.left(Protocol::MESSAGE_ID_LENGTH)));
                emit deliveryTimedOut(id);
            }
        }
    });
}
UdpChat::~UdpChat() { stop(); }

// Возвращаем адреса IPv4 внешних интерфейсов без повторов и loopback.
QStringList UdpChat::localAddresses()
{
    QStringList result;
    for (const auto &address : QNetworkInterface::allAddresses())
        if (address.protocol() == QAbstractSocket::IPv4Protocol && !address.isLoopback())
            result.append(address.toString());
    result.removeDuplicates();
    return result;
}

// Широковещательные адреса активных интерфейсов и loopback для локальной проверки.
QList<QHostAddress> UdpChat::broadcastTargets()
{
    QList<QHostAddress> targets{QHostAddress(QHostAddress::Broadcast)};
    for (const auto &iface : QNetworkInterface::allInterfaces()) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning)
            || !(flags & QNetworkInterface::CanBroadcast) || (flags & QNetworkInterface::IsLoopBack)) continue;
        // Рассылка только по физическим Ethernet/Wi-Fi интерфейсам.
        if (iface.type() != QNetworkInterface::Ethernet && iface.type() != QNetworkInterface::Wifi) continue;
        for (const auto &entry : iface.addressEntries()) {
            const auto broadcast = entry.broadcast();
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !broadcast.isNull()
                && !targets.contains(broadcast)) targets.append(broadcast);
        }
    }
    targets.append(QHostAddress(QHostAddress::LocalHost));
    return targets;
}

// Проверяем фактическое состояние обоих сокетов после привязки к портам.
bool UdpChat::isRunning() const
{
    return m_chatSocket && m_discoverySocket && m_port != 0
        && m_chatSocket->state() == QAbstractSocket::BoundState
        && m_discoverySocket->state() == QAbstractSocket::BoundState;
}

// Запускаем сеанс, только если удалось открыть оба порта.
bool UdpChat::start(const QString &name, quint16 port, QString *error)
{
    stop();
    auto fail = [error](const QString &text) { if (error) *error = text; return false; };
    if (name.trimmed().isEmpty() || name.trimmed().size() > Protocol::MAX_NAME_LENGTH)
        return fail(QStringLiteral("Укажите имя длиной от 1 до %1 символов").arg(Protocol::MAX_NAME_LENGTH));
    if (port == 0 || port == Protocol::DISCOVERY_PORT)
        return fail(QStringLiteral("Порт %1 занят обнаружением; выберите другой порт чата").arg(Protocol::DISCOVERY_PORT));
    m_name = name.trimmed();
    m_id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_chatSocket = new QUdpSocket(this);
    m_discoverySocket = new QUdpSocket(this);
    for (auto *socket : {m_chatSocket, m_discoverySocket}) {
        connect(socket, &QUdpSocket::readyRead, this, [this, socket] { readSocket(socket); });
        connect(socket, &QUdpSocket::errorOccurred, this, [this, socket](QAbstractSocket::SocketError) {
            emit networkError(socket->errorString());
        });
    }
    // Личный порт занимает один экземпляр. Порт обнаружения делят все экземпляры.
    if (!m_chatSocket->bind(QHostAddress::AnyIPv4, port, QUdpSocket::DontShareAddress)) {
        const auto message = QStringLiteral("Порт чата %1 занят или недоступен: %2").arg(port).arg(m_chatSocket->errorString());
        stop(); return fail(message);
    }
    if (!m_discoverySocket->bind(QHostAddress::AnyIPv4, Protocol::DISCOVERY_PORT,
        QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        const auto message = QStringLiteral("Не удалось открыть порт обнаружения %1: %2")
            .arg(Protocol::DISCOVERY_PORT).arg(m_discoverySocket->errorString());
        stop(); return fail(message);
    }
    m_port = port;
    m_ackTimer->start();
    emit logLine(QStringLiteral("[BIND] чат %1, обнаружение %2").arg(port).arg(Protocol::DISCOVERY_PORT));
    discover();
    return true;
}

// Уведомляем соседей до закрытия сокетов и очищаем историю текущего сеанса.
void UdpChat::stop()
{
    if (isRunning()) sendBye();
    m_ackTimer->stop();
    for (auto **socket : {&m_chatSocket, &m_discoverySocket}) {
        if (!*socket) continue;
        disconnect(*socket, nullptr, this, nullptr);
        (*socket)->close();
        (*socket)->deleteLater();
        *socket = nullptr;
    }
    m_port = 0;
    m_pending.clear(); m_peers.clear(); m_seen.clear(); m_seenOrder.clear();
}

// Сериализуем пакет и проверяем фактический размер отправленной датаграммы.
bool UdpChat::send(const QJsonObject &packet, const QHostAddress &address, quint16 port, QString *error)
{
    auto fail = [this, error](const QString &text) {
        if (error) *error = text;
        emit networkError(text); return false;
    };
    if (!isRunning()) return fail(QStringLiteral("Сначала запустите сеть"));
    const auto data = Protocol::encode(packet);
    if (data.size() > Protocol::MAX_DATAGRAM_BYTES)
        return fail(QStringLiteral("Пакет %1 байт превышает лимит %2 байт. Сократите текст, чтобы избежать фрагментации.")
            .arg(data.size()).arg(Protocol::MAX_DATAGRAM_BYTES));
    if (m_chatSocket->writeDatagram(data, address, port) != data.size())
        return fail(QStringLiteral("Отправка на %1:%2: %3").arg(address.toString()).arg(port).arg(m_chatSocket->errorString()));
    return true;
}

// Обнаружение использует общий порт, сообщения идут на личные порты.
void UdpChat::discover()
{
    if (!isRunning()) return;
    const QJsonObject packet{{"type", "hello"}, {"id", m_id}, {"name", m_name}, {"port", int(m_port)}};
    int sent = 0;
    const auto targets = broadcastTargets();
    for (const auto &address : targets) if (send(packet, address, Protocol::DISCOVERY_PORT)) ++sent;
    emit logLine(QStringLiteral("[DISCOVER] объявление отправлено: %1 из %2 адресов").arg(sent).arg(targets.size()));
}

// Соседи уведомляются о штатном завершении сеанса.
void UdpChat::sendBye()
{
    const QJsonObject packet{{"type", "bye"}, {"id", m_id}, {"name", m_name}};
    for (const auto &address : broadcastTargets()) send(packet, address, Protocol::DISCOVERY_PORT);
    // Личное прощание также доходит до каждого процесса на том же компьютере.
    for (const auto &peer : m_peers) send(packet, peer.m_address, peer.m_port);
    emit logLine(QStringLiteral("[BYE] отправлено прощание"));
}

// Проверяем адрес и размер до отправки и ожидаем ACK по UUID.
QString UdpChat::sendMessage(const QHostAddress &address, quint16 port, const QString &text,
                            bool requestAck, QString *error)
{
    auto fail = [error](const QString &message) { if (error) *error = message; return QString(); };
    if (!isRunning()) return fail(QStringLiteral("Сначала запустите сеть"));
    if (address.isNull() || address.protocol() != QAbstractSocket::IPv4Protocol || address == QHostAddress::AnyIPv4
        || address == QHostAddress::Broadcast || address.isMulticast())
        return fail(QStringLiteral("Укажите IPv4-адрес конкретного получателя"));
    if (!port || port == Protocol::DISCOVERY_PORT) return fail(QStringLiteral("Неверный порт получателя: нужен личный порт чата"));
    if (text.trimmed().isEmpty()) return fail(QStringLiteral("Пустое сообщение не отправляется"));
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QJsonObject packet{{"type", "msg"}, {"id", m_id}, {"name", m_name}, {"port", int(m_port)},
        {"msgId", id}, {"text", text}, {"ack", requestAck}};
    if (!send(packet, address, port, error)) return {};
    if (requestAck) m_pending.insert(id, Pending{address, port, m_clock.elapsed()});
    emit logLine(QStringLiteral("[SEND] %1:%2, %3 байт, код %4")
        .arg(address.toString()).arg(port).arg(Protocol::encode(packet).size()).arg(id.left(Protocol::MESSAGE_ID_LENGTH)));
    return id;
}

// Один readyRead обслуживает все накопившиеся датаграммы.
void UdpChat::readSocket(QUdpSocket *socket)
{
    while (socket && socket->hasPendingDatagrams()) {
        const auto size = socket->pendingDatagramSize();
        if (size < 0) { emit networkError(socket->errorString()); break; }
        QByteArray data(int(size), Qt::Uninitialized);
        QHostAddress address; quint16 port = 0;
        const auto read = socket->readDatagram(data.data(), data.size(), &address, &port);
        if (read < 0) { emit networkError(socket->errorString()); break; }
        data.resize(int(read));
        QJsonObject packet; QString error;
        if (!Protocol::decode(data, &packet, &error)) {
            emit logLine(QStringLiteral("[DROP] %1:%2: %3").arg(address.toString()).arg(port).arg(error));
            continue;
        }
        handlePacket(packet, address, port);
    }
}

// Фильтрация собственного UUID, ACK по адресу/порту и подавление повторов.
void UdpChat::handlePacket(const QJsonObject &packet, const QHostAddress &address, quint16 sourcePort)
{
    const auto id = packet["id"].toString();
    // Собственная широковещательная рассылка может вернуться на тот же компьютер.
    if (id == m_id) return;
    const auto type = packet["type"].toString();
    const auto name = packet["name"].toString();
    if (type == "hello" || type == "hello_ack") {
        const auto port = quint16(packet["port"].toInt());
        m_peers.insert(id, Peer{name, address, port});
        emit peerFound(id, name, address, port);
        emit logLine(QStringLiteral("[%1] %2 (%3:%4)").arg(type.toUpper(), name, address.toString()).arg(port));
        if (type == "hello") send({{"type", "hello_ack"}, {"id", m_id}, {"name", m_name}, {"port", int(m_port)}}, address, port);
    } else if (type == "bye") {
        if (m_peers.remove(id)) { emit peerLeft(id, name); emit logLine(QStringLiteral("[BYE] %1 вышел из сети").arg(name)); }
    } else if (type == "msg") {
        const auto msgId = packet["msgId"].toString();
        // Подтверждаем и повторный пакет на случай потери первого ACK.
        if (packet["ack"].toBool()) send({{"type", "ack"}, {"id", m_id}, {"ackFor", msgId}}, address, sourcePort);
        // В окно передаём только первое сообщение с этой парой отправителя и номера.
        const auto key = id + ":" + msgId;
        if (!m_seen.contains(key)) {
            m_seen.insert(key); m_seenOrder.enqueue(key);
            if (m_seenOrder.size() > RECENT_MESSAGES_LIMIT) m_seen.remove(m_seenOrder.dequeue());
            emit messageReceived(name, packet["text"].toString(), address, sourcePort, msgId);
            emit logLine(QStringLiteral("[RECV] %1, код %2").arg(name, msgId.left(Protocol::MESSAGE_ID_LENGTH)));
        }

    } else if (type == "ack") {
        const auto msgId = packet["ackFor"].toString();
        const auto it = m_pending.constFind(msgId);
        // Засчитываем ACK, только если адрес и порт совпали с адресатом сообщения.
        if (it != m_pending.cend() && it->m_address == address && it->m_port == sourcePort) {
            m_pending.remove(msgId);
            emit logLine(QStringLiteral("[ACK] подтверждена доставка, код %1").arg(msgId.left(Protocol::MESSAGE_ID_LENGTH)));
            emit deliveryConfirmed(msgId);
        }
    }
}
