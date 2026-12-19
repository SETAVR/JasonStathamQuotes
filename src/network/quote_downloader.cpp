#include "quote_downloader.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

namespace {
constexpr int MAX_REPLY_BYTES = 4 * 1024 * 1024;
constexpr int TRANSFER_TIMEOUT_MS = 15000;
}

QuoteDownloader::QuoteDownloader(QObject *parent) : QObject(parent), m_network(new QNetworkAccessManager(this)) {}
// HTTP-запрос асинхронен; размер и время ответа ограничены.
void QuoteDownloader::fetch(const QUrl &url)
{
    if (m_reply) return;
    if (!url.isValid() || url.host().isEmpty() || (url.scheme() != "http" && url.scheme() != "https")) {
        emit errorOccurred(QStringLiteral("Укажите корректную ссылку HTTP или HTTPS.")); return;
    }
    m_data.clear(); m_error.clear();
    QNetworkRequest request(url); request.setTransferTimeout(TRANSFER_TIMEOUT_MS);
    request.setRawHeader("Accept", "application/json, application/xml, text/xml");
    m_reply = m_network->get(request);
    connect(m_reply, &QNetworkReply::readyRead, this, [this] {
        m_data += m_reply->readAll();
        if (m_data.size() > MAX_REPLY_BYTES) { m_error = QStringLiteral("Ответ больше 4 МиБ."); m_reply->abort(); }
    });
    connect(m_reply, &QNetworkReply::finished, this, [this] {
        auto *reply = m_reply.data();
        if (!reply) return;
        m_data += reply->readAll();
        QString error = m_error;
        if (error.isEmpty() && reply->error() != QNetworkReply::NoError) error = reply->errorString();
        if (m_data.size() > MAX_REPLY_BYTES) error = QStringLiteral("Ответ больше 4 МиБ.");
        const auto contentType = reply->header(QNetworkRequest::ContentTypeHeader).toString();
        const QString format = contentType.contains("xml", Qt::CaseInsensitive) || reply->url().path().endsWith(".xml", Qt::CaseInsensitive) ? "xml" : "json";
        const QByteArray data = m_data;
        m_reply.clear(); reply->deleteLater(); m_data.clear();
        if (!error.isEmpty()) emit errorOccurred(error);
        else emit downloaded(data, format);
    });
}
// Отмена отсоединяет обработчики до уничтожения окна.
void QuoteDownloader::cancel()
{
    if (!m_reply) return;
    disconnect(m_reply, nullptr, this, nullptr);
    m_reply->abort(); m_reply->deleteLater(); m_reply.clear(); m_data.clear();
}
