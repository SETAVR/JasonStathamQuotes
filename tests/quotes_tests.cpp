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


