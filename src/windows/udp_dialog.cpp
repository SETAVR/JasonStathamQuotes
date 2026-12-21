#include "udp_dialog.h"
#include "app_log.h"
#include "network/udpchat.h"
#include "network/protocol.h"
#include <QLineEdit>
#include <QSpinBox>
#include "tcp_exchange.h"
#include <QComboBox>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QHBoxLayout>

namespace {
constexpr int DIALOG_WIDTH = 650;
constexpr int DIALOG_HEIGHT = 510;
constexpr int MIN_CHAT_PORT = 1024;
constexpr int SECOND_CHAT_PORT = 45456;
}

// Общая форма выбора адресата и подтверждения приёма для обоих протоколов.
UdpDialog::UdpDialog(const QString &quote, QWidget *parent)
    : QDialog(parent), m_chat(new UdpChat(this)), m_tcp(new TcpExchange(this)), m_quote(quote)
{
    setWindowTitle(QStringLiteral("Обмен цитатами по UDP и TCP")); resize(DIALOG_WIDTH, DIALOG_HEIGHT);
    auto *root = new QVBoxLayout(this);
    auto *preview = new QLabel(QStringLiteral("Цитата для отправки: %1").arg(quote.isEmpty() ? QStringLiteral("не выбрана") : quote), this);
    preview->setWordWrap(true); preview->setTextFormat(Qt::PlainText); root->addWidget(preview);
    auto *row = new QHBoxLayout;
    m_protocol = new QComboBox(this);
    m_protocol->setObjectName("exchangeProtocol");
    m_protocol->addItems({"UDP", "TCP"});
    row->addWidget(m_protocol);
    m_name = new QLineEdit(QStringLiteral("Читатель"), this); m_name->setMaxLength(Protocol::MAX_NAME_LENGTH); m_name->setObjectName("udpName");
    m_port = new QSpinBox(this); m_port->setRange(MIN_CHAT_PORT, Protocol::MAX_CHAT_PORT); m_port->setValue(Protocol::DEFAULT_CHAT_PORT); m_port->setObjectName("udpPort");
    m_start = new QPushButton(QStringLiteral("Запустить"), this); m_start->setObjectName("udpStart");
    m_stop = new QPushButton(QStringLiteral("Остановить"), this); m_stop->setObjectName("udpStop");
    row->addWidget(new QLabel(QStringLiteral("Имя:"), this)); row->addWidget(m_name, 1);
    row->addWidget(new QLabel(QStringLiteral("Порт:"), this)); row->addWidget(m_port); row->addWidget(m_start); row->addWidget(m_stop); root->addLayout(row);
    auto *peersLabel = new QLabel(QStringLiteral("Соседи (порт обнаружения %1)").arg(Protocol::DISCOVERY_PORT), this);
    root->addWidget(peersLabel);
    m_peers = new QListWidget(this); m_peers->setObjectName("udpPeers"); root->addWidget(m_peers);
    m_find = new QPushButton(QStringLiteral("Найти соседей"), this); root->addWidget(m_find);
    auto *target = new QHBoxLayout;
    m_address = new QLineEdit("127.0.0.1", this); m_address->setObjectName("udpAddress");
    m_targetPort = new QSpinBox(this); m_targetPort->setRange(MIN_CHAT_PORT, Protocol::MAX_CHAT_PORT); m_targetPort->setValue(SECOND_CHAT_PORT); m_targetPort->setObjectName("udpTargetPort");
    m_send = new QPushButton(QStringLiteral("Отправить цитату"), this); m_send->setObjectName("udpSend");
    target->addWidget(new QLabel(QStringLiteral("Адресат:"), this)); target->addWidget(m_address, 1); target->addWidget(m_targetPort); target->addWidget(m_send); root->addLayout(target);
    m_status = new QLabel(this); m_status->setWordWrap(true); m_status->setObjectName("udpStatus"); root->addWidget(m_status);
    m_log = new QPlainTextEdit(this); m_log->setReadOnly(true); m_log->setObjectName("udpLog"); root->addWidget(m_log);
    // Список соседей нужен только UDP. Для TCP адрес и порт вводят вручную.
    connect(m_protocol, &QComboBox::currentIndexChanged, this, [this, peersLabel](int index) {
        peersLabel->setVisible(index == 0);
        m_peers->setVisible(index == 0);
        m_find->setVisible(index == 0);
    });
    connect(m_start, &QPushButton::clicked, this, [this] {
        QString error;
        if (m_protocol->currentText() == "TCP") {
            if (m_name->text().trimmed().isEmpty()) { log(QStringLiteral("Укажите имя.")); return; }
            if (!m_tcp->listen(QHostAddress::AnyIPv4, quint16(m_port->value()))) {
                log(m_tcp->errorString());
                return;
            }
        } else if (!m_chat->start(m_name->text(), quint16(m_port->value()), &error)) { log(error); return; }
        setRunning(true);
    });
    connect(m_stop, &QPushButton::clicked, this, [this] { m_chat->stop(); m_tcp->stop(); m_peers->clear(); setRunning(false); });
    connect(m_find, &QPushButton::clicked, m_chat, &UdpChat::discover);
    connect(m_send, &QPushButton::clicked, this, [this] {
        QHostAddress address; QString error;
        if (!address.setAddress(m_address->text().trimmed())) { log(QStringLiteral("Неверный IP-адрес.")); return; }
        if (m_tcp->isListening()) {
            m_tcp->sendQuote(address, quint16(m_targetPort->value()), m_name->text().trimmed(), m_quote);
            return;
        }
        const auto id = m_chat->sendMessage(address, quint16(m_targetPort->value()), m_quote, true, &error);
        log(id.isEmpty() ? error : QStringLiteral("[%1] ожидается подтверждение").arg(id.left(Protocol::MESSAGE_ID_LENGTH)));
    });
    connect(m_chat, &UdpChat::logLine, this, &UdpDialog::log);
    connect(m_chat, &UdpChat::networkError, this, &UdpDialog::log);
    connect(m_chat, &UdpChat::deliveryConfirmed, this, [this](const QString &id) { log(QStringLiteral("[%1] цитата доставлена").arg(id.left(Protocol::MESSAGE_ID_LENGTH))); });
    connect(m_chat, &UdpChat::deliveryTimedOut, this, [this](const QString &id) { log(QStringLiteral("[%1] доставка не подтверждена").arg(id.left(Protocol::MESSAGE_ID_LENGTH))); });
    connect(m_chat, &UdpChat::peerFound, this, [this](const QString &id, const QString &name, const QHostAddress &address, quint16 port) {
        // Повторный ответ знакомого узла обновляет его адрес в уже существующей строке.
        QListWidgetItem *item = nullptr;
        for (int i = 0; i < m_peers->count(); ++i) if (m_peers->item(i)->data(Qt::UserRole).toString() == id) { item = m_peers->item(i); break; }
        if (!item) item = new QListWidgetItem(m_peers);
        item->setText(QStringLiteral("%1 — %2:%3").arg(name, address.toString()).arg(port));
        // Храним адрес и порт отдельно, чтобы не разбирать текст строки при выборе соседа.
        item->setData(Qt::UserRole, id); item->setData(Qt::UserRole + 1, address.toString()); item->setData(Qt::UserRole + 2, port);
    });
    connect(m_peers, &QListWidget::itemSelectionChanged, this, [this] {
        const auto *item = m_peers->currentItem(); if (!item) return;
        m_address->setText(item->data(Qt::UserRole + 1).toString()); m_targetPort->setValue(item->data(Qt::UserRole + 2).toInt());
    });
    connect(m_chat, &UdpChat::peerLeft, this, [this](const QString &id, const QString &) {
        for (int i = m_peers->count() - 1; i >= 0; --i) if (m_peers->item(i)->data(Qt::UserRole).toString() == id) delete m_peers->takeItem(i);
    });
    // Для обоих протоколов решение о добавлении принимает получатель.
    auto confirm = [this](const QString &name, const QString &text) {
        const auto message = QStringLiteral("%1 прислал цитату:\n\n%2\n\nДобавить в библиотеку?").arg(name, text);
        // Сетевой ввод отображается как текст, а не как HTML.
        // Обработчик сокета должен завершиться до ответа пользователя.
        auto *question = new QMessageBox(QMessageBox::Question, QStringLiteral("Получена цитата"), message,
            QMessageBox::Yes | QMessageBox::No, this);
        question->setAttribute(Qt::WA_DeleteOnClose);
        question->setTextFormat(Qt::PlainText);
        question->setDefaultButton(QMessageBox::No);
        connect(question, &QMessageBox::finished, this, [this, text](int result) {
            if (result == QMessageBox::Yes) emit quoteAccepted(text);
        });
        question->open();
    };
    connect(m_chat, &UdpChat::messageReceived, this, confirm);
    connect(m_tcp, &TcpExchange::received, this, confirm);
    connect(m_tcp, &TcpExchange::logLine, this, &UdpDialog::log);
    setRunning(false);
}
UdpDialog::~UdpDialog() { m_chat->stop(); }
// Состояние кнопок соответствует состоянию сокетов.
void UdpDialog::setRunning(bool running)
{
    m_protocol->setEnabled(!running);
    m_start->setEnabled(!running); m_stop->setEnabled(running); m_name->setEnabled(!running); m_port->setEnabled(!running);
    m_find->setEnabled(running); m_send->setEnabled(running && !m_quote.isEmpty());
    m_status->setText(running ? QStringLiteral("Приём включён на порту %1").arg(m_port->value()) : QStringLiteral("Сеть остановлена"));
}
// Сетевые события видны в диалоге и в пользовательском лог-файле.
void UdpDialog::log(const QString &message)
{
    m_log->appendPlainText(message);
    AppLog::write(QStringLiteral("%1: %2").arg(m_protocol->currentText(), message));
}
