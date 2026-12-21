#include "quote_formats.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QSaveFile>

namespace {
constexpr int FORMAT_VERSION = 1;
}

// Проверяем версию документа и тип каждой цитаты перед импортом.
bool QuoteFormats::parse(const QByteArray &data, const QString &format, QStringList &quotes, QString *error)
{
    auto fail = [&](const QString &message) { if (error) *error = message; return false; };
    // Копим строки отдельно, чтобы ошибка в конце файла не меняла библиотеку.
    QStringList loaded;
    if (format.toLower() == "json") {
        QJsonParseError parseError;
        const auto doc = QJsonDocument::fromJson(data, &parseError);
        if (parseError.error != QJsonParseError::NoError) return fail(parseError.errorString());
        if (!doc.isObject()) return fail(QStringLiteral("Ожидался JSON-объект."));
        const auto obj = doc.object();
        if (!obj["formatVersion"].isDouble() || obj["formatVersion"].toDouble() != FORMAT_VERSION || !obj["quotes"].isArray())
            return fail(QStringLiteral("Ожидались formatVersion: 1 и массив quotes."));
        for (const auto &value : obj["quotes"].toArray()) {
            if (!value.isString()) return fail(QStringLiteral("Цитата должна быть строкой."));
            loaded.append(value.toString());
        }
    } else if (format.toLower() == "xml") {
        QXmlStreamReader xml(data);
        if (!xml.readNextStartElement() || xml.name() != u"quotes" || xml.attributes().value("version") != QString::number(FORMAT_VERSION))
            return fail(QStringLiteral("Ожидался корневой элемент quotes с version=1."));
        while (xml.readNextStartElement()) {
            if (xml.name() != u"quote") return fail(QStringLiteral("Ожидался элемент quote."));
            const QString text = xml.readElementText();
            loaded.append(text);
        }
        // Дочитываем документ, чтобы заметить лишние элементы после закрывающего тега.
        while (!xml.atEnd()) xml.readNext();
        if (xml.hasError()) return fail(xml.errorString());
    } else return fail(QStringLiteral("Поддерживаются JSON и XML."));
    quotes = loaded;
    return true;
}

// Сериализация полного списка и атомарная замена экспортируемого файла.
bool QuoteFormats::save(const QString &path, const QString &format, const QStringList &quotes, QString *error)
{
    auto fail = [error](const QString &message) { if (error) *error = message; return false; };
    QByteArray bytes;
    if (format.toLower() == "json") {
        QJsonArray array;
        for (const auto &quote : quotes) array.append(quote);
        bytes = QJsonDocument(QJsonObject{{"formatVersion", FORMAT_VERSION}, {"quotes", array}}).toJson();
    } else if (format.toLower() == "xml") {
        QXmlStreamWriter xml(&bytes);
        xml.setAutoFormatting(true); xml.writeStartDocument();
        xml.writeStartElement("quotes"); xml.writeAttribute("version", QString::number(FORMAT_VERSION));
        for (const auto &quote : quotes) xml.writeTextElement("quote", quote);
        xml.writeEndElement(); xml.writeEndDocument();
        if (xml.hasError()) return fail(QStringLiteral("Не удалось сформировать XML."));
    } else return fail(QStringLiteral("Поддерживаются JSON и XML."));
    // Временный файл заменит предыдущую копию только при успешном commit().
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return fail(QStringLiteral("Не удалось сохранить файл: %1").arg(file.errorString()));
    if (error) error->clear();
    return true;
}
