#ifndef QUOTE_LOADER_H
#define QUOTE_LOADER_H

#include <QObject>
#include <QStringList>

// Worker для чтения файлов и разбора данных; GUI-модель изменяет получатель сигнала.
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

#endif
