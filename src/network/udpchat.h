/**************************************************************************
 * UdpChat находит соседей и обменивается цитатами по UDP.
 *************************************************************************/
#ifndef UDPCHAT_H
#define UDPCHAT_H

#include <QObject>
#include <QHostAddress>
#include <QHash>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QSet>
#include <QQueue>
class QUdpSocket;
class QTimer;

// Общий порт служит для поиска, личный принимает цитаты и подтверждения доставки.
class UdpChat : public QObject
{
    Q_OBJECT
public:
    explicit UdpChat(QObject *parent = nullptr);
    ~UdpChat() override;
    bool start(const QString &name, quint16 port, QString *error = nullptr);
    void stop();
    bool isRunning() const;
    quint16 chatPort() const { return m_port; }
    QString instanceId() const { return m_id; }
    void discover();
    QString sendMessage(const QHostAddress &address, quint16 port, const QString &text,
                        bool requestAck, QString *error = nullptr);
    static QStringList localAddresses();
signals:
    void peerFound(const QString &id, const QString &name, const QHostAddress &address, quint16 port);
    void peerLeft(const QString &id, const QString &name);
    void messageReceived(const QString &name, const QString &text, const QHostAddress &address,
                         quint16 port, const QString &messageId);
    void deliveryConfirmed(const QString &messageId);
    void deliveryTimedOut(const QString &messageId);
    void networkError(const QString &message);
    void logLine(const QString &line);
private:
    // Сведения о найденном соседе нужны для отправки сообщения на его личный порт.
    struct Peer { QString m_name; QHostAddress m_address; quint16 m_port; };
    // Адрес и порт связывают подтверждение с получателем, время задаёт срок ожидания.
    struct Pending { QHostAddress m_address; quint16 m_port; qint64 m_started; };
    static QList<QHostAddress> broadcastTargets();
    void readSocket(QUdpSocket *socket);
    void handlePacket(const QJsonObject &packet, const QHostAddress &address, quint16 port);
    bool send(const QJsonObject &packet, const QHostAddress &address, quint16 port, QString *error = nullptr);
    void sendBye();
    QUdpSocket *m_chatSocket = nullptr;
    QUdpSocket *m_discoverySocket = nullptr;
    QTimer *m_ackTimer;
    QElapsedTimer m_clock;
    QString m_id, m_name;
    quint16 m_port = 0;
    QHash<QString, Peer> m_peers;
    QHash<QString, Pending> m_pending;
    QSet<QString> m_seen;
    QQueue<QString> m_seenOrder;
};
#endif
