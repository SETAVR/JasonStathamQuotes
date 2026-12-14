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

class MainWindow : public QWidget
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

signals:
    void loadQuotesRequested(const QString &path);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void showQuote(bool animated = false);
    void toggleQuote();
    void toggleAutoChange();
    void stopAutoChange();
    void updateQuote();
    void chooseQuotesFile();
    void addQuote();
    void removeQuote();
    void appendQuotes(const QStringList &quotes);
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
    bool m_closing = false;
    bool m_storageUsable = true;
};

#endif
