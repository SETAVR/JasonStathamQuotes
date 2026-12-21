/**************************************************************************
 * TcpExchange передаёт одну цитату за соединение TCP.
 *************************************************************************/
#pragma once
#include <QTcpServer>

// Границу сообщения задаёт перевод строки. Переносы внутри цитаты экранирует JSON.
class TcpExchange : public QTcpServer
{
    Q_OBJECT
public:
    explicit TcpExchange(QObject *parent);
    void sendQuote(const QHostAddress &address, quint16 port, const QString &name, const QString &text);
    void stop();
signals:
    void received(const QString &name, const QString &text);
    void logLine(const QString &line);
private:
    void watch(QTcpSocket *socket);
};
