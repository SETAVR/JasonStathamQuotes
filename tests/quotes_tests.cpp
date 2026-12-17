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

class Checks : public QObject {
    Q_OBJECT
private slots:
    void init() {
        QFile::remove(QuoteStore::filePath());
        QFile::remove(QuoteStore::legacyFilePath());
        QSettings s(QSettings::IniFormat, QSettings::UserScope,
            QCoreApplication::organizationName(), QCoreApplication::applicationName()); s.clear();
    }
    void formats() {
        QStringList result; QString error;
        QVERIFY(QuoteFormats::parse(R"({"formatVersion":1,"quotes":[" First ","","Second"]})", "json",result,&error));
        QCOMPARE(result, QStringList({"First","Second"}));
        QVERIFY(QuoteFormats::parse("<quotes version=\"1\"><quote>A &amp; B</quote></quotes>","xml",result,&error));
        QCOMPARE(result, QStringList({"A & B"}));
        const QStringList before=result;
        QVERIFY(!QuoteFormats::parse(R"({"formatVersion":1,"quotes":["A",3]})","json",result,&error));
        QCOMPARE(result,before);
        QVERIFY(!QuoteFormats::parse("<quotes version=\"1\"><quote>A</quotes>","xml",result,&error));
        QCOMPARE(result,before);
        QVERIFY(!QuoteFormats::parse("<quotes version=\"2\"/>","xml",result,&error));
    }
    void exportRoundTrip() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); QString error; QStringList result;
        const QStringList source{QStringLiteral("Цитата <&> \"текст\""), QStringLiteral("Строка\nс переносом"), QStringLiteral("Повтор"), QStringLiteral("Повтор")};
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
    void sqliteRoundTripAndEmpty() {
        QString error; QStringList result;
        const QStringList source{QStringLiteral("Цитата"),QStringLiteral("Цитата"),"Third"};
        QVERIFY2(QuoteStore::save(source,&error),qPrintable(error));
        QVERIFY(QuoteStore::load(result,&error)); QCOMPARE(result,source);
        QVERIFY(QuoteStore::save({},&error)); result={"not empty"};
        QVERIFY(QuoteStore::load(result,&error)); QVERIFY(result.isEmpty());
        QVERIFY(QSqlDatabase::connectionNames().isEmpty());
    }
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
    void legacyMigration() {
        QDir().mkpath(QFileInfo(QuoteStore::legacyFilePath()).absolutePath());
        QFile file(QuoteStore::legacyFilePath()); QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({"formatVersion":1,"quotes":["Legacy"]})"); file.close();
        QStringList result; QString error;
        QVERIFY(QuoteStore::load(result,&error)); QCOMPARE(result,QStringList({"Legacy"}));
        QVERIFY(QuoteStore::save({"Updated"},&error));
        QVERIFY(QuoteStore::load(result,&error)); QCOMPARE(result,QStringList({"Updated"}));
    }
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
    void completeGuiWorkflow() {
        QTemporaryDir dir; MainWindow w; w.show(); w.activateWindow();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *view = w.findChild<QListView *>("quoteView");
        auto *model = w.findChild<QStringListModel *>("quoteModel");
        view->setCurrentIndex(model->index(0, 0)); view->setFocus(); view->edit(model->index(0, 0));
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
        view->setCurrentIndex(model->index(0, 0)); view->setFocus(); QTest::keyClick(view, Qt::Key_Delete);
        QCOMPARE(model->rowCount(), 8); QVERIFY(w.close());
    }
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
    QStandardPaths::setTestModeEnabled(true);
    Checks checks; const int result=QTest::qExec(&checks,argc,argv);
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).removeRecursively();
    QSettings s(QSettings::IniFormat,QSettings::UserScope,QCoreApplication::organizationName(),QCoreApplication::applicationName());
    QFile::remove(s.fileName()); return result;
}
#include "quotes_tests.moc"



