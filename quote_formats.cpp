#include "quote_formats.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QXmlStreamReader>

bool QuoteFormats::parse(const QByteArray &data, const QString &format, QStringList &quotes, QString *error)
{
    auto fail = [&](const QString &message) { if (error) *error = message; return false; };
    QStringList loaded;
    if (format.toLower() == "json") {
        QJsonParseError parseError;
        const auto doc = QJsonDocument::fromJson(data, &parseError);
        if (parseError.error != QJsonParseError::NoError) return fail(parseError.errorString());
        if (!doc.isObject()) return fail(QStringLiteral("Ожидался JSON-объект."));
        const auto obj = doc.object();
        if (!obj["formatVersion"].isDouble() || obj["formatVersion"].toDouble() != 1 || !obj["quotes"].isArray())
            return fail(QStringLiteral("Ожидались formatVersion: 1 и массив quotes."));
        for (const auto &value : obj["quotes"].toArray()) {
            if (!value.isString()) return fail(QStringLiteral("Цитата должна быть строкой."));
            if (!value.toString().trimmed().isEmpty()) loaded.append(value.toString().trimmed());
        }
    } else if (format.toLower() == "xml") {
        QXmlStreamReader xml(data);
        if (!xml.readNextStartElement() || xml.name() != u"quotes" || xml.attributes().value("version") != u"1")
            return fail(QStringLiteral("Ожидался корневой элемент quotes с version=1."));
        while (xml.readNextStartElement()) {
            if (xml.name() != u"quote") return fail(QStringLiteral("Ожидался элемент quote."));
            const QString text = xml.readElementText().trimmed();
            if (!text.isEmpty()) loaded.append(text);
        }
        while (!xml.atEnd()) xml.readNext();
        if (xml.hasError()) return fail(xml.errorString());
    } else return fail(QStringLiteral("Поддерживаются JSON и XML."));
    quotes = loaded;
    return true;
}
