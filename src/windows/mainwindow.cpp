#include "mainwindow.h"
#include "quote_delegate.h"
#include "quote_loader.h"
#include "quote_store.h"
#include "quote_downloader.h"
#include "quote_formats.h"
#include "udp_dialog.h"
#include "quote_filter_model.h"
#include "app_log.h"
#include <QAction>
#include <QMenuBar>
#include <QMenu>
#include <QToolBar>
#include <QStatusBar>
#include <QComboBox>
#include <QIcon>
#include <QTime>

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
#include <QFile>
#include <QTranslator>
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
constexpr int AUTOSAVE_INTERVAL_MS = 30000;
constexpr int REMINDER_INTERVAL_MS = 60000;
constexpr int STATUS_MESSAGE_MS = 5000;
}

// Загружаем библиотеку и связываем модель с элементами главного окна.
MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    // Единственный переводчик на приложение, в том числе при повторном открытии окна.
    if (!qApp->findChild<QTranslator *>("libraryTranslator")) {
        Q_INIT_RESOURCE(resources);
        auto *translator = new QTranslator(qApp);
        translator->setObjectName("libraryTranslator");
        if (translator->load(":/translations/quotes_ru.qm"))
            QCoreApplication::installTranslator(translator);
    }
    QFile style(":/styles/library.qss");
    if (style.open(QIODevice::ReadOnly)) setStyleSheet(QString::fromUtf8(style.readAll()));
    setWindowIcon(QIcon(":/icons/book.png"));
    AppLog::write(QStringLiteral("Запуск приложения"));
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
    // При сбое чтения оставляем исходные цитаты и блокируем перезапись повреждённого файла.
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

    auto *actions = new QToolBar(this);
    actions->setObjectName("mainToolBar");
    actions->setMovable(false);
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
    auto *udpButton = new QPushButton(QStringLiteral("Обмен UDP/TCP"), this);
    udpButton->setObjectName("udpButton"); actions->addWidget(udpButton);
    connect(udpButton, &QPushButton::clicked, this, &MainWindow::exchangeQuotes);
    connect(m_networkButton, &QPushButton::clicked, this, &MainWindow::chooseQuotesUrl);
    m_layout->addWidget(actions);
    connect(addButton, &QPushButton::clicked, this, &MainWindow::addQuote);
    connect(removeButton, &QPushButton::clicked, this, &MainWindow::removeQuote);

    m_view = new QListView(this);
    m_view->setObjectName("quoteView");
    m_view->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_proxy = new QuoteFilterModel(this);
    m_proxy->setObjectName("quoteProxy");
    // Прокси меняет видимый порядок строк. В базе остаётся порядок исходной модели.
    m_proxy->setSourceModel(m_model);
    m_view->setModel(m_proxy);
    m_view->installEventFilter(this);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->setEditTriggers(QAbstractItemView::DoubleClicked);
    m_view->setWordWrap(true);
    m_view->setItemDelegate(new QuoteDelegate(m_view));
    m_view->setToolTip(QStringLiteral("Двойной клик по цитате — редактировать. Enter — сохранить, Escape — отменить."));
    auto *filters = new QHBoxLayout;
    m_search = new QLineEdit(this);
    m_search->setObjectName("quoteSearch");
    m_search->setPlaceholderText(QStringLiteral("Поиск цитаты (Ctrl+F)"));
    m_search->setClearButtonEnabled(true);
    m_category = new QComboBox(this); m_category->setObjectName("quoteCategory");
    m_category->addItems({QStringLiteral("Все цитаты"), QStringLiteral("Короткие (до 60)"), QStringLiteral("Длинные (более 60)")});
    m_sort = new QComboBox(this); m_sort->setObjectName("quoteSort");
    m_sort->addItems({QStringLiteral("Исходный порядок"), QStringLiteral("По алфавиту А-Я"), QStringLiteral("По алфавиту Я-А")});
    filters->addWidget(m_search, 1); filters->addWidget(m_category); filters->addWidget(m_sort);
    m_layout->addLayout(filters);
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString &text) {
        m_proxy->setQuery(text); updateStatus();
    });
    connect(m_category, &QComboBox::currentIndexChanged, this, [this](int index) {
        m_proxy->setCategory(static_cast<QuoteFilterModel::Category>(index)); updateStatus();
    });
    connect(m_sort, &QComboBox::currentIndexChanged, this, [this](int index) {
        // Столбец -1 отключает сортировку и возвращает исходную последовательность.
        m_proxy->sort(index == 0 ? -1 : 0, index == 2 ? Qt::DescendingOrder : Qt::AscendingOrder);
        AppLog::write(QStringLiteral("Изменён порядок отображения"));
    });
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

    m_status = new QStatusBar(this); m_status->setObjectName("statusBar");
    m_status->setSizeGripEnabled(false); m_layout->addWidget(m_status);
    connect(m_status, &QStatusBar::messageChanged, this, [this](const QString &message) {
        if (message.isEmpty()) updateStatus();
    });
    setupCommands();
    m_saveTimer = new QTimer(this); m_saveTimer->setObjectName("autosaveTimer");
    m_saveTimer->setInterval(AUTOSAVE_INTERVAL_MS);
    connect(m_saveTimer, &QTimer::timeout, this, [this] {
        // Пока открыт редактор, правка ещё не попала в модель.
        if (m_dirty && !m_view->findChild<QLineEdit *>()) saveLibrary();
    });
    m_saveTimer->start();
    m_timer = new QTimer(this);
    m_timer->setObjectName("quoteTimer");
    m_timer->setInterval(QUOTE_INTERVAL_MS);

    // Окно служит контекстом соединений. При его уничтожении Qt отключит обработчики.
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
        // После последней цитаты возвращаемся к первой. Пустой список исключён выше.
        m_index = (m_index + 1) % m_model->rowCount();
        updateQuote();
        qDebug() << "[TIMER] Quote changed, index:" << m_index;
    });
    // После правки в списке обновляем верхнюю метку из той же модели.
    connect(m_model, &QStringListModel::dataChanged, this, [this] {
        m_dirty = true; updateQuote(); updateStatus();
        AppLog::write(QStringLiteral("Изменены данные цитат"));
    });
    for (auto signal : {&QStringListModel::rowsInserted, &QStringListModel::rowsRemoved}) {
        connect(m_model, signal, this, [this] { m_dirty = true; updateStatus(); });
    }

    m_loadThread = new QThread(this);
    m_loadThread->setObjectName("quoteLoadThread");
    // У загрузчика нет родителя, иначе Qt не позволит перенести его в другой поток.
    m_loader = new QuoteLoader;
    m_loader->moveToThread(m_loadThread);
    connect(m_loadThread, &QThread::finished, m_loader, &QObject::deleteLater);
    // Слот загрузчика выполнится в очереди рабочего потока.
    connect(this, &MainWindow::loadQuotesRequested, m_loader, &QuoteLoader::load, Qt::QueuedConnection);
    connect(this, &MainWindow::parseDownloadedQuotes, m_loader, &QuoteLoader::loadData, Qt::QueuedConnection);
    // Готовый список передаём в поток интерфейса, где находится модель.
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
        AppLog::write(QStringLiteral("Ошибка загрузки: %1").arg(message));
        QMessageBox::warning(this, QStringLiteral("Загрузка цитат"), message);
    }, Qt::QueuedConnection);
    m_loadThread->start();
    m_downloader = new QuoteDownloader(this);
    connect(m_downloader, &QuoteDownloader::downloaded, this, [this](const QByteArray &bytes, const QString &format) {
        if (!m_closing) emit parseDownloadedQuotes(bytes, format);
    });
    connect(m_downloader, &QuoteDownloader::errorOccurred, this, [this](const QString &message) {
        if (m_closing) return;
        setImportBusy(false);
        AppLog::write(QStringLiteral("Ошибка загрузки: %1").arg(message));
        QMessageBox::warning(this, QStringLiteral("Загрузка по ссылке"), message);
    });

    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
        QCoreApplication::organizationName(), QCoreApplication::applicationName());
    m_lastDirectory = settings.value("import/directory").toString();
    m_lastUrl = settings.value("import/url",
        "https://raw.githubusercontent.com/SETAVR/JasonStathamQuotes/main/docs/examples/quotes.json").toString();
    restoreGeometry(settings.value("window/geometry").toByteArray());

    showQuote();
    updateStatus();
}

// В списке Delete удаляет цитату, а в редакторе удаляет символ.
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
    AppLog::write(QStringLiteral("Экспорт библиотеки в %1").arg(format));
    m_status->showMessage(QStringLiteral("Экспорт завершён"), STATUS_MESSAGE_MS);
}

// При отсутствии выделения используем цитату на верхней панели.
QString MainWindow::currentQuote() const
{
    const auto current = m_view->currentIndex();
    return current.isValid() ? current.data().toString()
        : m_model->index(m_index, 0).data().toString();
}

// Одноразовое напоминание хранит текст выбранной цитаты независимо от сортировки.
void MainWindow::setupReminder(QAction *action)
{
    action->setObjectName("reminderAction");
    m_reminderTimer = new QTimer(this);
    m_reminderTimer->setObjectName("reminderTimer");
    m_reminderTimer->setSingleShot(true);
    m_reminderTimer->setInterval(REMINDER_INTERVAL_MS);
    connect(action, &QAction::triggered, this, [this, action] {
        if (m_reminderTimer->isActive()) {
            m_reminderTimer->stop();
            m_reminderText.clear();
            action->setText(tr("Remind me in one minute"));
            m_status->showMessage(tr("Reminder cancelled."), STATUS_MESSAGE_MS);
            return;
        }
        // Запоминаем сам текст, поскольку до срабатывания таймера строку могут удалить.
        m_reminderText = currentQuote();
        if (m_reminderText.trimmed().isEmpty()) {
            m_status->showMessage(tr("Choose a quote first."), STATUS_MESSAGE_MS);
            return;
        }
        action->setText(tr("Cancel reminder"));
        m_reminderTimer->start();
        m_status->showMessage(tr("Reminder set for one minute."), STATUS_MESSAGE_MS);
    });
    connect(m_reminderTimer, &QTimer::timeout, this, [this, action] {
        action->setText(tr("Remind me in one minute"));
        auto *notice = new QMessageBox(this);
        notice->setObjectName("quoteReminder");
        notice->setAttribute(Qt::WA_DeleteOnClose);
        notice->setWindowTitle(tr("Quote reminder"));
        notice->setIconPixmap(QPixmap(":/images/quote.xpm"));
        notice->setTextFormat(Qt::PlainText);
        notice->setText(m_reminderText);
        notice->setStandardButtons(QMessageBox::Ok);
        notice->open();
        m_reminderText.clear();
        AppLog::write(tr("Quote reminder"));
    });
}

// Принятую по сети цитату добавляем только после подтверждения пользователя.
void MainWindow::exchangeQuotes()
{
    UdpDialog dialog(currentQuote(), this);
    connect(&dialog, &UdpDialog::quoteAccepted, this, [this](const QString &text) { appendQuotes({text}); });
    AppLog::write(QStringLiteral("Открыт обмен UDP"));
    dialog.exec();
}

// Останавливаем загрузку и при уничтожении окна без события закрытия.
MainWindow::~MainWindow()
{
    shutdownLoader();
}

// Прерываем сетевой запрос и ждём завершения рабочего потока перед удалением окна.
void MainWindow::shutdownLoader()
{
    if (m_closing) return;
    m_closing = true;
    m_downloader->cancel();
    // Загрузчик проверяет запрос прерывания между строками. quit() завершит цикл событий.
    m_loadThread->requestInterruption();
    m_loadThread->quit();
    m_loadThread->wait();
}

// Завершаем правку перед закрытием. Если запись не удалась, оставляем окно открытым.
void MainWindow::closeEvent(QCloseEvent *event)
{
    // Потеря фокуса завершает редактирование строки перед сохранением модели.
    m_view->setFocus();
    if (m_storageUsable && !saveLibrary()) {
        QMessageBox::warning(this, QStringLiteral("Сохранение цитат"),
            QStringLiteral("Не удалось сохранить библиотеку. Окно оставлено открытым; подробности в строке состояния и журнале."));
        event->ignore(); return;
    }
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
        QCoreApplication::organizationName(), QCoreApplication::applicationName());
    settings.setValue("window/geometry", saveGeometry());
    settings.setValue("import/directory", m_lastDirectory);
    settings.setValue("import/url", m_lastUrl);
    settings.sync();
    m_saveTimer->stop();
    m_reminderTimer->stop();
    shutdownLoader();
    AppLog::write(QStringLiteral("Закрытие приложения"));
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

// Повторные запросы через меню и кнопки блокируются на время загрузки.
void MainWindow::setImportBusy(bool busy)
{
    m_importAction->setEnabled(!busy);
    m_urlAction->setEnabled(!busy);
    m_loadButton->setEnabled(!busy);
    m_networkButton->setEnabled(!busy);
    m_loadButton->setText(busy ? QStringLiteral("Загрузка…") : QStringLiteral("Загрузить цитаты"));
}

// Сетевой компонент получает ответ, а рабочий поток разбирает его содержимое.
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

// При первом показе создаём метку сразу, при повторном плавно увеличиваем её непрозрачность.
void MainWindow::showQuote(bool animated)
{
    if (m_quoteLabel) return;
    // Родителем метки служит окно. При закрытии оно освободит и видимую метку.
    m_quoteLabel = new QuoteLabel(m_model->index(m_index, 0).data().toString(), this);
    updateQuote();
    m_layout->insertWidget(1, m_quoteLabel.data(), 1);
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
        // Qt удалит завершившуюся анимацию. При раннем скрытии её освободит сама метка.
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
    // Обнуляем указатель сразу, чтобы повторный клик не обратился к старой метке.
    m_quoteLabel.clear();
    AppLog::write(QStringLiteral("Цитата скрыта"));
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
        AppLog::write(QStringLiteral("Автосмена включена"));
        m_autoButton->setText(QStringLiteral("Автосмена: вкл."));
        qDebug() << "[TIMER] Started, interval:" << m_timer->interval();
    }
}

// Останавливаем таймер и синхронизируем подпись кнопки.
void MainWindow::stopAutoChange()
{
    m_timer->stop();
    AppLog::write(QStringLiteral("Автосмена остановлена"));
    m_autoButton->setText(QStringLiteral("Автосмена: выкл."));
    qDebug() << "[TIMER] Stopped";
}

// Добавление строк без замены уже существующей библиотеки.
void MainWindow::appendQuotes(const QStringList &quotes)
{
    if (quotes.isEmpty()) return;
    // Одно обновление модели вместо пересортировки и записи в журнал на каждую строку.
    auto all = m_model->stringList();
    all.append(quotes);
    m_model->setStringList(all);
    m_dirty = true;
    updateStatus();
    updateQuote();
    AppLog::write(QStringLiteral("Добавлено цитат: %1").arg(quotes.size()));
}

// После добавления непустой цитаты сбрасываем фильтры и выделяем новую строку.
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
    m_search->clear(); m_category->setCurrentIndex(0);
    // После сортировки новая цитата может оказаться в середине списка.
    m_view->setCurrentIndex(m_proxy->mapFromSource(m_model->index(m_model->rowCount() - 1, 0)));
}

// Удаление выбранной строки с подтверждением и коррекцией индекса.
void MainWindow::removeQuote()
{
    const auto index = m_view->currentIndex();
    if (!index.isValid() || !m_view->selectionModel()->hasSelection()) {
        QMessageBox::information(this, QStringLiteral("Удаление"), QStringLiteral("Выберите цитату в списке."));
        return;
    }
    // Номер видимой строки после сортировки может отличаться от номера в модели.
    const QPersistentModelIndex source = m_proxy->mapToSource(index);
    if (QMessageBox::question(this, QStringLiteral("Удаление"), QStringLiteral("Удалить выбранную цитату?"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    if (!source.isValid()) return; // Импорт мог обновить список во время подтверждения.
    const int row = source.row();
    if (!m_model->removeRow(row)) return;
    AppLog::write(QStringLiteral("Удалена цитата"));
    // При удалении более ранней строки текущая цитата сдвигается на одну позицию.
    if (row < m_index) --m_index;
    if (m_index >= m_model->rowCount()) m_index = 0;
    if (!m_model->rowCount()) stopAutoChange();
    updateQuote();
}

// Назначаем командам меню те же обработчики, что и кнопкам панели.
void MainWindow::setupCommands()
{
    auto *menu = new QMenuBar(this); menu->setObjectName("mainMenu");
    m_layout->insertWidget(0, menu);
    auto *file = menu->addMenu(tr("File"));
    auto *edit = menu->addMenu(tr("Edit"));
    auto *view = menu->addMenu(tr("View"));
    auto *help = menu->addMenu(tr("Help"));
    auto command = [this](QMenu *parent, const QString &text, const QString &name,
                           const QKeySequence &key, auto slot) {
        auto *action = parent->addAction(text); action->setObjectName(name);
        if (!key.isEmpty()) action->setShortcut(key);
        connect(action, &QAction::triggered, this, slot); return action;
    };
    command(file, QStringLiteral("Добавить цитату"), "addAction", QKeySequence::New, [this] { addQuote(); });
    command(file, QStringLiteral("Сохранить"), "saveAction", QKeySequence::Save, [this] {
        m_view->setFocus(); saveLibrary(true);
    });
    m_importAction = command(file, QStringLiteral("Импорт из файла"), "importAction", QKeySequence::Open,
        [this] { chooseQuotesFile(); });
    m_urlAction = command(file, QStringLiteral("Загрузить по ссылке"), "urlAction", {}, [this] { chooseQuotesUrl(); });
    command(file, QStringLiteral("Экспорт JSON/XML"), "exportAction", {}, [this] { exportQuotes(); });
    command(file, QStringLiteral("Обмен UDP/TCP"), "udpAction", {}, [this] { exchangeQuotes(); });
    file->addSeparator();
    command(file, QStringLiteral("Выход"), "exitAction", QKeySequence::Quit, [this] { close(); });
    command(edit, QStringLiteral("Редактировать цитату"), "editAction", {}, [this] {
        if (m_view->currentIndex().isValid()) m_view->edit(m_view->currentIndex());
    });
    command(edit, QStringLiteral("Удалить цитату"), "removeAction", {}, [this] { removeQuote(); });
    command(edit, QStringLiteral("Найти цитату"), "findAction", QKeySequence::Find, [this] {
        m_search->setFocus(); m_search->selectAll();
    });
    command(view, QStringLiteral("Показать/скрыть цитату"), "visibilityAction", {}, [this] { toggleQuote(); });
    command(view, QStringLiteral("Автосмена (Ctrl+Пробел)"), "autoAction", {}, [this] { toggleAutoChange(); });
    setupReminder(view->addAction(tr("Remind me in one minute")));
    command(view, QStringLiteral("Сбросить поиск и сортировку"), "resetViewAction", {}, [this] {
        m_search->clear(); m_category->setCurrentIndex(0); m_sort->setCurrentIndex(0);
    });
    command(help, QStringLiteral("О программе"), "aboutAction", {}, [this] {
        QMessageBox::information(this, QStringLiteral("О программе"),
            QStringLiteral("Библиотека цитат Джейсона Стейтема 1.3\n"
                "Ctrl+N - добавить, Ctrl+S - сохранить, Ctrl+F - поиск.\n"
                "Автосохранение изменений каждые 30 секунд.\nЖурнал: %1").arg(AppLog::filePath()));
    });
}

// Сохраняется вся исходная модель, даже если на экране включён фильтр.
bool MainWindow::saveLibrary(bool notify)
{
    QString error;
    if (!m_storageUsable) error = QStringLiteral("Исходное сохранение повреждено; перезапись заблокирована.");
    else if (!m_dirty || QuoteStore::save(m_model->stringList(), &error)) {
        // При ошибке записи флаг останется установленным для следующей попытки.
        m_dirty = false; updateStatus();
        m_status->showMessage(QStringLiteral("Сохранено в %1").arg(QTime::currentTime().toString("HH:mm:ss")), STATUS_MESSAGE_MS);
        AppLog::write(QStringLiteral("Библиотека сохранена")); return true;
    }
    m_status->showMessage(QStringLiteral("Ошибка сохранения: %1").arg(error));
    AppLog::write(QStringLiteral("Ошибка сохранения: %1").arg(error));
    if (notify) QMessageBox::warning(this, QStringLiteral("Сохранение"), error);
    return false;
}

// Показываем общий размер библиотеки и число строк после фильтра.
void MainWindow::updateStatus()
{
    if (m_status) m_status->showMessage(QStringLiteral("Цитат: %1 | Показано: %2 | %3")
        .arg(m_model->rowCount()).arg(m_proxy->rowCount())
        .arg(m_dirty ? QStringLiteral("Есть изменения") : QStringLiteral("Сохранено")));
}
