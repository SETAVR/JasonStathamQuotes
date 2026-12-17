#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QPointer>
#include <QWidget>
#include "quotelabel.h"

class QPushButton;
class QTimer;
class QVBoxLayout;
class QStringListModel;
class QListView;
class QThread;
class QCloseEvent;
class QuoteLoader;
class QuoteDownloader;

// Главное окно: общая модель цитат, управление импортом, обменом и сохранением.
class MainWindow : public QWidget
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

signals:
    void loadQuotesRequested(const QString &path);
    void parseDownloadedQuotes(const QByteArray &data, const QString &format);

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void showQuote(bool animated = false);
    void toggleQuote();
    void toggleAutoChange();
    void stopAutoChange();
    void updateQuote();
    void chooseQuotesFile();
    void exportQuotes();
    void exchangeQuotes();
    void addQuote();
    void removeQuote();
    void appendQuotes(const QStringList &quotes);
    void chooseQuotesUrl();
    void setImportBusy(bool busy);
    void shutdownLoader();

    QStringListModel *m_model;
    QListView *m_view;
    int m_index = 0;
    QPointer<QuoteLabel> m_quoteLabel;
    QVBoxLayout *m_layout;
    QPushButton *m_visibilityButton;
    QPushButton *m_autoButton;
    QTimer *m_timer;
    QPushButton *m_loadButton;
    QThread *m_loadThread;
    QuoteLoader *m_loader;
    QuoteDownloader *m_downloader;
    QPushButton *m_networkButton;
    QString m_lastDirectory;
    QString m_lastUrl;
    bool m_closing = false;
    bool m_storageUsable = true;
};

#endif
