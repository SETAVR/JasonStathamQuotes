#include <QtTest>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSettings>
#include <QStringListModel>
#include <QListView>
#include <QPushButton>
#include <QInputDialog>
#include <QMessageBox>
#include <QTimer>
#include <QThread>
#include <QTcpServer>
#include <QTcpSocket>
#include "mainwindow.h"
#include "quote_filter_model.h"
#include "quote_delegate.h"
#include "app_log.h"
#include <QComboBox>
#include <QStatusBar>
#include <QMenuBar>
#include <QToolBar>
#include <QAction>
#include "quote_formats.h"
#include "quote_loader.h"
#include "quote_downloader.h"
#include "quote_store.h"
#include "network/udpchat.h"
#include "udp_dialog.h"
#include <QUdpSocket>
#include <QProcess>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidget>
#include <QSpinBox>
#include <QFileDialog>
#include <QGraphicsOpacityEffect>

/**************************************************************************
 * Checks проверяет библиотеку в изолированном профиле Qt Test.
 *************************************************************************/
class Checks : public QObject {
    Q_OBJECT
private slots:
    // Каждый тест получает чистую базу и настройки своего профиля.
    void init() {
        QFile::remove(QuoteStore::filePath());
        QFile::remove(QuoteStore::legacyFilePath());
        QSettings s(QSettings::IniFormat, QSettings::UserScope,
            QCoreApplication::organizationName(), QCoreApplication::applicationName()); s.clear();
    }
    // После ошибки разбора в выходном списке должны остаться прежние данные.
    void formats() {
        QStringList result; QString error;
        QVERIFY(QuoteFormats::parse(R"({"formatVersion":1,"quotes":[" First ","","Second"]})", "json",result,&error));
        QCOMPARE(result, QStringList({" First ","","Second"}));
        QVERIFY(QuoteFormats::parse("<quotes version=\"1\"><quote>A &amp; B</quote></quotes>","xml",result,&error));
        QCOMPARE(result, QStringList({"A & B"}));
        const QStringList before=result;
        QVERIFY(!QuoteFormats::parse(R"({"formatVersion":1,"quotes":["A",3]})","json",result,&error));
        QCOMPARE(result,before);
        QVERIFY(!QuoteFormats::parse("<quotes version=\"1\"><quote>A</quotes>","xml",result,&error));
        QCOMPARE(result,before);
        QVERIFY(!QuoteFormats::parse("<quotes version=\"2\"/>","xml",result,&error));
    }
    // Проверяем точное совпадение после экспорта и чтения, включая повторы и переносы.
    void exportRoundTrip() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); QString error; QStringList result;
        const QStringList source{QStringLiteral("Цитата <&> \"текст\""), QStringLiteral("Строка\nс переносом"), QStringLiteral("Повтор"), QStringLiteral("Повтор"), QStringLiteral("  Пробелы  "), QStringLiteral("")};
        for (const auto &format : QStringList{"json", "xml"}) {
            const auto path = dir.filePath("quotes." + format);
            QVERIFY2(QuoteFormats::save(path, format, source, &error), qPrintable(error));
            QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly));
            QVERIFY(QuoteFormats::parse(file.readAll(), format, result, &error)); QCOMPARE(result, source); file.close();
            QVERIFY(QuoteFormats::save(path, format, {}, &error)); QVERIFY(file.open(QIODevice::ReadOnly));
            QVERIFY(QuoteFormats::parse(file.readAll(), format, result, &error)); QVERIFY(result.isEmpty());
        }
        QVERIFY(!QuoteFormats::save(dir.path(), "json", source, &error)); QVERIFY(!error.isEmpty());
    }
    // Проверяем доставку с ACK и истечение срока ожидания у молчащего получателя.
    void udpExchangeAndTimeout() {
        auto freePort = [] { QUdpSocket s; s.bind(QHostAddress::AnyIPv4, 0, QUdpSocket::DontShareAddress); return s.localPort(); };
        UdpChat a, b; const auto pa = freePort(); auto pb = freePort(); while (pb == pa) pb = freePort();
        QString error; QVERIFY(a.start("First", pa, &error)); QVERIFY(b.start("Second", pb, &error));
        QSignalSpy received(&b, &UdpChat::messageReceived), confirmed(&a, &UdpChat::deliveryConfirmed);
        const QString text = QStringLiteral("Если закрыть глаза, становится темно.");
        const auto id = a.sendMessage(QHostAddress::LocalHost, pb, text, true, &error);
        QVERIFY(!id.isEmpty()); QTRY_COMPARE(received.size(), 1); QTRY_COMPARE(confirmed.size(), 1);
        QCOMPARE(received[0][1].toString(), text); QCOMPARE(confirmed[0][0].toString(), id);
        UdpChat occupied; QVERIFY(!occupied.start("Third", pa, &error));
        QVERIFY(a.sendMessage(QHostAddress::LocalHost, pb, QString(2000, QChar('x')), true, &error).isEmpty());
        QUdpSocket silent; QVERIFY(silent.bind(QHostAddress::LocalHost, 0));
        QSignalSpy timeout(&a, &UdpChat::deliveryTimedOut);
        QVERIFY(!a.sendMessage(QHostAddress::LocalHost, silent.localPort(), text, true, &error).isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(timeout.size(), 1, 5000);
    }
    // Имитируем согласие получателя и проверяем текст в сигнале диалога.
    void udpDialogAcceptance() {
        QUdpSocket portPicker; QVERIFY(portPicker.bind(QHostAddress::AnyIPv4, 0)); const auto port = portPicker.localPort(); portPicker.close();
        UdpDialog dialog(QStringLiteral("Цитата")); dialog.show();
        dialog.findChild<QSpinBox *>("udpPort")->setValue(port);
        dialog.findChild<QPushButton *>("udpStart")->click();
        QSignalSpy accepted(&dialog, &UdpDialog::quoteAccepted);
        UdpChat sender; QVERIFY(portPicker.bind(QHostAddress::AnyIPv4, 0)); const auto senderPort = portPicker.localPort(); portPicker.close();
        QString error; QVERIFY(sender.start("Reader", senderPort, &error));
        QTimer closer; closer.setInterval(30);
        connect(&closer, &QTimer::timeout, &dialog, [] {
            if (auto *question = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) question->button(QMessageBox::Yes)->click();
        }); closer.start();
        QVERIFY(!sender.sendMessage(QHostAddress::LocalHost, port, QStringLiteral("Полученная цитата"), true, &error).isEmpty());
        QTRY_COMPARE(accepted.size(), 1); QCOMPARE(accepted[0][0].toString(), QStringLiteral("Полученная цитата"));
        dialog.findChild<QPushButton *>("udpStop")->click(); dialog.close();
    }
    // Проверяем ресурсы, отмену таймера и показ изначально выбранной цитаты.
    void resourcesAndReminder() {
        MainWindow w;
        QVERIFY(!w.windowIcon().pixmap(16).isNull());
        QVERIFY(w.styleSheet().contains("#quoteSearch"));
        QCOMPARE(w.findChild<QMenuBar *>("mainMenu")->actions().first()->text(), QStringLiteral("Файл"));
        auto *action = w.findChild<QAction *>("reminderAction");
        auto *timer = w.findChild<QTimer *>("reminderTimer");
        auto *view = w.findChild<QListView *>("quoteView");
        QVERIFY(action && timer && view);
        QCOMPARE(timer->interval(), 60000);
        action->trigger();
        QVERIFY(timer->isActive());
        action->trigger();
        QVERIFY(!timer->isActive());
        const auto selected = view->model()->index(1, 0);
        view->setCurrentIndex(selected);
        // Ускоряем ожидание только после проверки штатного интервала в одну минуту.
        timer->setInterval(50);
        action->trigger();
        view->setCurrentIndex(view->model()->index(0, 0));
        QTRY_VERIFY(w.findChild<QMessageBox *>("quoteReminder"));
        auto *box = w.findChild<QMessageBox *>("quoteReminder");
        QCOMPARE(box->text(), selected.data().toString());
        QCOMPARE(box->windowTitle(), QStringLiteral("Напоминание о цитате"));
        QVERIFY(!box->iconPixmap().isNull());
        QVERIFY(!timer->isActive());
        box->accept();
        w.close();
    }
    // Два окна на разных портах передают цитату с переводом строки внутри JSON.
    void tcpDialogExchange() {
        const QString text = QStringLiteral("Цитата\nс переносом и <тегом>");
        UdpDialog receiver("Receiver"), sender(text);
        for (auto *dialog : {&receiver, &sender}) {
            QTcpServer picker;
            QVERIFY(picker.listen(QHostAddress::AnyIPv4, 0));
            dialog->findChild<QSpinBox *>("udpPort")->setValue(picker.serverPort());
            picker.close();
            dialog->findChild<QComboBox *>("exchangeProtocol")->setCurrentText("TCP");
            dialog->show();
            dialog->findChild<QPushButton *>("udpStart")->click();
            QVERIFY(dialog->findChild<QPushButton *>("udpStop")->isEnabled());
        }
        sender.findChild<QSpinBox *>("udpTargetPort")->setValue(receiver.findChild<QSpinBox *>("udpPort")->value());
        QSignalSpy accepted(&receiver, &UdpDialog::quoteAccepted);
        QTimer closer;
        connect(&closer, &QTimer::timeout, &receiver, [&receiver] {
            if (auto *box = receiver.findChild<QMessageBox *>()) box->button(QMessageBox::Yes)->click();
        });
        closer.start(30);
        sender.findChild<QPushButton *>("udpSend")->click();
        QTRY_COMPARE(accepted.size(), 1);
        QCOMPARE(accepted.first().first().toString(), text);
        for (auto *dialog : {&receiver, &sender}) dialog->findChild<QPushButton *>("udpStop")->click();
    }
    // Проверяем сохранение повторов и восстановление полностью пустой библиотеки.
    void sqliteRoundTripAndEmpty() {
        QString error; QStringList result;
        const QStringList source{QStringLiteral("Цитата"),QStringLiteral("Цитата"),"Third"};
        QVERIFY2(QuoteStore::save(source,&error),qPrintable(error));
        QVERIFY(QuoteStore::load(result,&error)); QCOMPARE(result,source);
        QVERIFY(QuoteStore::save({},&error)); result={"not empty"};
        QVERIFY(QuoteStore::load(result,&error)); QVERIFY(result.isEmpty());
        QVERIFY(QSqlDatabase::connectionNames().isEmpty());
    }
    // Ошибка второй вставки должна отменить изменения всей транзакции.
    void sqliteRollback() {
        QString error; QStringList result; const QStringList original{"Original"};
        QVERIFY(QuoteStore::save(original,&error));
        {
            auto db=QSqlDatabase::addDatabase("QSQLITE","fixture"); db.setDatabaseName(QuoteStore::filePath());
            QVERIFY(db.open()); QSqlQuery query(db);
            QVERIFY(query.exec("CREATE TRIGGER reject_test BEFORE INSERT ON quotes WHEN NEW.text='FAIL' BEGIN SELECT RAISE(ABORT,'test failure'); END"));
        }
        QSqlDatabase::removeDatabase("fixture");
        QVERIFY(!QuoteStore::save({"Changed","FAIL"},&error));
        QVERIFY(QuoteStore::load(result,&error)); QCOMPARE(result,original);
    }
    // Старый JSON импортируется один раз. Далее изменения читаются из SQLite.
    void legacyMigration() {
        QDir().mkpath(QFileInfo(QuoteStore::legacyFilePath()).absolutePath());
        QFile file(QuoteStore::legacyFilePath()); QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({"formatVersion":1,"quotes":["Legacy"]})"); file.close();
        QStringList result; QString error;
        QVERIFY(QuoteStore::load(result,&error)); QCOMPARE(result,QStringList({"Legacy"}));
        QVERIFY(QuoteStore::save({"Updated"},&error));
        QVERIFY(QuoteStore::load(result,&error)); QCOMPARE(result,QStringList({"Updated"}));
    }
    // Ждём сигнал из рабочего потока и сверяем непустые строки файла.
    void workerFileImport() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QFile file(dir.filePath("quotes.txt")); QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(" One \n\nTwo\n"); file.close();
        QThread thread; auto *loader=new QuoteLoader;
        loader->moveToThread(&thread); connect(&thread,&QThread::finished,loader,&QObject::deleteLater);
        QSignalSpy loaded(loader,&QuoteLoader::loaded);
        thread.start();
        QMetaObject::invokeMethod(loader,"load",Qt::QueuedConnection,Q_ARG(QString,file.fileName()));
        const bool received=loaded.wait(5000);
        thread.quit(); thread.wait();
        QVERIFY(received); QCOMPARE(loaded.first().first().toStringList(),QStringList({"One","Two"}));
    }
    // Локальный сервер позволяет проверить HTTP без доступа к внешнему сайту.
    void httpImport() {
        QTcpServer server; QVERIFY(server.listen(QHostAddress::LocalHost,0));
        const QByteArray body=R"({"formatVersion":1,"quotes":["HTTP quote"]})";
        connect(&server,&QTcpServer::newConnection,&server,[&] {
            auto *socket=server.nextPendingConnection();
            connect(socket,&QTcpSocket::readyRead,socket,[socket,body] {
                socket->readAll(); socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "+QByteArray::number(body.size())+"\r\nConnection: close\r\n\r\n"+body);
                socket->disconnectFromHost();
            });
            connect(socket,&QTcpSocket::disconnected,socket,&QObject::deleteLater);
        });
        QuoteDownloader downloader; QSignalSpy loaded(&downloader,&QuoteDownloader::downloaded);
        downloader.fetch(QUrl(QString("http://127.0.0.1:%1/quotes.json").arg(server.serverPort())));
        QVERIFY(loaded.wait(5000)); QCOMPARE(loaded.first().first().toByteArray(),body);
        QSignalSpy errors(&downloader,&QuoteDownloader::errorOccurred);
        downloader.fetch(QUrl("file:///local")); QCOMPARE(errors.size(),1);
    }
    // Повторно открываем окно и проверяем сохранённый текст и размер окна.
    void crudAndSettings() {
        {
            MainWindow window; window.show();
            auto *model=window.findChild<QStringListModel *>("quoteModel"); QCOMPARE(model->rowCount(),9);
            QTimer::singleShot(100,[] {
                auto *dialog=qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
                if(dialog) { dialog->setTextValue("Added quote"); dialog->accept(); }
            });
            window.findChild<QPushButton *>("addButton")->click();
            QCOMPARE(model->rowCount(),10); QCOMPARE(model->index(9,0).data().toString(),QString("Added quote"));
            model->setData(model->index(9,0),"Edited quote");
            QTimer::singleShot(100,[] {
                auto *dialog=qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if(dialog) dialog->button(QMessageBox::Yes)->click();
            });
            window.findChild<QPushButton *>("removeButton")->click(); QCOMPARE(model->rowCount(),9);
            model->setData(model->index(0,0),"Saved quote");
            window.resize(800,600); QVERIFY(window.close());
        }
        MainWindow restored;
        QCOMPARE(restored.findChild<QStringListModel *>("quoteModel")->index(0,0).data().toString(),QString("Saved quote"));
        QCOMPARE(restored.size(),QSize(800,600)); QVERIFY(restored.close());
    }
    // Проверяем совместную работу редактора, таймера и загрузчика через интерфейс.
    void completeGuiWorkflow() {
        QTemporaryDir dir; MainWindow w; w.show(); w.activateWindow();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *view = w.findChild<QListView *>("quoteView");
        auto *model = w.findChild<QStringListModel *>("quoteModel");
        view->setCurrentIndex(view->model()->index(0, 0)); view->setFocus(); view->edit(view->model()->index(0, 0));
        auto *editor = view->findChild<QLineEdit *>(); QVERIFY(editor);
        editor->setText(QStringLiteral("Редактирование через делегат")); QTest::keyClick(editor, Qt::Key_Return);
        QTRY_COMPARE(model->index(0, 0).data().toString(), QStringLiteral("Редактирование через делегат"));
        view->setFocus(); QTest::keyClick(view, Qt::Key_Space, Qt::ControlModifier);
        QTRY_VERIFY(w.findChild<QTimer *>("quoteTimer")->isActive());
        QTest::keyClick(view, Qt::Key_Space, Qt::ControlModifier); QVERIFY(!w.findChild<QTimer *>("quoteTimer")->isActive());
        const auto path = dir.filePath("exported.json"); QTimer picker; picker.setInterval(30);
        connect(&picker, &QTimer::timeout, &w, [&] {
            if (auto *dialog = w.findChild<QFileDialog *>()) {
                dialog->findChild<QLineEdit *>("fileNameEdit")->setText(path); QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
            }
        }); picker.start(); w.findChild<QPushButton *>("exportButton")->click(); picker.stop();
        QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly)); QStringList quotes; QString error;
        QVERIFY(QuoteFormats::parse(file.readAll(), "json", quotes, &error)); QCOMPARE(quotes, model->stringList());
        w.findChild<QPushButton *>("visibilityButton")->click();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        w.findChild<QPushButton *>("visibilityButton")->click();
        auto *effect = w.findChild<QGraphicsOpacityEffect *>(); QVERIFY(effect);
        QTRY_VERIFY(effect->opacity() > 0.99);
        QTimer::singleShot(50, [] { if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) box->button(QMessageBox::Yes)->click(); });
        view->setCurrentIndex(view->model()->index(0, 0)); view->setFocus(); QTest::keyClick(view, Qt::Key_Delete);
        QCOMPARE(model->rowCount(), 8); QVERIFY(w.close());
    }
    // После фильтрации и сортировки удаляться должна выбранная исходная строка.
    void searchFilterSortAndMappedDelete() {
        MainWindow w; w.show();
        auto *model = w.findChild<QStringListModel *>("quoteModel");
        auto *view = w.findChild<QListView *>("quoteView");
        auto *proxy = w.findChild<QuoteFilterModel *>("quoteProxy");
        auto *search = w.findChild<QLineEdit *>("quoteSearch");
        auto *category = w.findChild<QComboBox *>("quoteCategory");
        auto *sort = w.findChild<QComboBox *>("quoteSort");
        const auto original = model->stringList();
        search->setText(QStringLiteral("ВОРОБЕЙ")); QCOMPARE(proxy->rowCount(), 1);
        QCOMPARE(proxy->index(0, 0).data().toString(), original.at(4));
        search->clear(); category->setCurrentIndex(1);
        for (int i = 0; i < proxy->rowCount(); ++i) QVERIFY(proxy->index(i, 0).data().toString().size() <= QuoteFilterModel::SHORT_QUOTE_LENGTH);
        category->setCurrentIndex(2);
        for (int i = 0; i < proxy->rowCount(); ++i) QVERIFY(proxy->index(i, 0).data().toString().size() > QuoteFilterModel::SHORT_QUOTE_LENGTH);
        category->setCurrentIndex(0); sort->setCurrentIndex(1);
        QCOMPARE(model->stringList(), original);
        const auto target = proxy->mapToSource(proxy->index(0, 0));
        const auto targetRow = target.row();
        QVERIFY(proxy->setData(proxy->index(0, 0), "ZZ edited"));
        QCOMPARE(model->index(targetRow, 0).data().toString(), QString("ZZ edited"));
        search->setText("ZZ edited"); QCOMPARE(proxy->rowCount(), 1);
        view->setCurrentIndex(proxy->index(0, 0));
        QTimer::singleShot(50, [] { if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) box->button(QMessageBox::Yes)->click(); });
        w.findChild<QPushButton *>("removeButton")->click();
        QVERIFY(!model->stringList().contains("ZZ edited")); QCOMPARE(model->rowCount(), original.size() - 1);
        search->setText("no such quote"); QCOMPARE(proxy->rowCount(), 0);
        QVERIFY(w.findChild<QStatusBar *>("statusBar")->currentMessage().contains("0"));
        QVERIFY(w.close());
    }
    // Проверяем сочетания клавиш, сохранение скрытых фильтром строк и журнал.
    void commandsAutosaveAndLog() {
        MainWindow w; w.show(); w.activateWindow(); QVERIFY(QTest::qWaitForWindowActive(&w));
        QCOMPARE(w.findChild<QMenuBar *>("mainMenu")->actions().size(), 4);
        QVERIFY(w.findChild<QToolBar *>("mainToolBar"));
        auto *model = w.findChild<QStringListModel *>("quoteModel");
        auto *search = w.findChild<QLineEdit *>("quoteSearch");
        QTest::keyClick(&w, Qt::Key_F, Qt::ControlModifier); QTRY_VERIFY(search->hasFocus());
        QTimer::singleShot(50, [] { if (auto *box = qobject_cast<QInputDialog *>(QApplication::activeModalWidget())) { box->setTextValue("Shortcut quote"); box->accept(); } });
        QTest::keyClick(search, Qt::Key_N, Qt::ControlModifier); QCOMPARE(model->rowCount(), 10);
        // Xvfb без оконного менеджера не возвращает активность после модального окна.
        w.activateWindow(); QVERIFY(QTest::qWaitForWindowActive(&w));
        search->setFocus(); QTRY_VERIFY(search->hasFocus());
        search->setText("No matching quote");
        auto *autosave = w.findChild<QTimer *>("autosaveTimer"); QCOMPARE(autosave->interval(), 30000); QVERIFY(autosave->isActive());
        QVERIFY(QMetaObject::invokeMethod(autosave, "timeout", Qt::DirectConnection));
        QStringList stored; QString error; QVERIFY(QuoteStore::load(stored, &error)); QCOMPARE(stored, model->stringList());
        model->setData(model->index(0, 0), "Saved by shortcut");
        QTest::keyClick(search, Qt::Key_S, Qt::ControlModifier);
        QVERIFY(QuoteStore::load(stored, &error)); QCOMPARE(stored.first(), QString("Saved by shortcut"));
        QFile log(AppLog::filePath()); QVERIFY(log.open(QIODevice::ReadOnly)); const auto content = log.readAll();
        QVERIFY(content.contains(QStringLiteral("Библиотека сохранена").toUtf8()));
        QVERIFY(!content.contains("Shortcut quote"));
        QVERIFY(w.close());
    }
    // Временно запрещаем вставку в SQLite и проверяем повторное сохранение.
    void autosaveFailureKeepsData() {
        MainWindow w;
        auto *model = w.findChild<QStringListModel *>("quoteModel");
        QStringList before; QString error; QVERIFY(QuoteStore::load(before, &error));
        auto trigger = [](bool create) {
            { auto db = QSqlDatabase::addDatabase("QSQLITE", "autosave-fixture"); db.setDatabaseName(QuoteStore::filePath());
              if (!db.open()) return false;
              QSqlQuery query(db);
              if (!query.exec(create ? "CREATE TRIGGER reject_autosave BEFORE INSERT ON quotes BEGIN SELECT RAISE(ABORT,'autosave failure'); END" : "DROP TRIGGER reject_autosave")) return false;
            }
            QSqlDatabase::removeDatabase("autosave-fixture"); return true;
        };
        QVERIFY(trigger(true)); model->setData(model->index(0, 0), "Pending change");
        QVERIFY(QMetaObject::invokeMethod(w.findChild<QTimer *>("autosaveTimer"), "timeout", Qt::DirectConnection));
        QVERIFY(w.findChild<QStatusBar *>("statusBar")->currentMessage().contains(QStringLiteral("Ошибка")));
        QStringList actual; QVERIFY(QuoteStore::load(actual, &error)); QCOMPARE(actual, before);
        QVERIFY(trigger(false));
        QVERIFY(QMetaObject::invokeMethod(w.findChild<QTimer *>("autosaveTimer"), "timeout", Qt::DirectConnection));
        QVERIFY(QuoteStore::load(actual, &error)); QCOMPARE(actual.first(), QString("Pending change"));
        QVERIFY(w.close());
    }
    // Проверяем пустую правку и быстрое переключение видимости метки.
    void invalidEditAndRapidActions() {
        QStringListModel model({"Original"}); QuoteDelegate delegate;
        QLineEdit editor; editor.setText("   ");
        delegate.setModelData(&editor, &model, model.index(0, 0)); QCOMPARE(model.stringList().first(), QString("Original"));
        editor.setText("  Valid text  "); delegate.setModelData(&editor, &model, model.index(0, 0));
        QCOMPARE(model.stringList().first(), QString("  Valid text  "));
        MainWindow w; w.show();
        auto *visibility = w.findChild<QPushButton *>("visibilityButton");
        auto *automatic = w.findChild<QPushButton *>("autoButton");
        for (int i = 0; i < 80; ++i) { automatic->click(); visibility->click(); }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(w.findChildren<QLabel *>("quoteLabel").size() <= 1);
        QVERIFY(!w.findChild<QTimer *>("quoteTimer")->isActive());
        QVERIFY(w.close());
    }
    // При скрытии метки таймер останавливается, при показе создаётся одна метка.
    void visibilityAndTimer() {
        MainWindow window; window.show();
        auto *timer=window.findChild<QTimer *>("quoteTimer");
        auto *autoButton=window.findChild<QPushButton *>("autoButton");
        autoButton->click(); QVERIFY(timer->isActive());
        window.findChild<QPushButton *>("visibilityButton")->click(); QVERIFY(!timer->isActive());
        QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        QVERIFY(window.findChildren<QLabel *>("quoteLabel").isEmpty());
        window.findChild<QPushButton *>("visibilityButton")->click();
        QCOMPARE(window.findChildren<QLabel *>("quoteLabel").size(),1);
        QVERIFY(window.close());
    }
};
int main(int argc,char **argv) {
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);
    QCoreApplication::setOrganizationName("QuotesTests");
    QCoreApplication::setApplicationName("Tests_"+QString::number(QCoreApplication::applicationPid()));
    // Тесты создают и удаляют файлы только в изолированном профиле текущего процесса.
    QStandardPaths::setTestModeEnabled(true);
    Checks checks; const int result=QTest::qExec(&checks,argc,argv);
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).removeRecursively();
    QSettings s(QSettings::IniFormat,QSettings::UserScope,QCoreApplication::organizationName(),QCoreApplication::applicationName());
    QFile::remove(s.fileName()); return result;
}
#include "quotes_tests.moc"



