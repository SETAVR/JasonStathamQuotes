/**************************************************************************
 * QuoteDownloader загружает цитаты по HTTP и HTTPS.
 *************************************************************************/
#ifndef QUOTE_DOWNLOADER_H
#define QUOTE_DOWNLOADER_H
#include <QObject>
#include <QPointer>
#include <QUrl>
class QNetworkAccessManager;
class QNetworkReply;

// Объект следит за размером ответа и позволяет прервать запрос при закрытии окна.
class QuoteDownloader : public QObject
{
    Q_OBJECT
public:
    explicit QuoteDownloader(QObject *parent = nullptr);
    void fetch(const QUrl &url);
    void cancel();
signals:
    void downloaded(const QByteArray &data, const QString &format);
    void errorOccurred(const QString &message);
private:
    QNetworkAccessManager *m_network;
    QPointer<QNetworkReply> m_reply;
    QByteArray m_data;
    QString m_error;
};
#endif
