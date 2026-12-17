#include "mainwindow.h"
#include "quote_delegate.h"
#include "quote_loader.h"
#include "quote_store.h"
#include "quote_downloader.h"
#include "quote_formats.h"
#include "udp_dialog.h"

#include <QCloseEvent>
#include <QFileDialog>
#include <QInputDialog>
#include <QHBoxLayout>
#include <QGraphicsOpacityEffect>
#include <QListView>
#include <QMessageBox>
#include <QPushButton>
#include <QPropertyAnimation>
#include <QShortcut>
#include <QSettings>
#include <QCoreApplication>
#include <QFileInfo>
#include <QLineEdit>
#include <QKeyEvent>
#include <QStringListModel>
#include <QTimer>
#include <QThread>
#include <QVBoxLayout>

namespace {
constexpr int WINDOW_WIDTH = 720;
constexpr int WINDOW_HEIGHT = 500;
constexpr int LAYOUT_MARGIN = 11;
constexpr int LAYOUT_SPACING = 6;
constexpr int QUOTE_INTERVAL_MS = 5000;
constexpr int FADE_DURATION_MS = 300;
}

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("Библиотека цитат Джейсона Стейтема"));
    resize(WINDOW_WIDTH, WINDOW_HEIGHT);
    m_model = new QStringListModel(this);
    m_model->setObjectName("quoteModel");
    m_model->setStringList({QStringLiteral("Упал - вставай. Встал - упай. Чокопай"),
                QStringLiteral("В жизни всегда есть две дороги: одна - первая, а другая - вторая."),
                QStringLiteral("Запомни: всего одна ошибка – и ты ошибся."),
                QStringLiteral("Как говорил мой дед: «Я твой дед»."),
                QStringLiteral("Слово - не воробей. Вообще ничто не воробей, кроме самого воробья."),
                QStringLiteral("Если тебе где-то не рады в рваных носках, то и в целых туда идти не стоит."),
                QStringLiteral("Если закрыть глаза, становится темно."),
                QStringLiteral("Кто рано встаёт - тому весь день спать хочется."),
                QStringLiteral("Ради денег люди готовы пойти на всё, даже на работу.")});
    QStringList savedQuotes = m_model->stringList();
    QString storageError;
    m_storageUsable = QuoteStore::load(savedQuotes, &storageError);
    if (m_storageUsable) {
        m_model->setStringList(savedQuotes);
    } else {
        QTimer::singleShot(0, this, [this, storageError] {
            QMessageBox::warning(this, QStringLiteral("Восстановление цитат"),
                QStringLiteral("Не удалось восстановить цитаты: %1\n"
                    "Показан исходный список. Файл сохранения не будет перезаписан.").arg(storageError));
        });
    }
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(LAYOUT_MARGIN, LAYOUT_MARGIN, LAYOUT_MARGIN, LAYOUT_MARGIN);
    m_layout->setSpacing(LAYOUT_SPACING);

    auto *actions = new QHBoxLayout;
    auto *addButton = new QPushButton(QStringLiteral("Добавить"), this);
    addButton->setObjectName("addButton");
    auto *removeButton = new QPushButton(QStringLiteral("Удалить"), this);
    removeButton->setObjectName("removeButton");
    actions->addWidget(addButton);
    actions->addWidget(removeButton);
    m_networkButton = new QPushButton(QStringLiteral("Загрузить по ссылке"), this);
    m_networkButton->setObjectName("networkButton");
    actions->addWidget(m_networkButton);
    auto *exportButton = new QPushButton(QStringLiteral("Экспорт"), this);
    exportButton->setObjectName("exportButton"); actions->addWidget(exportButton);
    connect(exportButton, &QPushButton::clicked, this, &MainWindow::exportQuotes);
    auto *udpButton = new QPushButton(QStringLiteral("Обмен UDP"), this);
    udpButton->setObjectName("udpButton"); actions->addWidget(udpButton);
    connect(udpButton, &QPushButton::clicked, this, &MainWindow::exchangeQuotes);
    connect(m_networkButton, &QPushButton::clicked, this, &MainWindow::chooseQuotesUrl);
    actions->addStretch();
    m_layout->addLayout(actions);
    connect(addButton, &QPushButton::clicked, this, &MainWindow::addQuote);
    connect(removeButton, &QPushButton::clicked, this, &MainWindow::removeQuote);

    m_view = new QListView(this);
    m_view->setObjectName("quoteView");
    m_view->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_view->setModel(m_model);
    m_view->installEventFilter(this);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->setEditTriggers(QAbstractItemView::DoubleClicked);
    m_view->setWordWrap(true);
    m_view->setItemDelegate(new QuoteDelegate(m_view));
    m_view->setToolTip(QStringLiteral("Двойной клик по цитате — редактировать. Enter — сохранить, Escape — отменить."));
    m_layout->addWidget(m_view, 2);

    auto *buttons = new QHBoxLayout;
    m_visibilityButton = new QPushButton(this);
    m_visibilityButton->setObjectName("visibilityButton");
    m_autoButton = new QPushButton(QStringLiteral("Автосмена: выкл."), this);
    m_autoButton->setObjectName("autoButton");
    m_loadButton = new QPushButton(QStringLiteral("Загрузить цитаты"), this);
    m_loadButton->setObjectName("loadButton");
    m_loadButton->setToolTip(QStringLiteral("Загрузка цитат из TXT, JSON или XML."));
    m_loadButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_visibilityButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_autoButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    buttons->addStretch();
    buttons->addWidget(m_loadButton);
    buttons->addWidget(m_visibilityButton);
    buttons->addWidget(m_autoButton);
    m_layout->addLayout(buttons);

    m_timer = new QTimer(this);
    m_timer->setObjectName("quoteTimer");
    m_timer->setInterval(QUOTE_INTERVAL_MS);

    // The window is the context, so its destruction disconnects the lambdas.
    connect(m_visibilityButton, &QPushButton::clicked, this, [this] { toggleQuote(); });
    connect(m_autoButton, &QPushButton::clicked, this, [this] { toggleAutoChange(); });
    connect(m_loadButton, &QPushButton::clicked, this, &MainWindow::chooseQuotesFile);
    auto *autoShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Space), this);
    autoShortcut->setObjectName("autoShortcut");
    autoShortcut->setContext(Qt::ApplicationShortcut);
    autoShortcut->setAutoRepeat(false);
    connect(autoShortcut, &QShortcut::activated, this, &MainWindow::toggleAutoChange);
    connect(m_timer, &QTimer::timeout, this, [this] {
        if (!m_quoteLabel || m_model->rowCount() == 0) return;
        m_index = (m_index + 1) % m_model->rowCount();
        updateQuote();
        qDebug() << "[TIMER] Quote changed, index:" << m_index;
    });
    // Both the current quote and its list read the same data source.
    connect(m_model, &QStringListModel::dataChanged, this, [this] { updateQuote(); });

    m_loadThread = new QThread(this);
    m_loadThread->setObjectName("quoteLoadThread");
    m_loader = new QuoteLoader;
    m_loader->moveToThread(m_loadThread);
    connect(m_loadThread, &QThread::finished, m_loader, &QObject::deleteLater);
    connect(this, &MainWindow::loadQuotesRequested, m_loader, &QuoteLoader::load, Qt::QueuedConnection);
    connect(this, &MainWindow::parseDownloadedQuotes, m_loader, &QuoteLoader::loadData, Qt::QueuedConnection);
    connect(m_loader, &QuoteLoader::loaded, this, [this](const QStringList &quotes) {
        if (m_closing) return;
        setImportBusy(false);
        if (quotes.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("Загрузка цитат"),
                QStringLiteral("В файле нет непустых строк."));
            return;
        }
        appendQuotes(quotes);
    }, Qt::QueuedConnection);
    connect(m_loader, &QuoteLoader::errorOccurred, this, [this](const QString &message) {
        if (m_closing) return;
        setImportBusy(false);
        QMessageBox::warning(this, QStringLiteral("Загрузка цитат"), message);
    }, Qt::QueuedConnection);
    m_loadThread->start();
    m_downloader = new QuoteDownloader(this);
    connect(m_downloader, &QuoteDownloader::downloaded, this, [this](const QByteArray &data, const QString &format) {
        if (!m_closing) emit parseDownloadedQuotes(data, format);
    });
    connect(m_downloader, &QuoteDownloader::errorOccurred, this, [this](const QString &message) {
        if (m_closing) return;
        setImportBusy(false);
        QMessageBox::warning(this, QStringLiteral("Загрузка по ссылке"), message);
    });

    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
        QCoreApplication::organizationName(), QCoreApplication::applicationName());
    m_lastDirectory = settings.value("import/directory").toString();
    m_lastUrl = settings.value("import/url",
        "https://raw.githubusercontent.com/SETAVR/JasonStathamQuotes/main/docs/examples/quotes.json").toString();
    restoreGeometry(settings.value("window/geometry").toByteArray());

    showQuote();
}

// Delete обрабатывается только для списка; внутри редактора строка редактируется обычно.
bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_view && event->type() == QEvent::KeyPress) {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Delete && key->modifiers() == Qt::NoModifier) {
            removeQuote(); return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

// Сохраняем снимок модели отдельно от рабочей SQLite-базы.
void MainWindow::exportQuotes()
{
    QString selectedFilter;
    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Экспорт цитат"), m_lastDirectory,
        QStringLiteral("JSON (*.json);;XML (*.xml)"), &selectedFilter);
    if (path.isEmpty()) return;
    const QString format = selectedFilter.startsWith("XML") ? "xml" : "json";
    if (!path.endsWith("." + format, Qt::CaseInsensitive)) path += "." + format;
    QString error;
    if (!QuoteFormats::save(path, format, m_model->stringList(), &error)) {
        QMessageBox::warning(this, QStringLiteral("Экспорт"), error); return;
    }
    m_lastDirectory = QFileInfo(path).absolutePath();
}

// UDP переносит одну выбранную цитату, не заменяя библиотеку получателя.
void MainWindow::exchangeQuotes()
{
    const auto current = m_view->currentIndex();
    const auto quote = current.isValid() ? current.data().toString()
        : m_model->index(m_index, 0).data().toString();
    UdpDialog dialog(quote, this);
    connect(&dialog, &UdpDialog::quoteAccepted, this, [this](const QString &text) { appendQuotes({text}); });
    dialog.exec();
}

MainWindow::~MainWindow()
{
    shutdownLoader();
}

// Отмена сети и ожидание завершения worker перед уничтожением окна.
void MainWindow::shutdownLoader()
{
    if (m_closing) return;
    m_closing = true;
    m_downloader->cancel();
    m_loadThread->requestInterruption();
    m_loadThread->quit();
    m_loadThread->wait();
}

// Сохранение завершённой правки; при ошибке БД окно остаётся открытым.
void MainWindow::closeEvent(QCloseEvent *event)
{
    // Потеря фокуса завершает редактирование строки перед сохранением модели.
    m_view->setFocus();
    QString error;
    if (m_storageUsable && !QuoteStore::save(m_model->stringList(), &error)) {
        QMessageBox::warning(this, QStringLiteral("Сохранение цитат"),
            QStringLiteral("Не удалось сохранить цитаты: %1").arg(error));
        event->ignore();
        return;
    }
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
        QCoreApplication::organizationName(), QCoreApplication::applicationName());
    settings.setValue("window/geometry", saveGeometry());
    settings.setValue("import/directory", m_lastDirectory);
    settings.setValue("import/url", m_lastUrl);
    settings.sync();
    shutdownLoader();
    event->accept();
}

// Выбор файла и передача пути рабочему потоку.
void MainWindow::chooseQuotesFile()
{
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Загрузить цитаты"),
        m_lastDirectory, QStringLiteral("Цитаты (*.txt *.json *.xml);;Все файлы (*)"));
    if (path.isEmpty() || m_closing) return;
    m_lastDirectory = QFileInfo(path).absolutePath();
    setImportBusy(true);
    emit loadQuotesRequested(path);
}

void MainWindow::setImportBusy(bool busy)
{
    m_loadButton->setEnabled(!busy);
    m_networkButton->setEnabled(!busy);
    m_loadButton->setText(busy ? QStringLiteral("Загрузка…") : QStringLiteral("Загрузить цитаты"));
}

void MainWindow::chooseQuotesUrl()
{
    bool ok;
    const QString url = QInputDialog::getText(this, QStringLiteral("Загрузить по ссылке"),
        QStringLiteral("Ссылка HTTP/HTTPS на JSON или XML:"), QLineEdit::Normal, m_lastUrl, &ok).trimmed();
    if (!ok || m_closing) return;
    m_lastUrl = url;
    setImportBusy(true);
    m_downloader->fetch(QUrl(url));
}

// Создание дочерней метки; при повторном показе запускается анимация.
void MainWindow::showQuote(bool animated)
{
    if (m_quoteLabel) return;
    // The label belongs to the window and will also be deleted with it.
    m_quoteLabel = new QuoteLabel(m_model->index(m_index, 0).data().toString(), this);
    updateQuote();
    m_layout->insertWidget(0, m_quoteLabel.data(), 1);
    m_visibilityButton->setText(QStringLiteral("Скрыть цитату"));
    if (animated) {
        auto *opacity = new QGraphicsOpacityEffect(m_quoteLabel.data());
        m_quoteLabel->setGraphicsEffect(opacity);
        opacity->setOpacity(0.0);
        auto *fade = new QPropertyAnimation(opacity, "opacity", m_quoteLabel.data());
        fade->setDuration(FADE_DURATION_MS);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->setEasingCurve(QEasingCurve::OutQuad);
        fade->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

// Чтение текущей строки из единой модели, включая пустую библиотеку.
void MainWindow::updateQuote()
{
    if (m_quoteLabel)
        m_quoteLabel->setText(m_model->rowCount() ? m_model->index(m_index, 0).data().toString()
            : QStringLiteral("Список цитат пуст."));
}

// Скрытие удаляет метку отложенно и останавливает автосмену.
void MainWindow::toggleQuote()
{
    if (!m_quoteLabel) {
        showQuote(true);
        return;
    }

    stopAutoChange();
    m_layout->removeWidget(m_quoteLabel.data());
    m_quoteLabel->hide();
    m_quoteLabel->deleteLater();
    // Treat the label as hidden immediately, before DeferredDelete is processed.
    m_quoteLabel.clear();
    m_visibilityButton->setText(QStringLiteral("Показать цитату"));
}

// Переключение таймера без запуска на пустой библиотеке.
void MainWindow::toggleAutoChange()
{
    if (m_model->rowCount() == 0) return;
    if (m_timer->isActive()) {
        stopAutoChange();
    } else {
        showQuote();
        m_timer->start();
        m_autoButton->setText(QStringLiteral("Автосмена: вкл."));
        qDebug() << "[TIMER] Started, interval:" << m_timer->interval();
    }
}

void MainWindow::stopAutoChange()
{
    m_timer->stop();
    m_autoButton->setText(QStringLiteral("Автосмена: выкл."));
    qDebug() << "[TIMER] Stopped";
}

// Добавление строк без замены уже существующей библиотеки.
void MainWindow::appendQuotes(const QStringList &quotes)
{
    const int first = m_model->rowCount();
    m_model->insertRows(first, static_cast<int>(quotes.size()));
    for (int i = 0; i < quotes.size(); ++i)
        m_model->setData(m_model->index(first + i, 0), quotes.at(i), Qt::EditRole);
    updateQuote();
}

void MainWindow::addQuote()
{
    bool ok;
    const QString text = QInputDialog::getText(this, QStringLiteral("Добавить цитату"),
        QStringLiteral("Текст цитаты:"), QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok) return;
    if (text.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Цитата"), QStringLiteral("Введите текст цитаты."));
        return;
    }
    appendQuotes({text});
    m_view->setCurrentIndex(m_model->index(m_model->rowCount() - 1, 0));
}

// Удаление выбранной строки с подтверждением и коррекцией индекса.
void MainWindow::removeQuote()
{
    const auto index = m_view->currentIndex();
    if (!index.isValid() || !m_view->selectionModel()->hasSelection()) {
        QMessageBox::information(this, QStringLiteral("Удаление"), QStringLiteral("Выберите цитату в списке."));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("Удаление"), QStringLiteral("Удалить выбранную цитату?"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    const int row = index.row();
    m_model->removeRow(row);
    if (row < m_index) --m_index;
    if (m_index >= m_model->rowCount()) m_index = 0;
    if (!m_model->rowCount()) stopAutoChange();
    updateQuote();
}
