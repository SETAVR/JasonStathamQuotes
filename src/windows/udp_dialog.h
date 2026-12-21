/**************************************************************************
 * UdpDialog управляет обменом цитатами по UDP и TCP.
 *************************************************************************/
#ifndef UDP_DIALOG_H
#define UDP_DIALOG_H
#include <QDialog>
class UdpChat;
class QComboBox;
class TcpExchange;
class QLineEdit;
class QSpinBox;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QLabel;

// Диалог передаёт цитату в библиотеку только после согласия получателя.
class UdpDialog : public QDialog
{
    Q_OBJECT
public:
    explicit UdpDialog(const QString &quote, QWidget *parent = nullptr);
    ~UdpDialog() override;
signals:
    void quoteAccepted(const QString &quote);
private:
    void setRunning(bool running);
    void log(const QString &message);
    UdpChat *m_chat;
    TcpExchange *m_tcp;
    QComboBox *m_protocol;
    QString m_quote;
    QLineEdit *m_name, *m_address;
    QSpinBox *m_port, *m_targetPort;
    QListWidget *m_peers;
    QPlainTextEdit *m_log;
    QPushButton *m_start, *m_stop, *m_find, *m_send;
    QLabel *m_status;
};
#endif
