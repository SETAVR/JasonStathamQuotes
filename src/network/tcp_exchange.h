#pragma once
#include <QTcpServer>

// Обмен одной цитатой за соединение. Переносы внутри текста экранируются JSON.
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
