#ifndef QUOTELABEL_H
#define QUOTELABEL_H

#include <QDebug>
#include <QLabel>
#include <QPainter>

// Метка текущей цитаты с собственной отрисовкой рамки.
class QuoteLabel : public QLabel
{
public:
    QuoteLabel(const QString &text, QWidget *parent) : QLabel(text, parent)
    {
        setObjectName("quoteLabel");
        setTextFormat(Qt::PlainText);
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
    // Сначала текст QLabel, затем рамка с учётом внутренних отступов.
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

#endif
