#include "ui/widgets/clickablebarslider.h"

#include <QMouseEvent>
#include <QPainter>
#include <algorithm>

ClickableBarSlider::ClickableBarSlider(Qt::Orientation orientation, QWidget *parent)
    : QSlider(orientation, parent)
{
    setCursor(Qt::PointingHandCursor);
    // A fixed 22 px hit area keeps the hit target comfortably taller than the
    // 7 px bar without spilling into neighbouring playback controls.
    setFixedHeight(22);
}

void ClickableBarSlider::setTrackColors(const QColor &trackBg, const QColor &fill,
                                        const QColor &knob, const QColor &border)
{
    m_trackBg = trackBg;
    m_fill = fill;
    m_knob = knob;
    m_border = border;
    update();
}

int ClickableBarSlider::valueFromPos(const QPoint &pos) const
{
    const int margin = 8;
    const qreal usable = std::max(1, width() - margin * 2);
    const qreal ratio = std::clamp((pos.x() - margin) / usable, 0.0, 1.0);
    return minimum() + qRound(ratio * (maximum() - minimum()));
}

void ClickableBarSlider::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        const int v = valueFromPos(event->position().toPoint());
        setValue(v);
        emit seekRequested(v);
        event->accept();
        return;
    }
    QSlider::mousePressEvent(event);
}

void ClickableBarSlider::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging) {
        const int v = valueFromPos(event->position().toPoint());
        setValue(v);
        emit seekRequested(v);
        event->accept();
        return;
    }
    QSlider::mouseMoveEvent(event);
}

void ClickableBarSlider::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_dragging && event->button() == Qt::LeftButton) {
        m_dragging = false;
        const int v = valueFromPos(event->position().toPoint());
        setValue(v);
        emit seekRequested(v);
        event->accept();
        return;
    }
    QSlider::mouseReleaseEvent(event);
}

void ClickableBarSlider::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const int margin = 8;
    const qreal barH = 7.0;
    const qreal cy = height() * 0.5;
    const qreal barW = std::max<qreal>(1.0, width() - margin * 2);
    const QRectF trackRect(margin, cy - barH * 0.5, barW, barH);

    // Track background
    p.setPen(QPen(m_border, 1.2));
    p.setBrush(m_trackBg);
    p.drawRoundedRect(trackRect, barH * 0.5, barH * 0.5);

    const int span = std::max(1, maximum() - minimum());
    const qreal ratio = std::clamp(qreal(value() - minimum()) / span, 0.0, 1.0);
    const qreal fillW = ratio * barW;

    if (fillW > 1.0) {
        QRectF fillRect(margin, cy - barH * 0.5, fillW, barH);
        p.setPen(Qt::NoPen);
        p.setBrush(m_fill);
        p.drawRoundedRect(fillRect, barH * 0.5, barH * 0.5);
    }

    // Thumb knob
    const qreal knobX = margin + fillW;
    const qreal knobR = m_dragging ? 7.0 : 5.8;
    p.setPen(QPen(m_border, 1.6));
    p.setBrush(m_knob);
    p.drawEllipse(QPointF(knobX, cy), knobR, knobR);
}
