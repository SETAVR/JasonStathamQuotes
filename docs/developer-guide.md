# Руководство разработчика

## Сборка

Нужны CMake 3.21+, компилятор C++17 и Qt 6.8.3 с Widgets, Sql, Network, Test. На Windows используется MSVC x64 (команды из Developer Command Prompt); на Linux — GCC x64. `CMAKE_PREFIX_PATH` указывает на каталог соответствующего комплекта Qt.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="путь/к/Qt/6.8.3/комплект"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Для тестов Windows добавьте `Qt/bin` в PATH. На Linux запускайте тесты в графическом сеансе или через `xvfb-run -a ctest --test-dir build --output-on-failure`. Автоматическая сборка и проверка Linux описаны в `.github/workflows/linux.yml`.

## Архитектура и сущности

Основная сущность — **цитата**, представленная строкой. Порядок задаётся позицией в модели и базе. Отдельных сущностей автора и категории в задаче нет.

| Компонент | Ответственность |
|---|---|
| MainWindow | Координация GUI, CRUD, таймера, импорта и сохранения. |
| QStringListModel + QListView | Единый список данных и его отображение. |
| QuoteDelegate | Редактор строки QLineEdit; Enter/Escape. |
| QuoteLabel | Отрисовка скруглённой синей рамки через QPainter. |
| QuoteLoader | Чтение TXT и разбор JSON/XML в рабочем QThread. |
| QuoteFormats | Проверка структуры и версии форматов до изменения результата. |
| QuoteDownloader | Асинхронный HTTP/HTTPS через QNetworkAccessManager. |
| QuoteStore | SQLite, транзакции, миграция прежнего JSON. |
| UdpDialog + UdpChat | Обмен выбранной цитатой, поиск соседей, ACK и согласие получателя. |
| QSettings | Геометрия окна и параметры импорта. |

```mermaid
flowchart TD
    User[Пользователь] --> Window[MainWindow]
    Window --> View[QListView + QuoteDelegate]
    View <--> Model[QStringListModel]
    Model --> Label[QuoteLabel / QPainter]
    Window --> UDP[UdpDialog / UdpChat]
    UDP -->|цитата с согласия| Window
    Window -->|экспорт| Formats
    Window --> Store[QuoteStore / SQLite]
    Window --> Settings[QSettings / INI]
    Window --> HTTP[QuoteDownloader / HTTP]
    HTTP -->|данные| Worker[QuoteLoader / QThread]
    Window -->|путь файла| Worker
    Worker --> Formats[QuoteFormats / JSON и XML]
    Worker -->|queued signal| Window
    Window -->|добавление строк| Model
```

![Диаграмма компонентов](architecture.png)

Дерево QObject отвечает за время жизни GUI. Динамическая метка удаляется через `deleteLater()`, указатель — QPointer. Таймер, события клавиатуры и QPropertyAnimation работают в GUI-потоке. Для появления используется QGraphicsOpacityEffect, длительность — 300 мс. Импорт передаётся рабочему объекту через queued-соединения; модель меняется только в GUI-потоке. При закрытии запрос сети отменяется, потоку отправляется прерывание, затем выполняются `quit()` и `wait()`.

Qt выбран из-за одинаковых API GUI, сети, потоков и SQLite на двух ОС. Model-View отделяет список от отображения; делегат добавляет редактор без дублирования данных. HTTP-загрузка асинхронна, поэтому отдельный сетевой поток не нужен. Чтение и разбор файлов вынесены в QThread. SQLite хранит библиотеку без отдельного сервера; JSON/XML служат обменными форматами. CMake собирает одни исходники на обеих ОС.

## Хранение и CRUD

```sql
CREATE TABLE quotes (position INTEGER PRIMARY KEY, text TEXT NOT NULL);
PRAGMA user_version = 1;
```

Добавление — insertRows/setData модели; чтение — QListView; изменение — QuoteDelegate; удаление — removeRow после подтверждения. При закрытии весь список заменяется в одной SQLite-транзакции параметризованными запросами. Ошибка откатывает транзакцию. Пустая таблица — корректная пустая библиотека. Порядок и повторы сохраняются. Соединения имеют уникальные имена и освобождаются после запросов. При ошибке исходного чтения запись блокируется, чтобы не заменить повреждённые данные исходными цитатами.

## Проверки

Qt Test/CTest: [tests/quotes_tests.cpp](../tests/quotes_tests.cpp). Используются отдельные имя приложения, тестовый каталог QStandardPaths, временные файлы и локальный HTTP-сервер. Пользовательская библиотека не затрагивается.

Проверяются корректные и повреждённые JSON/XML, SQLite и пустая библиотека, откат при сбое, миграция JSON, файловый импорт в QThread, HTTP-ответ и неверная схема URL, GUI-добавление/удаление, сохранение модели и геометрии, удаление метки и остановка таймера. Результаты и ручной сценарий: [testing.md](testing.md).

## Дистрибутив

```sh
cmake --install build --config Release --prefix "полный/путь/dist/windows"
# Для Linux:
cmake --install build --prefix "$PWD/dist/linux"
cp packaging/run.sh dist/linux/
chmod +x dist/linux/run.sh
```

Qt deployment API вызывается установочным сценарием CMake; пути EXE заключены в кавычки, чтобы поддержать пробелы в каталоге проекта. В Windows используются windeployqt, `bin/qt.conf` и `plugins`; при упаковке включается Microsoft Visual C++ Runtime из каталога Redist MSVC. Linux содержит `bin`, `lib`, `plugins` и `run.sh`. Не копируйте только EXE или бинарный файл Linux: нужны библиотеки и плагины, в том числе QSQLITE и платформенный плагин. Тестовые исполняемые файлы в дистрибутив не входят.

Перед релизом: сборка, CTest, запуск упакованного приложения, скриншоты двух ОС, проверка документации, затем тег новой версии (текущий — v1.1). Бинарные каталоги исключены из Git; готовые архивы прикреплены к релизу.

## Дополнения v1.1

- QuoteFormats::save формирует JSON или XML и записывает файл через QSaveFile. Экспорт отделён от SQLite и не заменяет рабочую базу.
- UdpDialog показывает выбранную цитату и управляет сетевым сеансом. Принятая цитата добавляется в общую модель только после согласия пользователя.
- network/UdpChat использует отдельные личный и общий сокеты, UUID, hello/hello_ack, msg/ack/bye. ACK подтверждает приём пакета; решение пользователя о сохранении принимается отдельно. Размер пакета — до 1400 байт, ожидание ACK — 3 секунды.
- eventFilter списка обрабатывает Delete. Редактор строки сохраняет обычное поведение Delete.
- Константы таймера, анимации, сетевых лимитов и рамки вынесены из исполняемых выражений.
- [Visual Studio](visual-studio.md): CMake-пресеты либо генерация решения через Prepare-VisualStudio.cmd; CMake задаёт стартовый проект и выполняет windeployqt после сборки EXE.

```mermaid
sequenceDiagram
    participant A as Первый экземпляр
    participant B as Второй экземпляр
    A->>B: hello (UDP broadcast, общий порт)
    B->>A: hello_ack (личный порт)
    A->>B: msg (цитата, UUID сообщения)
    B->>A: ack
    B->>B: Подтверждение пользователем
    B->>B: Добавление в QStringListModel
    B->>B: SQLite при закрытии окна
```

Теги v1.0 и v1.1 обозначают реальные версии. История не переписывается для имитации отсутствующих этапов или дат. Вклад перечислен по лабораторным в docs/checkpoints.md.
