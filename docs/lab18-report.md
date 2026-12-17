# Лабораторная работа № 18

Сквозной проект «Библиотека цитат Джейсона Стейтема»

Выполнил: Кудаев Максим Сергеевич  
Группа: ПИЖ-б-о-24-1  
Дисциплина: Основы кроссплатформенного программирования

## 1. Цель работы

Завершить кроссплатформенное приложение Qt/C++, интегрировать изученные технологии, проверить сборку и работу на Windows и Linux, подготовить дистрибутивы, документацию, презентацию и релиз.

## 2. Постановка задачи

Тема — библиотека шуточных цитат Джейсона Стейтема. Нужны просмотр, добавление, изменение и удаление цитат, хранение между запусками, импорт/экспорт, сеть, настройки и демонстрация на двух ОС. Сущность «цитата» представлена строкой; её позиция определяет порядок в модели и SQLite. Исходная библиотека содержит девять заданных фраз.

## 3. Теоретическое обоснование

Qt предоставляет одинаковые API GUI, сети, файлов и потоков на Windows и Linux. Model-View отделяет QStringListModel от QListView и редактора QuoteDelegate. QObject управляет временем жизни дочерних объектов; QPointer безопасно отслеживает удаляемую метку. QPainter рисует рамку; QPropertyAnimation меняет прозрачность.

QNetworkAccessManager выполняет HTTP асинхронно. QuoteLoader читает и разбирает файлы в QThread, результат передаётся queued-сигналом; модель изменяется в GUI-потоке. UDP применяется для обмена одной короткой цитатой между экземплярами. Подтверждение ACK и UUID работают на прикладном уровне, поскольку UDP сам не гарантирует доставку.

SQLite хранит библиотеку без сервера. Параметризованные запросы и транзакция защищают запись; JSON/XML служат обменными форматами. QSaveFile обеспечивает атомарный экспорт. CMake собирает одни исходники на двух ОС и запускает deploy.

## 4. Ход выполнения

### 4.1. Структура проекта

```text
JasonStathamQuotes/
  CMakeLists.txt, CMakePresets.json
  Prepare-VisualStudio.cmd
  main.cpp, mainwindow.h/.cpp
  quotelabel.h, quote_delegate.h/.cpp
  quote_loader.h/.cpp, quote_store.h/.cpp
  quote_formats.h/.cpp, quote_downloader.h/.cpp
  udp_dialog.h/.cpp
  network/    protocol.h/.cpp, udpchat.h/.cpp
  tests/      quotes_tests.cpp, capture_app.cpp
  tools/      prepare-vs.ps1
  docs/       руководства, скриншоты, результаты, отчёт
  packaging/  run.sh, лицензии
  dist/       windows/, linux/
```

Диаграмма компонентов:

![Диаграмма архитектуры](architecture.png)

### 4.2. Реализованные операции и технологии

| Операция | Реализация |
| --- | --- |
| Создание | Кнопка «Добавить», проверка непустого текста |
| Чтение | QListView и верхняя цитата из общей модели |
| Изменение | Двойной щелчок, QLineEdit через делегат, Enter/Escape |
| Удаление | Кнопка или Delete через eventFilter, подтверждение |
| Хранение | SQLite quotes(position INTEGER PRIMARY KEY, text TEXT NOT NULL), версия схемы 1 |
| Экспорт/импорт | JSON/XML, импорт TXT, атомарный экспорт |
| HTTP | Загрузка JSON/XML по прямой HTTP/HTTPS-ссылке |
| UDP | Выбранная цитата, поиск соседей, ACK, согласие на добавление |
| Настройки | Геометрия окна, последний каталог и URL через QSettings |

При закрытии весь список сохраняется одной транзакцией. Повторы и пустая библиотека допустимы. Старый JSON переносится в SQLite при отсутствии базы; при повреждённом сохранении автоматическая перезапись блокируется.

### 4.3. Пример работы

Windows:

![Основное окно Windows](screenshots/windows.png)

Ubuntu, X11/Xvfb:

![Основное окно Linux](screenshots/linux.png)

Для Windows распаковать архив целиком и запустить bin/JasonStathamQuotes.exe. Для Linux выполнить chmod +x run.sh bin/JasonStathamQuotes и ./run.sh. Qt-библиотеки и плагины включены в дистрибутив. Системные зависимости Linux указаны в руководстве.

Из Visual Studio: выполнить Prepare-VisualStudio.cmd, открыть созданное решение out/vs/JasonStathamQuotes.sln или .slnx, выбрать Release x64 и стартовый проект JasonStathamQuotes. Ctrl+F5 запускает приложение; F5 — отладчик. Также поддержано открытие папки с CMake-пресетом. На момент проверки установленная IDE потребовала перезагрузку после обновления; сборка MSBuild проверяется отдельно от запуска оболочки IDE.

### 4.4. Проверки

Qt Test проверяет SQLite, откат при сбое, миграцию старого JSON, пустую библиотеку, TXT в QThread, HTTP, JSON/XML, экспорт с обратным импортом, UDP и таймаут ACK, согласие получателя, CRUD, настройки и полный GUI-сценарий с делегатом, клавиатурой, экспортом и анимацией. Набор запускается на Windows и Ubuntu; используются изолированные данные.

Результаты и логи приведены в docs/testing.md и docs/test-results/. Windows: 14 passed, 0 failed. Linux: CTest 1/1 passed (тот же набор). Проверка памяти выполняется отдельно через Valgrind; единственное исключение относится к конкретному стеку инициализации экрана Qt/XCB и описано в docs/testing.md. Проверка готового дистрибутива выполняется с исключёнными путями Qt SDK. Демонстрацию на очной защите проводит студент по сценарию из docs/testing.md.

Соответствие этапам оформлено по лабораторным 2–18 в docs/checkpoints.md. Таблица конкретных КТ-1.1–КТ-6.4 не предоставлена; по согласованию номера КТ не выдумывались. Итоговая защита относится к КТ-6.5 (25 декабря).

## 5. Возникшие проблемы и решения

- Конфликт личного UDP-порта с общим портом обнаружения: общий порт 45455 зарезервирован, для двух экземпляров используются 45454 и 45456.
- Потеря UDP-пакета или ACK: есть UUID, подавление повторов и таймаут; отсутствие подтверждения не выдаётся за гарантированную недоставку.
- Сохранение неполного файла: экспорт выполняется через QSaveFile, запись SQLite — транзакцией.
- Пробелы в пути CMake deploy: путь исполняемого файла заключён в кавычки.
- Запуск из Visual Studio без Qt DLL: windeployqt выполняется после сборки, путь отладчика настроен CMake.
- Недостающая история старых коммитов: сохранена достоверная история, новые изменения оформлены новыми коммитами без изменения дат задним числом.

## 6. Вывод

Существующий проект модернизирован с сохранением прежнего интерфейса и истории этапов. Интегрированы GUI, Model-View, QPainter, события, анимация, QThread, файлы, SQLite, HTTP, UDP, JSON/XML, QSettings, CMake и deploy. Подготовлены руководства, тесты, дистрибутивы, презентация и отчёт. Предыдущий релиз v1.0 сохранён, исправления выпускаются как v1.1.

Репозиторий: https://github.com/SETAVR/JasonStathamQuotes

## 7. Листинги классов

Ниже приведены объявления классов; реализации находятся в одноимённых .cpp в репозитории.

### mainwindow.h

```cpp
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
```

### quotelabel.h

```cpp
class QuoteLabel : public QLabel
{
public:
    QuoteLabel(const QString &text, QWidget *parent) : QLabel(text, parent)
    {
        setObjectName("quoteLabel");
        setAlignment(Qt::AlignCenter);
        setWordWrap(true);
        setContentsMargins(TEXT_MARGIN, TEXT_MARGIN, TEXT_MARGIN, TEXT_MARGIN);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setMinimumHeight(MINIMUM_HEIGHT);
        qDebug() << "[CREATE] QuoteLabel";
    }

    ~QuoteLabel() override
    {
        qDebug() << "[DESTROY] QuoteLabel";
    }

private:
    static constexpr int TEXT_MARGIN = 12;
    static constexpr int MINIMUM_HEIGHT = 120;
    static constexpr int FRAME_WIDTH = 2;
    static constexpr int FRAME_MARGIN = 3;
    static constexpr int FRAME_RADIUS = 12;

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QLabel::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor("#3498db"), FRAME_WIDTH));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(rect()).adjusted(FRAME_MARGIN, FRAME_MARGIN, -FRAME_MARGIN, -FRAME_MARGIN), FRAME_RADIUS, FRAME_RADIUS);
    }
};
```

### quote_delegate.h

```cpp
class QuoteDelegate : public QStyledItemDelegate
{
public:
    explicit QuoteDelegate(QObject *parent = nullptr);
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;
};
```

### quote_loader.h

```cpp
class QuoteLoader : public QObject
{
    Q_OBJECT
public:
    explicit QuoteLoader(QObject *parent = nullptr) : QObject(parent) {}
public slots:
    void load(const QString &path);
    void loadData(const QByteArray &data, const QString &format);
signals:
    void loaded(const QStringList &quotes);
    void errorOccurred(const QString &message);
};
```

### quote_store.h

```cpp
class QuoteStore
{
public:
    static QString filePath();
    static QString legacyFilePath();
    // Новая база получает JSON-сохранение или исходный список. Ошибка не меняет список.
    static bool load(QStringList &quotes, QString *error = nullptr);
    static bool save(const QStringList &quotes, QString *error = nullptr);
};
```

### quote_downloader.h

```cpp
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
```

### udp_dialog.h

```cpp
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
    QString m_quote;
    QLineEdit *m_name, *m_address;
    QSpinBox *m_port, *m_targetPort;
    QListWidget *m_peers;
    QPlainTextEdit *m_log;
    QPushButton *m_start, *m_stop, *m_find, *m_send;
    QLabel *m_status;
};
```

### network/udpchat.h

```cpp
class UdpChat : public QObject
{
    Q_OBJECT
public:
    explicit UdpChat(QObject *parent = nullptr);
    ~UdpChat() override;
    bool start(const QString &name, quint16 port, QString *error = nullptr);
    void stop();
    bool isRunning() const;
    quint16 chatPort() const { return m_port; }
    QString instanceId() const { return m_id; }
    void discover();
    QString sendMessage(const QHostAddress &address, quint16 port, const QString &text,
                        bool requestAck, QString *error = nullptr);
    static QStringList localAddresses();
signals:
    void peerFound(const QString &id, const QString &name, const QHostAddress &address, quint16 port);
    void peerLeft(const QString &id, const QString &name);
    void messageReceived(const QString &name, const QString &text, const QHostAddress &address,
                         quint16 port, const QString &messageId);
    void deliveryConfirmed(const QString &messageId);
    void deliveryTimedOut(const QString &messageId);
    void networkError(const QString &message);
    void logLine(const QString &line);
private:
    struct Peer { QString name; QHostAddress address; quint16 port; };
    struct Pending { QHostAddress address; quint16 port; qint64 started; };
    static QList<QHostAddress> broadcastTargets();
    void readSocket(QUdpSocket *socket);
    void handlePacket(const QJsonObject &packet, const QHostAddress &address, quint16 port);
    bool send(const QJsonObject &packet, const QHostAddress &address, quint16 port, QString *error = nullptr);
    void sendBye();
    QUdpSocket *m_chatSocket = nullptr;
    QUdpSocket *m_discoverySocket = nullptr;
    QTimer *m_ackTimer;
    QElapsedTimer m_clock;
    QString m_id, m_name;
    quint16 m_port = 0;
    QHash<QString, Peer> m_peers;
    QHash<QString, Pending> m_pending;
    QSet<QString> m_seen;
    QQueue<QString> m_seenOrder;
};
```

## 8. Контрольные вопросы

**Почему Model-View?** Модель хранит данные в одном месте, представление и делегат отвечают за отображение и редактирование.

**Как разделены потоки?** Файлы разбирает worker в QThread; результаты приходят queued-сигналом, GUI и модель меняются в основном потоке.

**Чем HTTP отличается от UDP?** HTTP используется для запроса файла по URL; UDP передаёт независимые датаграммы, поэтому подтверждение и защита от повторов реализованы приложением.

**Как защищено сохранение?** SQLite использует транзакцию и rollback, экспорт — QSaveFile. Повреждённое исходное сохранение не заменяется автоматически.

**Как подтверждена кроссплатформенность?** Отдельные сборки, тесты и запуск дистрибутивов Windows и Ubuntu; для Linux используется настоящий xcb под Xvfb. Очную демонстрацию выполняют на двух ОС.
