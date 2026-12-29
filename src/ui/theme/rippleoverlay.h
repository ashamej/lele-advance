#pragma once

#include <QColor>
#include <QPixmap>
#include <QPoint>
#include <QVariantAnimation>
#include <QWidget>

class RippleTransitionOverlay : public QWidget {
    Q_OBJECT
public:
    explicit RippleTransitionOverlay(QWidget *parent = nullptr);

    void prepareCover();
    void beginReveal(const QPoint &originGlobal, const QColor &ringColor, int durationMs = 520);
    void cancel();
    bool isAnimating() const { return m_anim->state() == QAbstractAnimation::Running; }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QPixmap m_snapshot;
    QPoint m_origin;
    QColor m_ringColor;
    qreal m_progress = 0.0;
    qreal m_maxRadius = 1.0;
    QVariantAnimation *m_anim = nullptr;
};
