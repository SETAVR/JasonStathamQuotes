#ifndef QUOTELABEL_H
#define QUOTELABEL_H

#include <QDebug>
#include <QLabel>
#include <QPainter>

class QuoteLabel : public QLabel
{
public:
    QuoteLabel(const QString &text, QWidget *parent) : QLabel(text, parent)
    {
        setObjectName("quoteLabel");
        setAlignment(Qt::AlignCenter);
        setWordWrap(true);
        setContentsMargins(12, 12, 12, 12);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setMinimumHeight(120);
        qDebug() << "[CREATE] QuoteLabel";
    }

    ~QuoteLabel() override
    {
        qDebug() << "[DESTROY] QuoteLabel";
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QLabel::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor("#3498db"), 2));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(rect()).adjusted(3, 3, -3, -3), 12, 12);
    }
};

#endif
