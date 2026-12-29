#include "ui/theme/rippleoverlay.h"

#include <QEasingCurve>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

RippleTransitionOverlay::RippleTransitionOverlay(QWidget *parent)
    : QWidget(parent)
    , m_anim(new QVariantAnimation(this))
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    hide();

    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_progress = v.toReal();
        update();
    });
    connect(m_anim, &QVariantAnimation::finished, this, [this]() {
        m_snapshot = QPixmap();
        hide();
    });
}

void RippleTransitionOverlay::prepareCover()
{
    QWidget *p = parentWidget();
    if (!p) {
        return;
    }
    if (m_anim->state() == QAbstractAnimation::Running) {
        m_anim->stop();
    }
    setGeometry(p->rect());
    m_snapshot = p->grab();
    m_progress = 0.0;
    raise();
    show();
    repaint();
}

void RippleTransitionOverlay::beginReveal(const QPoint &originGlobal, const QColor &ringColor, int durationMs)
{
    QWidget *p = parentWidget();
    if (!p || m_snapshot.isNull()) {
        hide();
        return;
    }
    setGeometry(p->rect());
    m_origin = mapFromGlobal(originGlobal);
    m_ringColor = ringColor;

    const qreal w = width();
    const qreal h = height();
    auto dist = [&](qreal x, qreal y) {
        return std::hypot(x - m_origin.x(), y - m_origin.y());
    };
    m_maxRadius = std::max({dist(0, 0), dist(w, 0), dist(0, h), dist(w, h)}) + 16.0;

    m_anim->stop();
    m_anim->setDuration(durationMs);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    raise();
    show();
    m_anim->start();
}

void RippleTransitionOverlay::cancel()
{
    m_anim->stop();
    m_snapshot = QPixmap();
    hide();
}

void RippleTransitionOverlay::paintEvent(QPaintEvent *)
{
    if (m_snapshot.isNull()) {
        return;
    }
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const qreal radius = m_progress * m_maxRadius;
    QPainterPath clipPath;
    clipPath.addRect(rect());
    if (radius > 0.5) {
        QPainterPath hole;
        hole.addEllipse(QPointF(m_origin), radius, radius);
        clipPath = clipPath.subtracted(hole);
    }

    painter.save();
    painter.setClipPath(clipPath);
    painter.drawPixmap(rect(), m_snapshot);
    painter.restore();

    if (radius > 1.0 && m_progress < 0.99) {
        QColor glow = m_ringColor;
        glow.setAlphaF(std::max(0.0, 0.55 * (1.0 - m_progress)));
        painter.setPen(QPen(glow, 3.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(QPointF(m_origin), radius, radius);
    }
}
