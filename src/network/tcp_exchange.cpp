#include "tcp_exchange.h"
#include "protocol.h"
#include <QJsonDocument>
#include <QTcpSocket>
#include <QTimer>

namespace {
constexpr int TIMEOUT_MS = 5000;
constexpr int MAX_LINE_BYTES = 64 * 1024;
constexpr int MAX_CLIENTS = 16;
}

// readyRead может прийти несколько раз. Ждём всю строку без блокировки интерфейса.
TcpExchange::TcpExchange(QObject *parent) : QTcpServer(parent)
{
    connect(this, &QTcpServer::newConnection, this, [this] {
        while (hasPendingConnections()) {
            auto *socket = nextPendingConnection();
            if (findChildren<QTcpSocket *>().size() > MAX_CLIENTS) {
                socket->abort();
                socket->deleteLater();
                continue;
            }
            watch(socket);
            // Ограничиваем буфер на случай, если клиент так и не пришлёт конец строки.
            socket->setReadBufferSize(MAX_LINE_BYTES);
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
                // Неполная строка может продолжиться в следующем пакете.
                if (!socket->canReadLine() && socket->bytesAvailable() < MAX_LINE_BYTES) return;
                const auto line = socket->readLine();
                // Закрываем соединение до запроса подтверждения у пользователя.
                socket->disconnectFromHost();
                const auto obj = QJsonDocument::fromJson(line).object();
                const auto name = obj["name"].toString().trimmed();
                const auto text = obj["text"].toString();
                if (!line.endsWith('\n') || name.isEmpty() || name.size() > Protocol::MAX_NAME_LENGTH
                    || text.trimmed().isEmpty()) {
                    emit logLine(QStringLiteral("Некорректное сообщение TCP."));
                    return;
                }
                emit logLine(QStringLiteral("Получена цитата TCP от %1").arg(name));
                emit received(name, text);
            });
        }
    });
}

// Ограничиваем время ожидания и освобождаем сокеты при отказе и разрыве связи.
void TcpExchange::watch(QTcpSocket *socket)
{
    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    connect(socket, &QTcpSocket::errorOccurred, this, [this, socket](QAbstractSocket::SocketError error) {
        if (error != QAbstractSocket::RemoteHostClosedError)
            emit logLine(socket->errorString());
        socket->deleteLater();
    });
    // Сокет служит контекстом таймера. После удаления сокета вызов отменится.
    QTimer::singleShot(TIMEOUT_MS, socket, [this, socket] {
        emit logLine(QStringLiteral("Истекло время ожидания TCP."));
        socket->abort();
        socket->deleteLater();
    });
}

// Qt отправляет буфер асинхронно и закрывает соединение после записи.
void TcpExchange::sendQuote(const QHostAddress &address, quint16 port, const QString &name, const QString &text)
{
    const auto line = Protocol::encode({{"name", name}, {"text", text}}) + '\n';
    if (line.size() > MAX_LINE_BYTES || text.trimmed().isEmpty()) {
        emit logLine(QStringLiteral("Пустая или слишком длинная цитата."));
        return;
    }
    auto *socket = new QTcpSocket(this);
    watch(socket);
    connect(socket, &QTcpSocket::connected, this, [this, socket, line] {
        if (socket->write(line) == line.size()) emit logLine(QStringLiteral("Цитата отправлена по TCP."));
        else emit logLine(socket->errorString());
        socket->disconnectFromHost();
    });
    socket->connectToHost(address, port);
}

// Закрываем также незавершённые соединения при остановке обмена.
void TcpExchange::stop()
{
    close();
    for (auto *socket : findChildren<QTcpSocket *>()) {
        socket->abort();
        socket->deleteLater();
    }
}
